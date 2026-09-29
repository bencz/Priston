cbuffer StageConstants : register(b0)
{
    float4x4 worldViewProjection;
    float4 colorAdjustment;
    float4 fogColor;
    float4 fogParameters;
    float4 colorClipParameters;
    float4 colorClipTarget;
    float alphaRef;
    float3 shadowReceiverOrigin;
    float4 textureStages[8];
    float4 pointLightPositionRange[8];
    float4 pointLightColor[8];
    float4 pointLightParameters;
    float4x4 lightViewProjection[3];
    float4 shadowParameters;
    float4 shadowCascadeCoverage;
    float4 pointShadowPositionRange[16];
    float4 pointShadowParameters;
    float4 pointLightShadowSlots[2];
    float4 pointShadowStrength[4];
    float4 environmentAmbient;
    float4 environmentSunlight;
    float4 environmentToSun;
    float4 actorOutlineOffset;
    float4 actorOutlineColor;
    float4 actorMaterialParameters;
    float4 materialBaseColor;
    float4 materialEmissiveRoughness;
    float4 materialParameters;
    float4 materialAlpha;
    float4 materialChannels;
    float4 cameraPosition;
    float4 actorOrigin;
    float4 actorSkinLight;
    float4 shadowCascadeTexel;
    float4 lodParameters;
    float4 environmentProbe;
    float4 lightClusterParameters;
    float4 materialHeight;
};

float4 ApplyActorOutlineOffset(float4 position)
{
    if(actorOutlineOffset.w > 0.5f)
    {
        position.xy += actorOutlineOffset.xy * position.w;
        position.z += actorOutlineOffset.z;
    }
    return position;
}

float4 EvaluatePointLights(float3 position, float3 lightOrigin)
{
    float4 contribution = 0.0f;
    int lightCount = (int)(pointLightParameters.x + 0.5f);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        float3 offset = position - (pointLightPositionRange[lightIndex].xyz - lightOrigin);
        float inverseRangeSquared = pointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0f - dot(offset, offset) * inverseRangeSquared, 0.0f);
        contribution += pointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}

float4 EvaluatePointLights(float3 worldPosition)
{
    return EvaluatePointLights(worldPosition, 0.0f);
}
