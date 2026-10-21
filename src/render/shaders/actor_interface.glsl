// BonePalette and ActorNormals mirror the 256-bone renderer contract
// (kMaxSkinningBones, ActorNormalMatrix).
layout(std140, binding = 1) uniform BonePalette
{
    mat4 uBones[256];
};
struct ActorNormalMatrix
{
    vec4 rows[3];
};
layout(std140, binding = 2) uniform ActorNormals
{
    ActorNormalMatrix uNormalMatrices[256];
};

vec3 SkinUnit(vec3 value)
{
    float scale = max(max(abs(value.x), abs(value.y)), abs(value.z));
    if(scale == 0.0) return vec3(0.0);
    value /= scale;
    return value * inversesqrt(dot(value, value));
}

mat4 SkinTransform(vec4 joints, vec4 weights)
{
    mat4 result = mat4(0.0);
    for(int i = 0; i < 4; ++i)
        if(weights[i] > 0.0) result += uBones[int(joints[i] + 0.5)] * weights[i];
    return result;
}

vec3 SkinPosition(mat4 transform, vec3 position)
{
    return (transform * vec4(position, 1.0)).xyz + uActorOrigin.xyz;
}

void SkinDirections(mat4 transform, vec3 sourceNormal, vec4 sourceTangent,
    vec4 joints, vec4 weights, out vec3 normal, out vec4 tangent)
{
    normal = vec3(0.0);
    for(int i = 0; i < 4; ++i)
    {
        if(weights[i] <= 0.0) continue;
        int joint = int(joints[i] + 0.5);
        vec3 value = vec3(dot(uNormalMatrices[joint].rows[0].xyz, sourceNormal),
            dot(uNormalMatrices[joint].rows[1].xyz, sourceNormal),
            dot(uNormalMatrices[joint].rows[2].xyz, sourceNormal));
        normal += SkinUnit(value) * weights[i];
    }
    normal = SkinUnit(normal);
    vec3 direction = mat3(transform) * sourceTangent.xyz;
    tangent.xyz = SkinUnit(direction - normal * dot(normal, direction));
    tangent.w = sourceTangent.w * (determinant(mat3(transform)) < 0.0 ? -1.0 : 1.0);
}

vec4 SkinVertexLight(mat4 transform, vec3 sourceDirection, float mode, vec4 color)
{
    if(mode < 0.5) return color;
    vec3 direction = mode < 1.5 ? mat3(transform) * sourceDirection : mat3(uBones[0]) * sourceDirection;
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
