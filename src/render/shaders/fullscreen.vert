#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// One triangle covering the target; uv addresses the rendered source target.
layout(location = 0) out vec2 vUv;

void main()
{
    vec2 position = vec2((PRISTON_VERTEX_INDEX << 1) & 2, PRISTON_VERTEX_INDEX & 2) * 2.0 - 1.0;
    gl_Position = vec4(position, 0.0, 1.0);
    vUv = NdcToTargetUv(position);
}
