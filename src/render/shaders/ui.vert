#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "ui_interface.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aSpecular;
layout(location = 4) in vec4 aFogColor;
layout(location = 5) in float aFogAmount;
layout(location = 6) in float aRhw;
layout(location = 0) out vec2 vTexCoord;
layout(location = 1) out vec4 vColor;
layout(location = 2) out vec4 vSpecular;
layout(location = 3) out vec4 vFogColor;
layout(location = 4) out float vFogAmount;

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
