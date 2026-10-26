#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "stage_constants.glsl"
#include "shadow_interface.glsl"
#ifdef PRISTON_RAY_POSE
#include "ray_pose.glsl"
#endif

// Directional shadow casters; locations follow stage.vert.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in ivec4 aLight;
layout(location = 2) in vec2 aTexCoord0;

void main()
{
#ifdef PRISTON_RAY_POSE
    WriteRayPose(aPosition + SurfaceDisplacement(aPosition, uSurfaceMotion.z), aTexCoord0 + uTextureStage[0].xy,
        saturate(float(aLight.a) / 255.0), vec3(aLight.rgb));
    return;
#endif
    gl_Position = uWorldViewProjection * vec4(aPosition + SurfaceDisplacement(aPosition, uSurfaceMotion.z), 1.0);
#ifdef PRISTON_MOTION
    vCurrentClip = gl_Position;
    vPreviousClip = uPreviousViewProjection * vec4(aPosition + SurfaceDisplacement(aPosition, uSurfaceMotion.w), 1.0);
#endif
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
    vShadowAlpha = saturate(float(aLight.a) / 255.0);
}
