#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "stage_constants.glsl"
#include "world_interface.glsl"

// Locations mirror OpenGLVertexAttribute::World* and the D3D11 world layout.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in ivec4 aLight;
layout(location = 2) in vec2 aTexCoord0;
layout(location = 3) in vec2 aTexCoord1;
layout(location = 4) in vec2 aTexCoord2;
layout(location = 5) in vec2 aTexCoord3;
layout(location = 6) in vec2 aTexCoord4;
layout(location = 7) in vec2 aTexCoord5;
layout(location = 8) in vec2 aTexCoord6;
layout(location = 9) in vec2 aTexCoord7;
layout(location = 10) in vec3 aNormal;
layout(location = 11) in vec4 aTangent;

// Stage colours come from smLib3d: Color_R/G/B/A are signed adjustments added
// to the authored vertex light, not a multiplicative tint.
void main()
{
    WriteWorldOutputs(aPosition, aNormal, aTangent, vec4(aLight));
    WriteStageCoordinates(aTexCoord0, aTexCoord1, aTexCoord2, aTexCoord3,
        aTexCoord4, aTexCoord5, aTexCoord6, aTexCoord7);
}
