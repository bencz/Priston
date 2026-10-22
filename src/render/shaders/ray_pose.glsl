// Ray-traced scene capture (VulkanRayScene): a caster draw writes each vertex
// it references, displaced and relative to the scene origin, instead of
// rasterizing. Two vectors per vertex: xyz and u, then v and vertex alpha.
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

void WriteRayPose(vec3 position, vec2 texCoord, float alpha)
{
    uint slot = (uRayPoseBase.x + uint(gl_VertexIndex)) * 2u;
    uRayPoseVertices[slot] = vec4(position - uRayPoseOrigin.xyz, texCoord.x);
    uRayPoseVertices[slot + 1u] = vec4(texCoord.y, alpha, 0.0, 0.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
