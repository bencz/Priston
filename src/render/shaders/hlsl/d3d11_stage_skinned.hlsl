struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    int4 light : COLOR0;
    float4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float3 lightingVector : NORMAL1;
    float lightingMode : COLOR1;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
VSOutput VSMain(VSInput input)
{
    float4x4 skin = SkinTransform(input.joints, input.weights);
    float3 skinnedPosition = SkinPosition(skin, input.position);
    float3 skinnedNormal;
    float4 skinnedTangent;
    SkinDirections(skin, input.normal, input.tangent, input.joints, input.weights, skinnedNormal, skinnedTangent);
    VSOutput output;
    output.position = mul(float4(skinnedPosition, 1.0f), worldViewProjection);
    float4 legacyLight = SkinVertexLight(skin, input.lightingVector, input.lightingMode, float4(input.light)) + colorAdjustment;
    output.legacyLight = legacyLight;
    output.shadingNormal = skinnedNormal;
    float4 vertexPointLight = 0.0f;
    if(pointLightParameters.y <= 0.5f)
    {
        vertexPointLight = EvaluatePointLights(skinnedPosition);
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
    float4 worldPosition = float4(skinnedPosition, 1.0f);
    output.shadowReceiverPosition = worldPosition.xyz - shadowReceiverOrigin;
    output.lightPosition0 = mul(worldPosition, lightViewProjection[0]);
    output.lightPosition1 = mul(worldPosition, lightViewProjection[1]);
    output.lightPosition2 = mul(worldPosition, lightViewProjection[2]);
    // Environment-lit surfaces and native materials add vertex lamps to their own base light.
    if(environmentAmbient.w > 0.5f || materialParameters.x > 0.5f) output.diffuse = vertexPointLight;
    // Native materials reuse the legacy overflow/clip interpolators for TBN.
    if(materialParameters.x > 0.5f)
    {
        output.specular = skinnedTangent.xyz;
        output.colorClipLevel = skinnedTangent.w;
    }
    output.position = ApplyActorOutlineOffset(output.position);
    return output;
}
