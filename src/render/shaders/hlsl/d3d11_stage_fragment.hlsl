float3 ApplyTextureOperation(float encoded, float3 textureColor, float3 currentColor)
{
    int operation = int(encoded + 0.5f);
    float3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0f;
    else if(operation == 4) result = textureColor * currentColor * 4.0f;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - 0.5f;
    else if(operation == 7) result = (textureColor + currentColor - 0.5f) * 2.0f;
    else if(operation == 8) result = textureColor - currentColor;
    return saturate(result);
}
float4 PSMain(VSOutput input) : SV_TARGET
{
    float4 color = input.diffuse;
    float3 specular = input.specular;
    // Keep the no-light path bit-compatible with vertex clamp/interpolation.
    // Local lights use the interpolated surface position, not triangle corners.
    if(environmentAmbient.w > 0.5f)
    {
        float sunlight = EvaluateDirectionalShadow(input, false);
        float4 light = input.legacyLight;
        light.rgb *= environmentAmbient.rgb + environmentSunlight.rgb * sunlight;
        light += pointLightParameters.y > 0.5f ?
            EvaluateShadowedPointLights(input.shadowReceiverPosition, input.shadingNormal) : input.diffuse;
        color = saturate(light / 255.0f) * (1.0f - input.colorClipLevel);
        specular = lerp(saturate((light.rgb - 256.0f) / 255.0f),
            colorClipTarget.rgb, input.colorClipLevel);
    }
    else if(pointLightParameters.y > 0.5f && pointLightParameters.x > 0.5f)
    {
        float4 local = EvaluateShadowedPointLights(input.shadowReceiverPosition, input.shadingNormal);
        float4 light = input.legacyLight + local;
        color = saturate(light / 255.0f) * (1.0f - input.colorClipLevel);
        specular = lerp(saturate((light.rgb - 256.0f) / 255.0f),
            colorClipTarget.rgb, input.colorClipLevel);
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
