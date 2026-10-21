#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "stage_constants.glsl"
#include "shadow_interface.glsl"

// Cutout casters only: the base texture with its material's sampler.
layout(binding = 0) uniform sampler2D uShadowAlphaTexture;
#ifdef PRISTON_MOTION
// Screen motion of the surface in target UV, current minus previous.
layout(location = 0) out vec4 fragmentMotion;
#endif

void main()
{
    if(uAlphaRef > 0.0)
    {
        float alpha;
        if(uMaterialParameters.x > 0.5)
        {
            alpha = uMaterialBaseColor.a * vShadowAlpha;
            if(uTextureStage[0].z > 0.5) alpha *= texture(uShadowAlphaTexture, vShadowTexCoord).a;
        }
        else alpha = texture(uShadowAlphaTexture, vShadowTexCoord).a;
        if(alpha < uAlphaRef) discard;
    }
#ifdef PRISTON_MOTION
    vec2 current = vCurrentClip.xy / vCurrentClip.w;
    vec2 previous = vPreviousClip.xy / max(vPreviousClip.w, 1e-6);
    fragmentMotion = vec4((current - previous) * vec2(0.5, kTargetUvScaleY), 0.0, 0.0);
#endif
}
