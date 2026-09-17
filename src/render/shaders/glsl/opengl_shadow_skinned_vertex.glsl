
in vec3 aPosition;
in float aBoneIndex;
in vec2 aTexCoord0;
out vec2 vShadowTexCoord;
void main()
{
    int boneIndex = int(aBoneIndex + 0.5);
    vec4 worldPosition = uBones[boneIndex] * vec4(aPosition, 1.0);
    gl_Position = uWorldViewProjection * vec4(worldPosition.xyz, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
}
