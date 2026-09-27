// LOD cross-fade: the same ordered 4x4 dither as LodDitherKeeps in StageLod.cpp.
bool LodDitherKeeps(uint2 pixel, float dither)
{
    static const float kRank[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    const float rank = (kRank[(pixel.y & 3u) * 4u + (pixel.x & 3u)] + 0.5f) / 16.0f;
    return dither > 0.0f ? rank < dither : rank >= -dither;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    if(lodParameters.x != 0.0f && !LodDitherKeeps(uint2(input.position.xy), lodParameters.x))
        discard;
    float4 color = input.diffuse;
    if(actorOutlineOffset.w > 0.5f)
    {
        // Classic's offset underlay uses the base image only as an alpha mask,
        // point sampled at level zero; it has no material RGB/overflow/shadows.
        if(textureStages[0].z > 0.5f)
        {
            uint width, height;
            stageTexture0.GetDimensions(width, height);
            int2 texel = min(int2(frac(input.uv0) * float2(width, height)), int2(width-1, height-1));
            color.a *= stageTexture0.Load(int3(texel, 0)).a;
        }
        color.rgb *= actorOutlineColor.rgb;
        clip(color.a - alphaRef);
        color.rgb = lerp(color.rgb, fogColor.rgb, input.fogAmount);
        return color;
    }
    if(materialParameters.x > 0.5f) return ShadePbr(input);
    float3 specular = input.specular;
    // Keep the no-light path bit-compatible with vertex clamp/interpolation.
    // Local lights use the interpolated surface position, not triangle corners.
    if(environmentAmbient.w > 0.5f)
    {
        float sunlight = EvaluateDirectionalShadow(input, false);
        float4 light = input.legacyLight;
        light.rgb *= environmentAmbient.rgb + environmentSunlight.rgb * sunlight;
        light += pointLightParameters.y > 0.5f ?
            EvaluateShadowedPointLights(input.shadowReceiverPosition, input.shadingNormal, input.position.xy) : input.diffuse;
        color = saturate(light / 255.0f) * (1.0f - input.colorClipLevel);
        specular = lerp(saturate((light.rgb - 256.0f) / 255.0f),
            colorClipTarget.rgb, input.colorClipLevel);
    }
    else if(pointLightParameters.y > 0.5f && (pointLightParameters.x > 0.5f || lightClusterParameters.x > 0.0f))
    {
        float4 local = EvaluateShadowedPointLights(input.shadowReceiverPosition, input.shadingNormal, input.position.xy);
        // Where no clustered lamp reaches, keep the interpolated vertex light.
        if(lightClusterParameters.x <= 0.0f || any(local != 0.0f))
        {
            float4 light = input.legacyLight + local;
            color = saturate(light / 255.0f) * (1.0f - input.colorClipLevel);
            specular = lerp(saturate((light.rgb - 256.0f) / 255.0f),
                colorClipTarget.rgb, input.colorClipLevel);
        }
    }
#define APPLY_STAGE(I, TEX, UV) if(textureStages[I].z > 0.5f) { \
        float4 sampleColor = TEX.Sample(stageSampler, UV); \
        color.rgb = ApplyTextureOperation(textureStages[I].w, sampleColor.rgb, color.rgb); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0, stageTexture0, input.uv0)
    APPLY_STAGE(1, stageTexture1, input.uv1)
    APPLY_STAGE(2, stageTexture2, input.uv2)
    APPLY_STAGE(3, stageTexture3, input.uv3)
    APPLY_STAGE(4, stageTexture4, input.uv4)
    APPLY_STAGE(5, stageTexture5, input.uv5)
    APPLY_STAGE(6, stageTexture6, input.uv6)
    APPLY_STAGE(7, stageTexture7, input.uv7)
#undef APPLY_STAGE
    color.rgb = saturate(color.rgb + specular);
    if(environmentAmbient.w <= 0.5f)
    {
        float shadow = EvaluateDirectionalShadow(input, color.a < alphaRef);
        color.rgb *= lerp(1.0f, shadow, saturate(shadowParameters.x));
    }
    clip(color.a - alphaRef);
    color.rgb = lerp(color.rgb, fogColor.rgb, input.fogAmount);
    return color;
}
