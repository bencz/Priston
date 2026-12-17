#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "stage_constants.glsl"
#include "actor_interface.glsl"
#include "shadow_interface.glsl"
#ifdef PRISTON_RAY_POSE
#include "ray_pose.glsl"
#endif
#ifdef PRISTON_MOTION
// The same instance's palette in the previous frame (its current one when new), laid out as BonePalette.
layout(std140, binding = 3) uniform PreviousBonePalette
{
    vec4 uPreviousBoneRows[256 * 3];
};
#endif

// Actor shadow casters; locations follow stage_skinned.vert.
layout(location = 0) in vec3 aPosition;
layout(location = 2) in ivec4 aLight;
layout(location = 3) in vec2 aTexCoord0;
layout(location = 12) in vec4 aJoints;
layout(location = 13) in vec4 aWeights;
layout(location = 15) in float aLightingMode;

void main()
{
    vec3 worldPosition = SkinPosition(SkinTransform(aJoints, aWeights), aPosition);
#ifdef PRISTON_RAY_POSE
    // A character lit by the sun takes it at the hit; its authored light is neutral.
    WriteRayPose(worldPosition + SurfaceDisplacement(worldPosition, uSurfaceMotion.z), aTexCoord0 + uTextureStage[0].xy,
        aLightingMode > 0.5 ? 1.0 : saturate(float(aLight.a) / 255.0),
        aLightingMode > 0.5 ? vec3(255.0) : vec3(aLight.rgb));
    return;
#endif
    gl_Position = uWorldViewProjection * vec4(worldPosition + SurfaceDisplacement(worldPosition, uSurfaceMotion.z), 1.0);
#ifdef PRISTON_MOTION
    vec4 previous0 = vec4(0.0), previous1 = vec4(0.0), previous2 = vec4(0.0);
    for(int i = 0; i < 4; ++i)
        if(aWeights[i] > 0.0)
        {
            int joint = int(aJoints[i] + 0.5) * 3;
            previous0 += uPreviousBoneRows[joint] * aWeights[i];
            previous1 += uPreviousBoneRows[joint + 1] * aWeights[i];
            previous2 += uPreviousBoneRows[joint + 2] * aWeights[i];
        }
    vCurrentClip = gl_Position;
    vec4 point = vec4(aPosition, 1.0);
    vec3 previousPosition = vec3(dot(previous0, point), dot(previous1, point), dot(previous2, point)) +
        uPreviousActorOrigin.xyz;
    vPreviousClip = uPreviousViewProjection *
        vec4(previousPosition + SurfaceDisplacement(previousPosition, uSurfaceMotion.w), 1.0);
#endif
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
    vShadowAlpha = aLightingMode > 0.5 ? 1.0 : saturate(float(aLight.a) / 255.0);
}
