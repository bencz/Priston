// The instance's palette (kSkinningPaletteFloats a bone, VulkanStageRenderer::PrepareSkinningPalette): three rows of
// each bone's affine matrix, read through a window of the 256-bone renderer contract (kMaxSkinningBones) at the
// palette's offset in the frame's palettes.
layout(std140, binding = 1) uniform BonePalette
{
    vec4 uBoneRows[256 * 3];
};

// A blended bone transform: the first three rows of an affine matrix.
struct SkinMatrix
{
    vec4 r0, r1, r2;
};

SkinMatrix Bone(int joint)
{
    return SkinMatrix(uBoneRows[joint * 3], uBoneRows[joint * 3 + 1], uBoneRows[joint * 3 + 2]);
}

// The linear part, as a column-major mat3.
mat3 SkinLinear(SkinMatrix transform)
{
    return transpose(mat3(transform.r0.xyz, transform.r1.xyz, transform.r2.xyz));
}

// The normals' transform of a bone: the inverse transpose of its linear part, up to a positive scale (the cofactor
// matrix with the determinant's sign), which the normalization after it removes.
vec3 SkinNormal(SkinMatrix transform, vec3 normal)
{
    mat3 linear = SkinLinear(transform);
    mat3 cofactor = mat3(cross(linear[1], linear[2]), cross(linear[2], linear[0]), cross(linear[0], linear[1]));
    return cofactor * normal * (dot(linear[0], cofactor[0]) < 0.0 ? -1.0 : 1.0);
}

vec3 SkinUnit(vec3 value)
{
    float scale = max(max(abs(value.x), abs(value.y)), abs(value.z));
    if(scale == 0.0) return vec3(0.0);
    value /= scale;
    return value * inversesqrt(dot(value, value));
}

SkinMatrix SkinTransform(vec4 joints, vec4 weights)
{
    SkinMatrix result = SkinMatrix(vec4(0.0), vec4(0.0), vec4(0.0));
    for(int i = 0; i < 4; ++i)
        if(weights[i] > 0.0)
        {
            SkinMatrix bone = Bone(int(joints[i] + 0.5));
            result.r0 += bone.r0 * weights[i];
            result.r1 += bone.r1 * weights[i];
            result.r2 += bone.r2 * weights[i];
        }
    return result;
}

vec3 SkinPosition(SkinMatrix transform, vec3 position)
{
    vec4 point = vec4(position, 1.0);
    return vec3(dot(transform.r0, point), dot(transform.r1, point), dot(transform.r2, point)) + uActorOrigin.xyz;
}

void SkinDirections(SkinMatrix transform, vec3 sourceNormal, vec4 sourceTangent,
    vec4 joints, vec4 weights, out vec3 normal, out vec4 tangent)
{
    normal = vec3(0.0);
    for(int i = 0; i < 4; ++i)
    {
        if(weights[i] <= 0.0) continue;
        normal += SkinUnit(SkinNormal(Bone(int(joints[i] + 0.5)), sourceNormal)) * weights[i];
    }
    normal = SkinUnit(normal);
    mat3 linear = SkinLinear(transform);
    vec3 direction = linear * sourceTangent.xyz;
    tangent.xyz = SkinUnit(direction - normal * dot(normal, direction));
    tangent.w = sourceTangent.w * (determinant(linear) < 0.0 ? -1.0 : 1.0);
}

vec4 SkinVertexLight(SkinMatrix transform, vec3 sourceDirection, float mode, vec4 color)
{
    if(mode < 0.5) return color;
    vec3 direction = mode < 1.5 ? SkinLinear(transform) * sourceDirection : SkinLinear(Bone(0)) * sourceDirection;
    vec3 fixedDirection = trunc(direction * uActorSkinLight.w);
    float shade = floor(dot(fixedDirection, uActorSkinLight.xyz) / 256.0);
    vec3 light;
    if(mode < 1.5)
    {
        shade = floor(abs(shade) / 140.0);
        light = vec3(110.0) + vec3(shade, floor(shade * 0.93), floor(shade * 0.84));
    }
    else light = vec3(trunc(shade / 364.0) + 208.0);
    // Match the signed I16 light channels emitted by CPU deformation.
    light -= floor((light + 32768.0) / 65536.0) * 65536.0;
    return vec4(light, 255.0);
}
