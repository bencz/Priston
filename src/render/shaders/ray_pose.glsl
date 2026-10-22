// Ray-traced scene capture (VulkanRayScene): a caster draw writes each vertex
// it references, displaced and relative to the scene origin, instead of
// rasterizing. Two vectors per vertex: xyz and u, then v, vertex alpha and the
// authored vertex light (RGB over 510, unorm8-packed).
layout(std140, binding = 3) uniform RayPoseConstants
{
    // x first vertex of the draw's region.
    uvec4 uRayPoseBase;
    vec4 uRayPoseOrigin;
};
layout(std430, binding = 4) writeonly buffer RayPoseVertices
{
    vec4 uRayPoseVertices[];
};

void WriteRayPose(vec3 position, vec2 texCoord, float alpha, vec3 light)
{
    uint slot = (uRayPoseBase.x + uint(gl_VertexIndex)) * 2u;
    uRayPoseVertices[slot] = vec4(position - uRayPoseOrigin.xyz, texCoord.x);
    uRayPoseVertices[slot + 1u] = vec4(texCoord.y, alpha,
        uintBitsToFloat(packUnorm4x8(vec4(clamp(light / 510.0, 0.0, 1.0), 0.0))), 0.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
