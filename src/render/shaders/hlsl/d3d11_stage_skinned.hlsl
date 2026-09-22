
cbuffer BonePalette : register(b1)
{
    float4x4 bones[128];
};
struct ActorBoneLighting
{
    float4 endpointNormal;
    float4 legacyNormal;
};
cbuffer ActorLighting : register(b2)
{
    ActorBoneLighting boneLighting[128];
};
struct VSInput
{
    float3 position : POSITION;
    float4 normal : NORMAL;
    float boneIndex : BLENDINDICES;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
float4 EvaluateObjectLight(float4 legacyNormal, uint boneIndex)
{
    float4 coefficient = legacyNormal.w > 0.5f
        ? boneLighting[boneIndex].endpointNormal
        : boneLighting[boneIndex].legacyNormal;
    // Both the source normal and the matrix/light coefficients have already
    // been converted from 24.8 fixed point. Restore the one remaining fONE
    // factor used by AddObjectVertex; 65536 would apply that conversion twice
    // and saturate normals facing the light.
    float shade = floor(dot(float4(legacyNormal.xyz, 1.0f), coefficient) * 256.0f);
    if(legacyNormal.w > 0.5f)
    {
        shade = floor(abs(shade) / 140.0f);
        return float4(110.0f + shade,
            110.0f + floor(shade * 0.93f),
            110.0f + floor(shade * 0.84f), 255.0f);
    }
    shade = trunc(shade / 364.0f) + 208.0f;
    return float4(shade, shade, shade, 255.0f);
}
VSOutput VSMain(VSInput input)
{
    VSOutput output;
	uint boneIndex = (uint)(input.boneIndex + 0.5f);
	float4 world = mul(float4(input.position, 1.0f), bones[boneIndex]);
    // Build the inverse-transpose direction from cofactors. This also handles
    // nonuniform scale and the mirrored Y/Z coordinate conversion. Source xyz
    // is already (endpoint - position)/256: never subtract position again.
    float3 bx = bones[boneIndex][0].xyz;
    float3 by = bones[boneIndex][1].xyz;
    float3 bz = bones[boneIndex][2].xyz;
    float determinant = dot(bx, cross(by, bz));
    float3 normal = input.normal.x * cross(by, bz) +
        input.normal.y * cross(bz, bx) + input.normal.z * cross(bx, by);
    normal *= determinant < 0.0f ? -1.0f : 1.0f;
    output.shadingNormal = input.normal.w > 0.5f && abs(determinant) > 1e-12f
        ? normal * rsqrt(max(dot(normal, normal), 1e-20f)) : float3(0, 0, 0);
    output.position = mul(float4(world.xyz, 1.0f), worldViewProjection);
	float4 legacyLight = EvaluateObjectLight(input.normal, boneIndex) + colorAdjustment;
    output.legacyLight = legacyLight;
    float4 vertexPointLight = 0.0f;
    if(pointLightParameters.y <= 0.5f)
    {
        vertexPointLight = EvaluatePointLights(world.xyz);
        legacyLight += vertexPointLight;
    }
    output.diffuse = saturate(legacyLight / 255.0f);
    output.specular = saturate((legacyLight.rgb - 256.0f) / 255.0f);
    float colorClipLevel = colorClipParameters.x > 0.5f
        ? clamp(floor(max(output.position.w - colorClipParameters.y, 0.0f)
            * colorClipParameters.z), 0.0f, 255.0f) / 256.0f
        : 0.0f;
    output.colorClipLevel = colorClipLevel;
    output.diffuse *= 1.0f - colorClipLevel;
    output.specular = lerp(output.specular, colorClipTarget.rgb, colorClipLevel);
    output.uv0 = input.uv0 + textureStages[0].xy;
    output.uv1 = (actorMaterialParameters.x > 0.5 ? input.uv0 : input.uv1) + textureStages[1].xy;
    output.uv2 = input.uv2 + textureStages[2].xy;
    output.uv3 = input.uv3 + textureStages[3].xy;
    output.uv4 = input.uv4 + textureStages[4].xy;
    output.uv5 = input.uv5 + textureStages[5].xy;
    output.uv6 = input.uv6 + textureStages[6].xy;
    output.uv7 = input.uv7 + textureStages[7].xy;
    output.fogAmount = fogParameters.x > 0.5f
        ? saturate((output.position.w - fogParameters.y) * fogParameters.z)
        : 0.0f;
    output.shadowReceiverPosition = world.xyz - shadowReceiverOrigin;
    output.lightPosition0 = mul(world, lightViewProjection[0]);
    output.lightPosition1 = mul(world, lightViewProjection[1]);
    output.lightPosition2 = mul(world, lightViewProjection[2]);
    if(environmentAmbient.w > 0.5f) output.diffuse = vertexPointLight;
    output.position = ApplyActorOutlineOffset(output.position);
    return output;
}
