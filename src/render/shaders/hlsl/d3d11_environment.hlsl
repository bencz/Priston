// Environment probe filtering. The source cube stores the captured backdrop in
// sRGB and is sampled as linear radiance through its sRGB view.
TextureCube sourceCube : register(t0);
SamplerState cubeSampler : register(s0);
cbuffer EnvironmentConstants : register(b0)
{
    // x face, y perceptual roughness, z source mip count, w pass (0 specular, 1 irradiance).
    float4 parameters;
    // x target size, y source base size.
    float4 sizes;
};
struct VSOut { float4 position : SV_POSITION; };
VSOut VSMain(uint vertexId : SV_VertexID)
{
    float2 positions[3] = { float2(-1.0, -1.0), float2(-1.0, 3.0), float2(3.0, -1.0) };
    VSOut output;
    output.position = float4(positions[vertexId], 0.0, 1.0);
    return output;
}
static const float kPi = 3.14159265359;
// Mirrors CubeFaceDirection in render/shared/EnvironmentProbe.cpp.
float3 FaceDirection(uint face, float2 st)
{
    float u = 2.0 * st.x - 1.0, v = 2.0 * st.y - 1.0;
    float3 direction = face == 0 ? float3(1.0, -v, -u) : face == 1 ? float3(-1.0, -v, u) :
        face == 2 ? float3(u, 1.0, v) : face == 3 ? float3(u, -1.0, -v) :
        face == 4 ? float3(u, -v, 1.0) : float3(-u, -v, -1.0);
    return normalize(direction);
}
float RadicalInverse(uint bits)
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return bits * 2.3283064365386963e-10;
}
float2 Hammersley(uint index, uint count)
{
    return float2((index + 0.5) / count, RadicalInverse(index));
}
void Basis(float3 n, out float3 t, out float3 b)
{
    float3 up = abs(n.y) < 0.999 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
    t = normalize(cross(up, n));
    b = cross(n, t);
}
float3 Specular(float3 n, float roughness)
{
    if(roughness <= 0.0)
        return sourceCube.SampleLevel(cubeSampler, n, 0.0).rgb;
    const uint count = 64;
    float a = roughness * roughness, a2 = a * a;
    float3 t, b;
    Basis(n, t, b);
    // Solid angle of one base texel; samples read the mip matching their own.
    float texelAngle = 4.0 * kPi / (6.0 * sizes.y * sizes.y);
    float3 sum = 0.0;
    float weight = 0.0;
    for(uint i = 0; i < count; ++i)
    {
        float2 xi = Hammersley(i, count);
        float phi = 2.0 * kPi * xi.x;
        float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (a2 - 1.0) * xi.y));
        float sinTheta = sqrt(max(0.0, 1.0 - cosTheta * cosTheta));
        float3 h = normalize(t * (sinTheta * cos(phi)) + b * (sinTheta * sin(phi)) + n * cosTheta);
        float3 l = 2.0 * dot(n, h) * h - n;
        float nl = dot(n, l);
        if(nl <= 0.0)
            continue;
        float nh = saturate(dot(n, h));
        float denominator = nh * nh * (a2 - 1.0) + 1.0;
        float pdf = a2 / (kPi * denominator * denominator) * 0.25;
        float sampleAngle = 1.0 / (count * max(pdf, 1e-6));
        float lod = clamp(0.5 * log2(sampleAngle / texelAngle) + 1.0, 0.0, parameters.z - 1.0);
        sum += sourceCube.SampleLevel(cubeSampler, l, lod).rgb * nl;
        weight += nl;
    }
    return weight > 0.0 ? sum / weight : sourceCube.SampleLevel(cubeSampler, n, 0.0).rgb;
}
// Cosine-weighted mean radiance (irradiance / pi) of the hemisphere around n.
float3 Irradiance(float3 n)
{
    const uint count = 256;
    float3 t, b;
    Basis(n, t, b);
    float lod = max(parameters.z - 5.0, 0.0);
    float3 sum = 0.0;
    for(uint i = 0; i < count; ++i)
    {
        float2 xi = Hammersley(i, count);
        float phi = 2.0 * kPi * xi.x;
        float cosTheta = sqrt(1.0 - xi.y), sinTheta = sqrt(xi.y);
        float3 l = t * (sinTheta * cos(phi)) + b * (sinTheta * sin(phi)) + n * cosTheta;
        sum += sourceCube.SampleLevel(cubeSampler, l, lod).rgb;
    }
    return sum / count;
}
float MeanLuminance()
{
    float lod = parameters.z - 1.0;
    float3 sum = sourceCube.SampleLevel(cubeSampler, float3(1, 0, 0), lod).rgb +
        sourceCube.SampleLevel(cubeSampler, float3(-1, 0, 0), lod).rgb +
        sourceCube.SampleLevel(cubeSampler, float3(0, 1, 0), lod).rgb +
        sourceCube.SampleLevel(cubeSampler, float3(0, -1, 0), lod).rgb +
        sourceCube.SampleLevel(cubeSampler, float3(0, 0, 1), lod).rgb +
        sourceCube.SampleLevel(cubeSampler, float3(0, 0, -1), lod).rgb;
    return dot(sum / 6.0, float3(0.2126, 0.7152, 0.0722));
}
float4 PSMain(VSOut input) : SV_TARGET
{
    float3 n = FaceDirection((uint)parameters.x, input.position.xy / sizes.x);
    if(parameters.w > 0.5)
        return float4(Irradiance(n), MeanLuminance());
    return float4(Specular(n, parameters.y), 1.0);
}
