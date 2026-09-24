cbuffer BonePalette : register(b1)
{
    float4x4 bones[256];
};
struct ActorNormalMatrix
{
    float4 rows[3];
};
cbuffer ActorNormals : register(b2)
{
    ActorNormalMatrix normalMatrices[256];
};

float3 SkinUnit(float3 value)
{
    float scale = max(max(abs(value.x), abs(value.y)), abs(value.z));
    if(scale == 0.0f) return 0.0f;
    value /= scale;
    return value * rsqrt(dot(value, value));
}

float4x4 SkinTransform(float4 joints, float4 weights)
{
    float4x4 result = 0.0f;
    [unroll] for(int i = 0; i < 4; ++i)
        if(weights[i] > 0.0f) result += bones[(uint)(joints[i] + 0.5f)] * weights[i];
    return result;
}

float3 SkinPosition(float4x4 transform, float3 position)
{
    return mul(float4(position, 1.0f), transform).xyz + actorOrigin.xyz;
}

void SkinDirections(float4x4 transform, float3 sourceNormal, float4 sourceTangent,
    float4 joints, float4 weights, out float3 normal, out float4 tangent)
{
    normal = 0.0f;
    [unroll] for(int i = 0; i < 4; ++i)
    {
        if(weights[i] <= 0.0f) continue;
        uint joint = (uint)(joints[i] + 0.5f);
        float3 value = float3(dot(normalMatrices[joint].rows[0].xyz, sourceNormal),
            dot(normalMatrices[joint].rows[1].xyz, sourceNormal),
            dot(normalMatrices[joint].rows[2].xyz, sourceNormal));
        normal += SkinUnit(value) * weights[i];
    }
    normal = SkinUnit(normal);
    float3 direction = mul(sourceTangent.xyz, (float3x3)transform);
    tangent.xyz = SkinUnit(direction - normal * dot(normal, direction));
    tangent.w = sourceTangent.w * (determinant((float3x3)transform) < 0.0f ? -1.0f : 1.0f);
}

float4 SkinVertexLight(float4x4 transform, float3 sourceDirection, float mode, float4 color)
{
    if(mode < 0.5f) return color;
    float3 direction = mode < 1.5f ? mul(sourceDirection, (float3x3)transform) : mul(sourceDirection, (float3x3)bones[0]);
    float3 fixedDirection = trunc(direction * actorSkinLight.w);
    float shade = floor(dot(fixedDirection, actorSkinLight.xyz) / 256.0f);
    float3 light;
    if(mode < 1.5f)
    {
        shade = floor(abs(shade) / 140.0f);
        light = 110.0f + float3(shade, floor(shade * 0.93f), floor(shade * 0.84f));
    }
    else light = trunc(shade / 364.0f) + 208.0f;
    light -= floor((light + 32768.0f) / 65536.0f) * 65536.0f;
    return float4(light, 255.0f);
}
