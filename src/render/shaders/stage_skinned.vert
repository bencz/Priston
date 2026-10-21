#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "stage_constants.glsl"
#include "actor_interface.glsl"
#include "world_interface.glsl"

// Locations mirror OpenGLVertexAttribute::Skinned* and the D3D11 actor layout:
// exactly the sixteen attributes both renderers guarantee.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in ivec4 aLight;
layout(location = 3) in vec2 aTexCoord0;
layout(location = 4) in vec2 aTexCoord1;
layout(location = 5) in vec2 aTexCoord2;
layout(location = 6) in vec2 aTexCoord3;
layout(location = 7) in vec2 aTexCoord4;
layout(location = 8) in vec2 aTexCoord5;
layout(location = 9) in vec2 aTexCoord6;
layout(location = 10) in vec2 aTexCoord7;
layout(location = 11) in vec4 aTangent;
layout(location = 12) in vec4 aJoints;
layout(location = 13) in vec4 aWeights;
layout(location = 14) in vec3 aLightingVector;
layout(location = 15) in float aLightingMode;

void main()
{
    mat4 skin = SkinTransform(aJoints, aWeights);
    vec3 worldPosition = SkinPosition(skin, aPosition);
    vec3 skinnedNormal;
    vec4 skinnedTangent;
    SkinDirections(skin, aNormal, aTangent, aJoints, aWeights, skinnedNormal, skinnedTangent);
    WriteWorldOutputs(worldPosition, skinnedNormal, skinnedTangent,
        SkinVertexLight(skin, aLightingVector, aLightingMode, vec4(aLight)));
    vComputedLight = aLightingMode > 0.5 ? 1.0 : 0.0;
    WriteStageCoordinates(aTexCoord0, aTexCoord1, aTexCoord2, aTexCoord3,
        aTexCoord4, aTexCoord5, aTexCoord6, aTexCoord7);
}
