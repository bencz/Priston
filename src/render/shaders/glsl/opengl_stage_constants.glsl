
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
};
