#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "point_shadow_restore_interface.glsl"

// Window coordinates address the same texel of the static face in both
// renderers: each stores its rendered rows in its own order.
layout(binding = 12) uniform sampler2DArray uStaticDepth;

void main()
{
    gl_FragDepth = texelFetch(uStaticDepth, ivec3(ivec2(gl_FragCoord.xy), int(uRestoreSlice.x)), 0).r;
}
