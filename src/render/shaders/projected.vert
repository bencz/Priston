#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "projected_interface.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in float aRhw;
layout(location = 2) in vec4 aDiffuse;
layout(location = 3) in vec4 aSpecular;
layout(location = 4) in vec4 aFogColor;
layout(location = 5) in float aFogAmount;
layout(location = 6) in vec2 aUv0;
layout(location = 7) in vec2 aUv1;
layout(location = 8) in vec2 aUv2;
layout(location = 9) in vec2 aUv3;
layout(location = 10) in vec2 aUv4;
layout(location = 11) in vec2 aUv5;
layout(location = 12) in vec2 aUv6;
layout(location = 13) in vec2 aUv7;
layout(location = 0) out vec4 vDiffuse;
layout(location = 1) out vec4 vSpecularFog;
layout(location = 2) out vec4 vFogColor;
layout(location = 3) out vec4 vUv01;
layout(location = 4) out vec4 vUv23;
layout(location = 5) out vec4 vUv45;
layout(location = 6) out vec4 vUv67;

void main()
{
    vec4 projected = uOrtho * vec4(aPosition, 1.0);
    float clipW = aRhw > 0.0000001 ? 1.0 / aRhw : 1.0;
    gl_Position = vec4(projected.xyz * clipW, clipW);
    vDiffuse = aDiffuse;
    vSpecularFog = vec4(aSpecular.rgb, aFogAmount);
    vFogColor = aFogColor;
    vUv01 = vec4(aUv0, aUv1);
    vUv23 = vec4(aUv2, aUv3);
    vUv45 = vec4(aUv4, aUv5);
    vUv67 = vec4(aUv6, aUv7);
}
