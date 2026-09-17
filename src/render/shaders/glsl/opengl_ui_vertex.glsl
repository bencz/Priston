#version 330 core
in vec3 aPosition;
in vec2 aTexCoord;
in vec4 aColor;
in vec4 aSpecular;
in vec4 aFogColor;
in float aFogAmount;
in float aRhw;
uniform mat4 uOrtho;
out vec2 vTexCoord;
out vec4 vColor;
out vec4 vSpecular;
out vec4 vFogColor;
out float vFogAmount;
void main()
{
    vec4 projected = uOrtho * vec4(aPosition, 1.0);
    float clipW = aRhw > 0.0000001 ? 1.0 / aRhw : 1.0;
    gl_Position = vec4(projected.xyz * clipW, clipW);
    vTexCoord = aTexCoord;
    vColor = aColor;
    vSpecular = aSpecular;
    vFogColor = aFogColor;
    vFogAmount = aFogAmount;
}
