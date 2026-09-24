
in vec3 aPosition;
in vec2 aTexCoord0;
in vec2 aTexCoord6;
in vec4 aLight;
out vec2 vShadowTexCoord;
out vec2 vShadowOpacityCoord;
out float vShadowAlpha;
void main()
{
    gl_Position = uWorldViewProjection * vec4(aPosition, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
    vShadowOpacityCoord = aTexCoord6;
    vShadowAlpha = clamp(aLight.a / 255.0, 0.0, 1.0);
}
