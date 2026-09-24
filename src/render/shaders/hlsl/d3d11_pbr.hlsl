// Metallic/roughness materials operate in linear light. The shared scene target
// stores display-encoded legacy draws, so encode once at this boundary.
float3 PbrEncode(float3 linearColor)
{
    linearColor = max(linearColor, 0.0f);
    return float3(linearColor.x <= 0.0031308f ? 12.92f * linearColor.x : 1.055f * pow(linearColor.x, 1.0f / 2.4f) - 0.055f,
                  linearColor.y <= 0.0031308f ? 12.92f * linearColor.y : 1.055f * pow(linearColor.y, 1.0f / 2.4f) - 0.055f,
                  linearColor.z <= 0.0031308f ? 12.92f * linearColor.z : 1.055f * pow(linearColor.z, 1.0f / 2.4f) - 0.055f);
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
float3 PbrNormal(VSOutput input, float3 dx, float3 dy)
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
        float basisScale = rsqrt(max(max(dot(t, t), dot(b, b)), 1e-20f));
        t *= basisScale; b *= basisScale;
        if(dot(t, t) + dot(b, b) < 1e-12f) return n;
    }
    else
    {
        t = PbrUnit(t);
        b = cross(n, t) * input.colorClipLevel;
    }
    float3 sampleNormal = stageTexture1.Sample(assetSamplers[1], input.uv1).xyz * 2.0f - 1.0f;
    sampleNormal.xy *= materialParameters.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
float4 ShadePbr(VSOutput input)
{
    float4 base = materialBaseColor * saturate(input.legacyLight / 255.0f);
    if(textureStages[0].z > 0.5f) base *= stageTexture0.Sample(assetSamplers[0], input.uv0);
    if(textureStages[6].z > 0.5f)
        base.a *= stageTexture6.Sample(assetSamplers[6], input.uv6)[(int)materialChannels.w];
    bool masked = materialAlpha.x > 1.5f && materialAlpha.x < 2.5f;
    float3 dx = ddx(input.shadowReceiverPosition), dy = ddy(input.shadowReceiverPosition);
    float3 normal = PbrNormal(input, dx, dy);
    float3 color = base.rgb;
    if(materialParameters.x < 1.5f)
    {
        float roughness = materialEmissiveRoughness.w;
        float metallic = materialParameters.y;
        float occlusion = 1.0f;
        if(textureStages[2].z > 0.5f)
            roughness *= stageTexture2.Sample(assetSamplers[2], input.uv2)[(int)materialChannels.x];
        if(textureStages[3].z > 0.5f)
            metallic *= stageTexture3.Sample(assetSamplers[3], input.uv3)[(int)materialChannels.y];
        if(textureStages[4].z > 0.5f)
            occlusion = lerp(1.0f, stageTexture4.Sample(assetSamplers[4], input.uv4)[(int)materialChannels.z], materialParameters.w);
        roughness = clamp(roughness, 0.045f, 1.0f); metallic = saturate(metallic);
        float3 view = PbrUnit(cameraPosition.xyz - shadowReceiverOrigin - input.shadowReceiverPosition);
        float3 f0 = lerp(0.04f, base.rgb, metallic);
        // Uniform ambient approximation; no reflection probe is implied.
        color = environmentAmbient.rgb * (base.rgb * (1.0f - metallic) * (1.0f - f0) +
            f0 * (1.0f - 0.5f * roughness)) * occlusion;
        float shadow = EvaluateDirectionalShadowCore(input, masked && base.a < materialAlpha.y, false);
        color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(environmentToSun.xyz)) *
            environmentSunlight.rgb * shadow;
        float3 geometric = PbrUnit(cross(dx, dy));
        for(int i = 0; i < 8; ++i)
        {
            if(i >= (int)(pointLightParameters.x + 0.5f)) break;
            float3 offset = input.shadowReceiverPosition - (pointLightPositionRange[i].xyz - shadowReceiverOrigin);
            float attenuation = max(1.0f - dot(offset, offset) * pointLightPositionRange[i].w, 0.0f);
            int slot = (int)pointLightShadowSlots[i / 4][i % 4];
            if(attenuation > 0.0f && slot >= 0 && slot < (int)pointShadowParameters.x)
                attenuation *= PointShadowVisibility(slot, offset, geometric);
            color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(-offset)) *
                pointLightColor[i].rgb / 255.0f * attenuation;
        }
    }
    float3 emission = materialEmissiveRoughness.rgb;
    if(textureStages[5].z > 0.5f) emission *= stageTexture5.Sample(assetSamplers[5], input.uv5).rgb;
    if(masked) clip(base.a - materialAlpha.y);
    // OPAQUE and MASK never blend with the destination through source alpha.
    if(materialAlpha.x < 2.5f) base.a = 1.0f;
    return float4(lerp(PbrEncode(color + emission), fogColor.rgb, input.fogAmount), base.a);
}
