#version 330 core
in vec3 aPosition;
in float aRhw;
in vec4 aDiffuse;
in vec4 aSpecular;
in vec4 aFogColor;
in float aFogAmount;
in vec2 aUv0;
in vec2 aUv1;
in vec2 aUv2;
in vec2 aUv3;
in vec2 aUv4;
in vec2 aUv5;
in vec2 aUv6;
in vec2 aUv7;
uniform mat4 uOrtho;
out vec4 vDiffuse;
out vec3 vSpecular;
out vec4 vFogColor;
out float vFogAmount;
out vec2 vUv[8];
void main()
{
    vec4 projected = uOrtho * vec4(aPosition, 1.0);
    float clipW = aRhw > 0.0000001 ? 1.0 / aRhw : 1.0;
    gl_Position = vec4(projected.xyz * clipW, clipW);
    vDiffuse = aDiffuse;
    vSpecular = aSpecular.rgb;
    vFogColor = aFogColor;
    vFogAmount = aFogAmount;
    vUv[0] = aUv0; vUv[1] = aUv1; vUv[2] = aUv2; vUv[3] = aUv3;
    vUv[4] = aUv4; vUv[5] = aUv5; vUv[6] = aUv6; vUv[7] = aUv7;
}
