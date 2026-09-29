
layout(std140) uniform StageConstants
{
    mat4 uWorldViewProjection;
    vec4 uColorAdjustment;
    vec4 uFogColor;
    vec4 uFogParameters;
    vec4 uColorClipParameters;
    vec4 uColorClipTarget;
    float uAlphaRef;
    float uShadowReceiverOriginX;
    float uShadowReceiverOriginY;
    float uShadowReceiverOriginZ;
    vec4 uTextureStage[8];
    vec4 uPointLightPositionRange[8];
    vec4 uPointLightColor[8];
    vec4 uPointLightParameters;
    mat4 uLightViewProjection[3];
    vec4 uShadowParameters;
    vec4 uShadowCascadeCoverage;
    vec4 uPointShadowPositionRange[16];
    vec4 uPointShadowParameters;
    vec4 uPointLightShadowSlots[2];
    vec4 uPointShadowStrength[4];
    vec4 uEnvironmentAmbient;
    vec4 uEnvironmentSunlight;
    vec4 uEnvironmentToSun;
    vec4 uActorOutlineOffset;
    vec4 uActorOutlineColor;
    vec4 uActorMaterialParameters;
    vec4 uMaterialBaseColor;
    vec4 uMaterialEmissiveRoughness;
    vec4 uMaterialParameters;
    vec4 uMaterialAlpha;
    vec4 uMaterialChannels;
    vec4 uCameraPosition;
    vec4 uActorOrigin;
    vec4 uActorSkinLight;
    vec4 uShadowCascadeTexel;
    vec4 uLodParameters;
    vec4 uEnvironmentProbe;
    vec4 uLightClusterParameters;
    vec4 uMaterialHeight;
};

vec4 ApplyActorOutlineOffset(vec4 position)
{
    if(uActorOutlineOffset.w > 0.5)
    {
        position.xy += uActorOutlineOffset.xy * position.w;
        position.z += 2.0 * uActorOutlineOffset.z;
    }
    return position;
}

vec4 EvaluatePointLights(vec3 position, vec3 lightOrigin)
{
    vec4 contribution = vec4(0.0);
    int lightCount = int(uPointLightParameters.x + 0.5);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        vec3 offset = position - (uPointLightPositionRange[lightIndex].xyz - lightOrigin);
        float inverseRangeSquared = uPointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0 - dot(offset, offset) * inverseRangeSquared, 0.0);
        contribution += uPointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}

vec4 EvaluatePointLights(vec3 worldPosition)
{
    return EvaluatePointLights(worldPosition, vec3(0.0));
}
