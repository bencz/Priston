
in vec3 aPosition;
in vec2 aTexCoord0;
out vec2 vShadowTexCoord;
void main()
{
    gl_Position = uWorldViewProjection * vec4(aPosition, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
}
