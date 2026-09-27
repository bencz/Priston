float PbrSaturate(float x) { return clamp(x, 0.0, 1.0); }
vec4 PbrSaturate(vec4 x) { return clamp(x, 0.0, 1.0); }
// Metallic/roughness materials operate in linear light. The shared scene target
// stores display-encoded legacy draws, so encode once at this boundary.
vec3 PbrEncode(vec3 linear)
{
    linear = max(linear, 0.0);
    return vec3(linear.x <= 0.0031308 ? 12.92 * linear.x : 1.055 * pow(linear.x, 1.0 / 2.4) - 0.055,
                  linear.y <= 0.0031308 ? 12.92 * linear.y : 1.055 * pow(linear.y, 1.0 / 2.4) - 0.055,
                  linear.z <= 0.0031308 ? 12.92 * linear.z : 1.055 * pow(linear.z, 1.0 / 2.4) - 0.055);
}
vec3 PbrDecode(vec3 encoded)
{
    encoded = clamp(encoded, 0.0, 1.0);
    return vec3(encoded.x <= 0.04045 ? encoded.x / 12.92 : pow((encoded.x + 0.055) / 1.055, 2.4),
                encoded.y <= 0.04045 ? encoded.y / 12.92 : pow((encoded.y + 0.055) / 1.055, 2.4),
                encoded.z <= 0.04045 ? encoded.z / 12.92 : pow((encoded.z + 0.055) / 1.055, 2.4));
}
vec3 PbrUnit(vec3 value)
{
    return value * inversesqrt(max(dot(value, value), 1e-20));
}
vec3 PbrBrdf(vec3 base, float metallic, float roughness, vec3 n, vec3 v, vec3 l)
{
    vec3 h = PbrUnit(v + l);
    float nv = max(dot(n, v), 0.0001), nl = PbrSaturate(dot(n, l));
    float nh = PbrSaturate(dot(n, h)), vh = PbrSaturate(dot(v, h));
    float a = roughness * roughness, a2 = a * a;
    float denominator = nh * nh * (a2 - 1.0) + 1.0;
    float distribution = a2 / max(3.14159265359 * denominator * denominator, 1e-7);
    float visibility = 0.5 / max(nv * sqrt(nl * nl * (1.0 - a2) + a2) +
        nl * sqrt(nv * nv * (1.0 - a2) + a2), 1e-5);
    vec3 f0 = mix(vec3(0.04), base, metallic);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    return ((1.0 - fresnel) * (1.0 - metallic) * base / 3.14159265359 +
        distribution * visibility * fresnel) * nl;
}
vec3 PbrNormal(vec3 dx, vec3 dy)
{
    vec3 n = SurfaceShadingNormal(dx, dy, vShadingNormal);
    if(uTextureStage[1].z <= 0.5) return n;
    vec3 t = vSpecular - n * dot(n, vSpecular);
    vec3 b;
    if(uMaterialAlpha.w > 0.5 || dot(t, t) < 1e-12 || abs(vColorClipLevel) < 0.5)
    {
        // Tangents are authored for UV0. Other sets/transformed coordinates and
        // assets without tangents use the actual normal-map UV derivatives.
        vec2 du = dFdx(vTexCoord[1]), dv = dFdy(vTexCoord[1]);
        vec3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
        t = dyPerp * du.x + dxPerp * dv.x;
        b = dyPerp * du.y + dxPerp * dv.y;
        // The cotangent frame is scaled by the screen-orientation determinant;
        // glTF normal-map green points against increasing V.
        float orientation = dot(n, cross(dx, dy)) < 0.0 ? -1.0 : 1.0;
        float basisScale = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
        t *= basisScale * orientation; b *= -basisScale * orientation;
        if(dot(t, t) + dot(b, b) < 1e-12) return n;
    }
    else
    {
        t = PbrUnit(t);
        b = cross(n, t) * vColorClipLevel;
    }
    // Normal maps may be stored as X,Y only (BC5); Z is always reconstructed.
    vec3 sampleNormal;
    sampleNormal.xy = textureGrad(uTexture[1], vTexCoord[1], dFdx(vTexCoordCenter[1]), dFdy(vTexCoordCenter[1])).xy * 2.0 - 1.0;
    sampleNormal.z = sqrt(max(1.0 - dot(sampleNormal.xy, sampleNormal.xy), 1e-8));
    sampleNormal.xy *= uMaterialParameters.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
// Ambient light. With a captured backdrop: its irradiance and GGX-prefiltered
// reflection through the split-sum BRDF, scaled so that the backdrop's mean
// luminance equals the time-of-day ambient. Otherwise a uniform ambient.
// Diffuse takes the occlusion and baked sky visibility; specular takes the
// matching specular occlusion (Lagarde).
vec3 PbrAmbient(vec3 base, float metallic, float roughness, vec3 f0, vec3 n, vec3 v, vec3 visibility)
{
    float nv = clamp(dot(n, v), 0.0, 1.0);
    float ao = dot(visibility, vec3(0.2126, 0.7152, 0.0722));
    float specularOcclusion = clamp(pow(nv + ao, exp2(-16.0 * roughness - 1.0)) - 1.0 + ao, 0.0, 1.0);
    if(uEnvironmentProbe.x < 0.5)
        return uEnvironmentAmbient.rgb * (base * (1.0 - metallic) * (1.0 - f0) * visibility +
            f0 * (1.0 - 0.5 * roughness) * specularOcclusion);
    vec4 irradiance = textureLod(uEnvironmentIrradiance, n, 0.0);
    float scale = dot(uEnvironmentAmbient.rgb, vec3(0.2126, 0.7152, 0.0722)) / max(irradiance.a, 0.02);
    vec3 specular = textureLod(uEnvironmentSpecular, reflect(-v, n), roughness * uEnvironmentProbe.y).rgb;
    vec2 brdf = textureLod(uEnvironmentBrdf, vec2(nv, roughness), 0.0).rg;
    vec3 fresnel = f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(1.0 - nv, 5.0);
    return scale * (irradiance.rgb * base * (1.0 - metallic) * (1.0 - fresnel) * visibility +
        specular * (f0 * brdf.x + brdf.y) * specularOcclusion);
}
vec4 ShadePbr()
{
    vec4 albedo = uMaterialBaseColor;
    if(uTextureStage[0].z > 0.5) albedo *= textureGrad(uTexture[0], vTexCoord[0], dFdx(vTexCoordCenter[0]), dFdy(vTexCoordCenter[0]));
    vec4 base = albedo * PbrSaturate(vLegacyLight / 255.0);
    // World surfaces take authored light and the night offset in display terms,
    // as classic stages do; lighting then applies in linear light.
    bool worldSurface = uEnvironmentToSun.w > 0.5;
    vec3 authoredLight = clamp((vLegacyLight.rgb - uColorAdjustment.rgb) / 255.0, 0.0, 1.0);
    // A lightmap is baked light for unlit surfaces and baked sky visibility for
    // lit ones, whose sun and lamps stay dynamic.
    vec3 lightmap = vec3(1.0);
    if(uTextureStage[7].z > 0.5)
        lightmap = textureGrad(uTexture[7], vTexCoord[7], dFdx(vTexCoordCenter[7]), dFdy(vTexCoordCenter[7])).rgb;
    if(uMaterialParameters.x > 1.5) authoredLight *= lightmap;
    if(worldSurface)
        base.rgb = albedo.rgb * PbrDecode(PbrEncode(authoredLight) + uColorAdjustment.rgb / 255.0);
    if(uTextureStage[6].z > 0.5)
        base.a *= textureGrad(uTexture[6], vTexCoord[6], dFdx(vTexCoordCenter[6]), dFdy(vTexCoordCenter[6]))[int(uMaterialChannels.w)];
    bool masked = uMaterialAlpha.x > 1.5 && uMaterialAlpha.x < 2.5;
    vec3 dx = dFdx(vShadowReceiverPosition), dy = dFdy(vShadowReceiverPosition);
    vec3 normal = PbrNormal(dx, dy);
    vec3 color = base.rgb;
    // Unlit world content carries authored light in its vertex color. As on a
    // classic stage, that light is display-referred: the night offset subtracts
    // from it, the outdoor environment scales it and lamps add to it.
    bool bakedWorld = uMaterialParameters.x > 1.5 && worldSurface;
    vec3 bakedLight = vec3(0.0);
    if(bakedWorld)
    {
        bakedLight = PbrEncode(authoredLight) * 255.0 + uColorAdjustment.rgb;
        if(uEnvironmentAmbient.w > 0.5)
        {
            float sunlight = PbrSaturate(dot(normal, PbrUnit(uEnvironmentToSun.xyz))) *
                EvaluateDirectionalShadowCore(masked && base.a < uMaterialAlpha.y, false);
            bakedLight *= uEnvironmentAmbient.rgb + uEnvironmentSunlight.rgb * sunlight;
        }
        bakedLight += (uPointLightParameters.y > 0.5 ?
            EvaluateShadowedPointLights(vShadowReceiverPosition, normal) : vDiffuse).rgb;
    }
    if(uMaterialParameters.x < 1.5)
    {
        float roughness = uMaterialEmissiveRoughness.w;
        float metallic = uMaterialParameters.y;
        float occlusion = 1.0;
        if(uTextureStage[2].z > 0.5)
            roughness *= textureGrad(uTexture[2], vTexCoord[2], dFdx(vTexCoordCenter[2]), dFdy(vTexCoordCenter[2]))[int(uMaterialChannels.x)];
        if(uTextureStage[3].z > 0.5)
            metallic *= textureGrad(uTexture[3], vTexCoord[3], dFdx(vTexCoordCenter[3]), dFdy(vTexCoordCenter[3]))[int(uMaterialChannels.y)];
        if(uTextureStage[4].z > 0.5)
            occlusion = mix(1.0, textureGrad(uTexture[4], vTexCoord[4], dFdx(vTexCoordCenter[4]), dFdy(vTexCoordCenter[4]))[int(uMaterialChannels.z)], uMaterialParameters.w);
        roughness = clamp(roughness, 0.045, 1.0); metallic = PbrSaturate(metallic);
        vec3 view = PbrUnit(uCameraPosition.xyz - vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ) - vShadowReceiverPosition);
        vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
        color = PbrAmbient(base.rgb, metallic, roughness, f0, normal, view, occlusion * lightmap);
        float shadow = EvaluateDirectionalShadowCore(masked && base.a < uMaterialAlpha.y, false);
        color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(uEnvironmentToSun.xyz)) *
            uEnvironmentSunlight.rgb * shadow;
        vec3 geometric = PbrUnit(cross(dx, dy));
        uvec2 range = PointLightRange(vShadowReceiverPosition);
        for(uint k = 0u; k < range.y; ++k)
        {
            PointLightSample light = LoadPointLight(range, k);
            vec3 offset = vShadowReceiverPosition - (light.positionRange.xyz - vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ));
            float attenuation = max(1.0 - dot(offset, offset) * light.positionRange.w, 0.0);
            if(attenuation > 0.0 && light.slot >= 0 && light.slot < int(uPointShadowParameters.x))
                attenuation *= PointShadowVisibility(light.slot, offset, geometric);
            color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(-offset)) *
                light.color.rgb / 255.0 * attenuation;
        }
    }
    vec3 emission = uMaterialEmissiveRoughness.rgb;
    if(uTextureStage[5].z > 0.5) emission *= textureGrad(uTexture[5], vTexCoord[5], dFdx(vTexCoordCenter[5]), dFdy(vTexCoordCenter[5])).rgb;
    if(masked && base.a < uMaterialAlpha.y) discard;
    // OPAQUE and MASK never blend with the destination through source alpha.
    if(uMaterialAlpha.x < 2.5) base.a = 1.0;
    vec3 display = PbrEncode(color + emission);
    if(bakedWorld)
    {
        // Emission adds linear light to the lit display color.
        display = PbrEncode(PbrDecode(PbrEncode(albedo.rgb) * clamp(bakedLight / 255.0, 0.0, 1.0)) + emission);
    }
    return vec4(mix(display, uFogColor.rgb, vFogAmount), base.a);
}
