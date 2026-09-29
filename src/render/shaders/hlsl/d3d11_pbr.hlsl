// Metallic/roughness materials operate in linear light. The shared scene target
// stores display-encoded legacy draws, so encode once at this boundary.
float3 PbrEncode(float3 linearColor)
{
    linearColor = max(linearColor, 0.0f);
    return float3(linearColor.x <= 0.0031308f ? 12.92f * linearColor.x : 1.055f * pow(linearColor.x, 1.0f / 2.4f) - 0.055f,
                  linearColor.y <= 0.0031308f ? 12.92f * linearColor.y : 1.055f * pow(linearColor.y, 1.0f / 2.4f) - 0.055f,
                  linearColor.z <= 0.0031308f ? 12.92f * linearColor.z : 1.055f * pow(linearColor.z, 1.0f / 2.4f) - 0.055f);
}
float3 PbrDecode(float3 encoded)
{
    encoded = saturate(encoded);
    return float3(encoded.x <= 0.04045f ? encoded.x / 12.92f : pow((encoded.x + 0.055f) / 1.055f, 2.4f),
                  encoded.y <= 0.04045f ? encoded.y / 12.92f : pow((encoded.y + 0.055f) / 1.055f, 2.4f),
                  encoded.z <= 0.04045f ? encoded.z / 12.92f : pow((encoded.z + 0.055f) / 1.055f, 2.4f));
}
float3 PbrUnit(float3 value)
{
    return value * rsqrt(max(dot(value, value), 1e-20f));
}
float3 PbrBrdf(float3 base, float metallic, float roughness, float3 n, float3 v, float3 l)
{
    float3 h = PbrUnit(v + l);
    float nv = max(dot(n, v), 0.0001f), nl = saturate(dot(n, l));
    float nh = saturate(dot(n, h)), vh = saturate(dot(v, h));
    float a = roughness * roughness, a2 = a * a;
    float denominator = nh * nh * (a2 - 1.0f) + 1.0f;
    float distribution = a2 / max(3.14159265359f * denominator * denominator, 1e-7f);
    float visibility = 0.5f / max(nv * sqrt(nl * nl * (1.0f - a2) + a2) +
        nl * sqrt(nv * nv * (1.0f - a2) + a2), 1e-5f);
    float3 f0 = lerp(0.04f, base, metallic);
    float3 fresnel = f0 + (1.0f - f0) * pow(1.0f - vh, 5.0f);
    return ((1.0f - fresnel) * (1.0f - metallic) * base / 3.14159265359f +
        distribution * visibility * fresnel) * nl;
}
// Parallax occlusion: the height map (white at the surface, black at the full
// depth) is marched along the view ray in its own UV space. Every stage read
// through the same coordinates takes the resulting shift.
float2 PbrParallaxShift(VSOutput input, float3 dx, float3 dy, float3 n)
{
    if(materialHeight.x <= 0.0f || textureStages[6].z <= 0.5f) return 0.0f;
    float2 du = ddx(input.uv6), dv = ddy(input.uv6);
    // Fade out once a pixel covers more than 1/64 of the height map's tile.
    float fade = saturate(2.0f - max(length(du), length(dv)) * 64.0f);
    [branch] if(fade <= 0.0f) return 0.0f;
    // World-space gradients of U and V: the cotangent frame by its orientation.
    float3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
    float orientation = dot(n, cross(dx, dy)) < 0.0f ? -1.0f : 1.0f;
    float3 gradientU = (dyPerp * du.x + dxPerp * dv.x) * orientation;
    float3 gradientV = (dyPerp * du.y + dxPerp * dv.y) * orientation;
    if(dot(gradientU, gradientU) < 1e-20f || dot(gradientV, gradientV) < 1e-20f) return 0.0f;
    float3 view = PbrUnit(cameraPosition.xyz - shadowReceiverOrigin - input.shadowReceiverPosition);
    float3 tangentView = float3(dot(view, PbrUnit(gradientU)), dot(view, PbrUnit(gradientV)), max(dot(view, n), 0.08f));
    float2 range = -tangentView.xy / tangentView.z * materialHeight.x * fade;
    int steps = (int)lerp(32.0f, 8.0f, saturate(tangentView.z));
    float layer = 1.0f / steps;
    int channel = (int)materialHeight.y;
    float2 shift = 0.0f;
    float depth = 0.0f, surface = 1.0f - stageTexture6.SampleGrad(assetSamplers[6], input.uv6, du, dv)[channel];
    float previousDepth = 0.0f, previousSurface = surface;
    [loop] for(int i = 0; i < steps && depth < surface; ++i)
    {
        previousDepth = depth; previousSurface = surface;
        shift += range * layer; depth += layer;
        surface = 1.0f - stageTexture6.SampleGrad(assetSamplers[6], input.uv6 + shift, du, dv)[channel];
    }
    // Interpolate between the last two layers, where the ray crossed the surface.
    float after = surface - depth, before = previousSurface - previousDepth;
    return shift - range * layer * saturate(after / min(after - before, -1e-6f));
}
float2 PbrStageShift(uint stage, float2 shift)
{
    return (((uint)materialHeight.z >> stage) & 1u) != 0u ? shift : 0.0f;
}
float3 PbrNormal(VSOutput input, float3 dx, float3 dy, float2 normalUv)
{
    float3 n = SurfaceShadingNormal(dx, dy, input.shadingNormal);
    if(textureStages[1].z <= 0.5f) return n;
    float3 t = input.specular - n * dot(n, input.specular);
    float3 b;
    if(materialAlpha.w > 0.5f || dot(t, t) < 1e-12f || abs(input.colorClipLevel) < 0.5f)
    {
        // Tangents are authored for UV0. Other sets/transformed coordinates and
        // assets without tangents use the actual normal-map UV derivatives.
        float2 du = ddx(input.uv1), dv = ddy(input.uv1);
        float3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
        t = dyPerp * du.x + dxPerp * dv.x;
        b = dyPerp * du.y + dxPerp * dv.y;
        // The cotangent frame is scaled by the screen-orientation determinant;
        // glTF normal-map green points against increasing V.
        float orientation = dot(n, cross(dx, dy)) < 0.0f ? -1.0f : 1.0f;
        float basisScale = rsqrt(max(max(dot(t, t), dot(b, b)), 1e-20f));
        t *= basisScale * orientation; b *= -basisScale * orientation;
        if(dot(t, t) + dot(b, b) < 1e-12f) return n;
    }
    else
    {
        t = PbrUnit(t);
        b = cross(n, t) * input.colorClipLevel;
    }
    // Normal maps may be stored as X,Y only (BC5); Z is always reconstructed.
    float3 sampleNormal;
    sampleNormal.xy = stageTexture1.SampleGrad(assetSamplers[1], normalUv, ddx(input.uv1), ddy(input.uv1)).xy * 2.0f - 1.0f;
    sampleNormal.z = sqrt(max(1.0f - dot(sampleNormal.xy, sampleNormal.xy), 1e-8f));
    sampleNormal.xy *= materialParameters.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
// Ambient light. With a captured backdrop: its irradiance and GGX-prefiltered
// reflection through the split-sum BRDF, scaled so that the backdrop's mean
// luminance equals the time-of-day ambient. Otherwise a uniform ambient.
// Diffuse takes the occlusion and baked sky visibility; specular takes the
// matching specular occlusion (Lagarde).
float3 PbrAmbient(float3 base, float metallic, float roughness, float3 f0, float3 n, float3 v, float3 visibility)
{
    float nv = saturate(dot(n, v));
    float ao = dot(visibility, float3(0.2126f, 0.7152f, 0.0722f));
    float specularOcclusion = saturate(pow(nv + ao, exp2(-16.0f * roughness - 1.0f)) - 1.0f + ao);
    if(environmentProbe.x < 0.5f)
        return environmentAmbient.rgb * (base * (1.0f - metallic) * (1.0f - f0) * visibility +
            f0 * (1.0f - 0.5f * roughness) * specularOcclusion);
    float4 irradiance = environmentIrradiance.SampleLevel(environmentSampler, n, 0.0f);
    float scale = dot(environmentAmbient.rgb, float3(0.2126f, 0.7152f, 0.0722f)) / max(irradiance.a, 0.02f);
    float3 specular = environmentSpecular.SampleLevel(environmentSampler, reflect(-v, n), roughness * environmentProbe.y).rgb;
    float2 brdf = environmentBrdf.SampleLevel(environmentSampler, float2(nv, roughness), 0.0f).rg;
    float3 fresnel = f0 + (max(1.0f - roughness, f0) - f0) * pow(1.0f - nv, 5.0f);
    return scale * (irradiance.rgb * base * (1.0f - metallic) * (1.0f - fresnel) * visibility +
        specular * (f0 * brdf.x + brdf.y) * specularOcclusion);
}
float4 ShadePbr(VSOutput input)
{
    float3 dx = ddx(input.shadowReceiverPosition), dy = ddy(input.shadowReceiverPosition);
    float2 parallax = PbrParallaxShift(input, dx, dy, SurfaceShadingNormal(dx, dy, input.shadingNormal));
    float4 albedo = materialBaseColor;
    if(textureStages[0].z > 0.5f)
        albedo *= stageTexture0.SampleGrad(assetSamplers[0], input.uv0 + PbrStageShift(0u, parallax), ddx(input.uv0), ddy(input.uv0));
    float4 base = albedo * saturate(input.legacyLight / 255.0f);
    // World surfaces take authored light and the night offset in display terms,
    // as classic stages do; lighting then applies in linear light.
    bool worldSurface = environmentToSun.w > 0.5f;
    float3 authoredLight = saturate((input.legacyLight.rgb - colorAdjustment.rgb) / 255.0f);
    // A lightmap is baked light for unlit surfaces and baked sky visibility for
    // lit ones, whose sun and lamps stay dynamic.
    float3 lightmap = 1.0f;
    if(textureStages[7].z > 0.5f) lightmap = stageTexture7.Sample(assetSamplers[7], input.uv7).rgb;
    if(materialParameters.x > 1.5f) authoredLight *= lightmap;
    if(worldSurface)
        base.rgb = albedo.rgb * PbrDecode(PbrEncode(authoredLight) + colorAdjustment.rgb / 255.0f);
    bool masked = materialAlpha.x > 1.5f && materialAlpha.x < 2.5f;
    float3 normal = PbrNormal(input, dx, dy, input.uv1 + PbrStageShift(1u, parallax));
    float3 color = base.rgb;
    // Unlit world content carries authored light in its vertex color. As on a
    // classic stage, that light is display-referred: the night offset subtracts
    // from it, the outdoor environment scales it and lamps add to it.
    bool bakedWorld = materialParameters.x > 1.5f && worldSurface;
    float3 bakedLight = 0.0f;
    if(bakedWorld)
    {
        bakedLight = PbrEncode(authoredLight) * 255.0f + colorAdjustment.rgb;
        if(environmentAmbient.w > 0.5f)
        {
            float sunlight = saturate(dot(normal, PbrUnit(environmentToSun.xyz))) *
                EvaluateDirectionalShadowCore(input, masked && base.a < materialAlpha.y, false);
            bakedLight *= environmentAmbient.rgb + environmentSunlight.rgb * sunlight;
        }
        bakedLight += (pointLightParameters.y > 0.5f ?
            EvaluateShadowedPointLights(input.shadowReceiverPosition, normal, input.position.xy) : input.diffuse).rgb;
    }
    if(materialParameters.x < 1.5f)
    {
        float roughness = materialEmissiveRoughness.w;
        float metallic = materialParameters.y;
        float occlusion = 1.0f;
        if(textureStages[2].z > 0.5f)
            roughness *= stageTexture2.SampleGrad(assetSamplers[2], input.uv2 + PbrStageShift(2u, parallax),
                ddx(input.uv2), ddy(input.uv2))[(int)materialChannels.x];
        if(textureStages[3].z > 0.5f)
            metallic *= stageTexture3.SampleGrad(assetSamplers[3], input.uv3 + PbrStageShift(3u, parallax),
                ddx(input.uv3), ddy(input.uv3))[(int)materialChannels.y];
        if(textureStages[4].z > 0.5f)
            occlusion = lerp(1.0f, stageTexture4.SampleGrad(assetSamplers[4], input.uv4 + PbrStageShift(4u, parallax),
                ddx(input.uv4), ddy(input.uv4))[(int)materialChannels.z], materialParameters.w);
        roughness = clamp(roughness, 0.045f, 1.0f); metallic = saturate(metallic);
        float3 view = PbrUnit(cameraPosition.xyz - shadowReceiverOrigin - input.shadowReceiverPosition);
        float3 f0 = lerp(0.04f, base.rgb, metallic);
        color = PbrAmbient(base.rgb, metallic, roughness, f0, normal, view, occlusion * lightmap);
        float shadow = EvaluateDirectionalShadowCore(input, masked && base.a < materialAlpha.y, false);
        color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(environmentToSun.xyz)) *
            environmentSunlight.rgb * shadow;
        float3 geometric = PbrUnit(cross(dx, dy));
        uint2 range = PointLightRange(input.position.xy, input.shadowReceiverPosition);
        [loop] for(uint k = 0u; k < range.y; ++k)
        {
            PointLightSample light = LoadPointLight(range, k);
            float3 offset = input.shadowReceiverPosition - (light.positionRange.xyz - shadowReceiverOrigin);
            float attenuation = max(1.0f - dot(offset, offset) * light.positionRange.w, 0.0f);
            if(attenuation > 0.0f && light.slot >= 0 && light.slot < (int)pointShadowParameters.x)
                attenuation *= PointShadowVisibility(light.slot, offset, geometric);
            color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(-offset)) *
                light.color.rgb / 255.0f * attenuation;
        }
    }
    float3 emission = materialEmissiveRoughness.rgb;
    if(textureStages[5].z > 0.5f)
        emission *= stageTexture5.SampleGrad(assetSamplers[5], input.uv5 + PbrStageShift(5u, parallax), ddx(input.uv5), ddy(input.uv5)).rgb;
    if(masked) clip(base.a - materialAlpha.y);
    // OPAQUE and MASK never blend with the destination through source alpha.
    if(materialAlpha.x < 2.5f) base.a = 1.0f;
    float3 display = PbrEncode(color + emission);
    if(bakedWorld)
    {
        // Emission adds linear light to the lit display color.
        display = PbrEncode(PbrDecode(PbrEncode(albedo.rgb) * saturate(bakedLight / 255.0f)) + emission);
    }
    return float4(lerp(display, fogColor.rgb, input.fogAmount), base.a);
}
