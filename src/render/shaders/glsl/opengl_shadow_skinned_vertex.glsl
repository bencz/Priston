
in vec3 aPosition;
in vec4 aJoints;
in vec4 aWeights;
in vec4 aLight;
in float aLightingMode;
in vec2 aTexCoord0;
in vec2 aTexCoord6;
out vec2 vShadowTexCoord;
out vec2 vShadowOpacityCoord;
out float vShadowAlpha;
void main()
{
    vec3 worldPosition = SkinPosition(SkinTransform(aJoints, aWeights), aPosition);
    gl_Position = uWorldViewProjection * vec4(worldPosition, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
    vShadowOpacityCoord = aTexCoord6;
    vShadowAlpha = aLightingMode > 0.5 ? 1.0 : clamp(aLight.a / 255.0, 0.0, 1.0);
}
