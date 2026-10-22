// The frame's ray-traced scene (VulkanRayScene): the shadow casters' triangles
// in one acceleration structure, around the shadow receiver origin. Needs
// GL_EXT_ray_query and GL_EXT_nonuniform_qualifier.

layout(binding = 4) uniform accelerationStructureEXT uRayScene;
// One geometry per caster range: its first pose vertex and index, the cutout
// texture, flags (1 native material, 2 textured native material, 4 unlit native
// material), the alpha
// reference, the native material's base alpha, the base color image
// (kRayNoTexture without one) and the base color factor (unorm8 RGB).
struct RayGeometry
{
    uint vertexBase;
    uint firstIndex;
    uint texture;
    uint flags;
    float alphaRef;
    float baseAlpha;
    uint colorTexture;
    uint baseColor;
};
const uint kRayNoTexture = 0xFFFFFFFFu;
layout(std430, binding = 5) readonly buffer RayGeometries
{
    RayGeometry uRayGeometries[];
};
// Two vectors per posed vertex: xyz position and u, then v, vertex alpha and
// the packed authored light (ray_pose.glsl).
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

struct RayHit
{
    float t;
    uint geometry;
    uint primitive;
    vec2 barycentrics;
};

// The first opaque caster along a unit direction within tMax; false when none.
// anyHit stops at the first opaque hit found (not necessarily the closest).
bool TraceCaster(vec3 origin, vec3 direction, float tMax, bool anyHit, out RayHit hit)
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
    if(rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT)
        return false;
    hit.t = rayQueryGetIntersectionTEXT(query, true);
    hit.geometry = uint(rayQueryGetIntersectionGeometryIndexEXT(query, true));
    hit.primitive = uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, true));
    hit.barycentrics = rayQueryGetIntersectionBarycentricsEXT(query, true);
    return true;
}

// Distance to the first opaque caster, or a negative value without one.
float TraceCasterDistance(vec3 origin, vec3 direction, float tMax, bool anyHit)
{
    RayHit hit;
    return TraceCaster(origin, direction, tMax, anyHit, hit) ? hit.t : -1.0;
}

// The surface a ray hit, for shading: scene-relative position, the geometric
// normal facing the ray, authored light, base color (rgb, linear for native
// materials) and whether the material is native, and unlit.
struct RaySurface
{
    vec3 position;
    vec3 normal;
    vec3 light;
    vec3 albedo;
    bool native;
    bool unlit;
};

// Reads hit's triangle. The base color is filtered as a ray cone (Akenine-
// Moller et al. 2019) whose width grows by spread per unit of distance.
RaySurface RayHitSurface(RayHit hit, vec3 origin, vec3 direction, float spread)
{
    RayGeometry record = uRayGeometries[hit.geometry];
    uint first = record.firstIndex + hit.primitive * 3u;
    vec3 weights = vec3(1.0 - hit.barycentrics.x - hit.barycentrics.y, hit.barycentrics);
    vec3 positions[3];
    vec2 uvs[3];
    RaySurface surface;
    surface.light = vec3(0.0);
    vec2 uv = vec2(0.0);
    for(int corner = 0; corner < 3; ++corner)
    {
        uint slot = (record.vertexBase + uRayIndices[first + uint(corner)]) * 2u;
        vec4 position = uRayVertices[slot], attributes = uRayVertices[slot + 1u];
        positions[corner] = position.xyz;
        uvs[corner] = vec2(position.w, attributes.x);
        uv += uvs[corner] * weights[corner];
        surface.light += unpackUnorm4x8(floatBitsToUint(attributes.z)).rgb * 510.0 * weights[corner];
    }
    vec3 edgeCross = cross(positions[1] - positions[0], positions[2] - positions[0]);
    float worldArea = length(edgeCross);
    surface.normal = worldArea > 1e-12 ? edgeCross / worldArea : -direction;
    if(dot(surface.normal, direction) > 0.0)
        surface.normal = -surface.normal;
    surface.position = origin + direction * hit.t;
    surface.native = (record.flags & 1u) != 0u;
    surface.unlit = (record.flags & 4u) != 0u;
    surface.albedo = unpackUnorm4x8(record.baseColor).rgb;
    if(record.colorTexture != kRayNoTexture)
    {
        vec2 du = uvs[1] - uvs[0], dv = uvs[2] - uvs[0];
        float uvArea = abs(du.x * dv.y - du.y * dv.x);
        vec2 size = vec2(textureSize(uSceneTextures[nonuniformEXT(record.colorTexture)], 0));
        float cone = max(hit.t * spread, 1e-6) / max(abs(dot(surface.normal, direction)), 0.1);
        float lod = 0.5 * log2(max(uvArea * size.x * size.y, 1e-12) / max(worldArea, 1e-12)) + log2(cone);
        surface.albedo *= textureLod(uSceneTextures[nonuniformEXT(record.colorTexture)], uv, max(lod, 0.0)).rgb;
    }
    return surface;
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
