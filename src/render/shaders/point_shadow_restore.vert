#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "point_shadow_restore_interface.glsl"

// Restores the static depth of one point-shadow face inside uRestoreRect.
void main()
{
    vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    gl_Position = vec4(mix(uRestoreRect.xy, uRestoreRect.zw, corner), 0.0, 1.0);
}
