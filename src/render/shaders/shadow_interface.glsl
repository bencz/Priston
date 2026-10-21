#ifdef PRISTON_VERTEX_SHADER
#define SHADOW_VARYING out
#else
#define SHADOW_VARYING in
#endif
layout(location = 0) SHADOW_VARYING vec2 vShadowTexCoord;
layout(location = 1) SHADOW_VARYING float vShadowAlpha;
#ifdef PRISTON_MOTION
// Camera depth with motion: unjittered clip positions of this and the previous frame.
layout(location = 2) SHADOW_VARYING vec4 vCurrentClip;
layout(location = 3) SHADOW_VARYING vec4 vPreviousClip;
#endif
