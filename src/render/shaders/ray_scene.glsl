// The frame's ray-traced scene (VulkanRayScene): the shadow casters' triangles
// in one acceleration structure, around the shadow receiver origin. Needs
// GL_EXT_ray_query and GL_EXT_nonuniform_qualifier.

layout(binding = 4) uniform accelerationStructureEXT uRayScene;
// One geometry per caster range: its first pose vertex and index, the cutout
// texture, flags (1 native material, 2 textured native material), the alpha
// reference and the native material's base alpha.
struct RayGeometry
{
    uint vertexBase;
    uint firstIndex;
    uint texture;
    uint flags;
    float alphaRef;
    float baseAlpha;
    float reserved0;
    float reserved1;
};
layout(std430, binding = 5) readonly buffer RayGeometries
{
    RayGeometry uRayGeometries[];
};
// Two vectors per posed vertex: xyz position and u, then v and vertex alpha.
layout(std430, binding = 6) readonly buffer RayVertices
{
    vec4 uRayVertices[];
};
layout(std430, binding = 7) readonly buffer RayIndices
{
    uint uRayIndices[];
};
layout(set = 1, binding = 0) uniform sampler2D uSceneTextures[];

// The cutout test of shadow.frag at a candidate hit.
bool RayCasterOpaque(uint geometry, uint primitive, vec2 barycentrics)
{
    RayGeometry record = uRayGeometries[geometry];
    uint first = record.firstIndex + primitive * 3u;
    vec3 weights = vec3(1.0 - barycentrics.x - barycentrics.y, barycentrics);
    vec2 uv = vec2(0.0);
    float vertexAlpha = 0.0;
    for(int corner = 0; corner < 3; ++corner)
    {
        uint slot = (record.vertexBase + uRayIndices[first + uint(corner)]) * 2u;
        vec4 position = uRayVertices[slot], attributes = uRayVertices[slot + 1u];
        uv += vec2(position.w, attributes.x) * weights[corner];
        vertexAlpha += attributes.y * weights[corner];
    }
    float texel = textureLod(uSceneTextures[nonuniformEXT(record.texture)], uv, 0.0).a;
    float alpha = (record.flags & 1u) != 0u ?
        record.baseAlpha * vertexAlpha * ((record.flags & 2u) != 0u ? texel : 1.0) : texel;
    return alpha >= record.alphaRef;
}

// Distance along a unit direction to the first opaque caster, or a negative
// value when none lies within tMax. anyHit stops at the first opaque hit found
// (not necessarily the closest).
float TraceCasterDistance(vec3 origin, vec3 direction, float tMax, bool anyHit)
{
    rayQueryEXT query;
    rayQueryInitializeEXT(query, uRayScene, anyHit ? gl_RayFlagsTerminateOnFirstHitEXT : gl_RayFlagsNoneEXT, 0xFF,
        origin, 0.0, direction, tMax);
    while(rayQueryProceedEXT(query))
        if(rayQueryGetIntersectionTypeEXT(query, false) == gl_RayQueryCandidateIntersectionTriangleEXT &&
            RayCasterOpaque(rayQueryGetIntersectionGeometryIndexEXT(query, false),
                rayQueryGetIntersectionPrimitiveIndexEXT(query, false),
                rayQueryGetIntersectionBarycentricsEXT(query, false)))
            rayQueryConfirmIntersectionEXT(query);
    return rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT ? -1.0 :
        rayQueryGetIntersectionTEXT(query, true);
}

// One shadow ray toward a point of the sun's disc (angular radius tangent);
// noise picks the point, so temporal antialiasing integrates the penumbra.
float TraceSunVisibility(vec3 origin, vec3 toSun, float tangent, vec2 noise, float tMax)
{
    vec3 axis = abs(toSun.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangentX = normalize(cross(axis, toSun));
    vec3 tangentY = cross(toSun, tangentX);
    float radius = tangent * sqrt(noise.x);
    float angle = 6.28318530718 * noise.y;
    vec3 direction = normalize(toSun + (tangentX * cos(angle) + tangentY * sin(angle)) * radius);
    return TraceCasterDistance(origin, direction, tMax, true) < 0.0 ? 1.0 : 0.0;
}
