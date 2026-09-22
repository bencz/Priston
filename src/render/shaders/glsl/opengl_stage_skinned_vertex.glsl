
in vec3 aPosition;
in vec4 aNormal;
in float aBoneIndex;
in vec2 aTexCoord0;
in vec2 aTexCoord1;
in vec2 aTexCoord2;
in vec2 aTexCoord3;
in vec2 aTexCoord4;
in vec2 aTexCoord5;
in vec2 aTexCoord6;
in vec2 aTexCoord7;
centroid out vec4 vDiffuse;
centroid out vec3 vSpecular;
centroid out vec4 vLegacyLight;
out float vColorClipLevel;
centroid out vec2 vTexCoord[8];
out vec2 vTexCoordCenter[8];
out float vFogAmount;
out vec3 vShadowReceiverPosition;
out vec3 vShadingNormal;
out vec4 vLightPosition0;
out vec4 vLightPosition1;
out vec4 vLightPosition2;
vec4 EvaluateObjectLight(vec4 legacyNormal, int boneIndex)
{
    vec4 coefficient = legacyNormal.w > 0.5
        ? uBoneLighting[boneIndex].endpointNormal
        : uBoneLighting[boneIndex].legacyNormal;
    // Both the source normal and the matrix/light coefficients have already
    // been converted from 24.8 fixed point. Restore the one remaining fONE
    // factor used by AddObjectVertex; 65536 would apply that conversion twice
    // and saturate normals facing the light.
    float shade = floor(dot(vec4(legacyNormal.xyz, 1.0), coefficient) * 256.0);
    if(legacyNormal.w > 0.5)
    {
        shade = floor(abs(shade) / 140.0);
        return vec4(110.0 + shade,
            110.0 + floor(shade * 0.93),
            110.0 + floor(shade * 0.84), 255.0);
    }
    shade = trunc(shade / 364.0) + 208.0;
    return vec4(shade, shade, shade, 255.0);
}
void main()
{
    int boneIndex = int(aBoneIndex + 0.5);
    mat4 bone = uBones[boneIndex];
    vec4 worldPosition = bone * vec4(aPosition, 1.0);
    // Cofactor inverse transpose handles nonuniform scale and mirrored Y/Z.
    // aNormal.xyz is already (endpoint - position)/256, not an endpoint.
    vec3 bx = bone[0].xyz, by = bone[1].xyz, bz = bone[2].xyz;
    float determinant = dot(bx, cross(by, bz));
    vec3 normal = aNormal.x * cross(by, bz) + aNormal.y * cross(bz, bx) +
        aNormal.z * cross(bx, by);
    normal *= determinant < 0.0 ? -1.0 : 1.0;
    vShadingNormal = aNormal.w > 0.5 && abs(determinant) > 1e-12
        ? normal * inversesqrt(max(dot(normal, normal), 1e-20)) : vec3(0.0);
    gl_Position = uWorldViewProjection * vec4(worldPosition.xyz, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowReceiverPosition = worldPosition.xyz - vec3(uShadowReceiverOriginX,
        uShadowReceiverOriginY, uShadowReceiverOriginZ);
    vLightPosition0 = uLightViewProjection[0] * vec4(worldPosition.xyz, 1.0);
    vLightPosition1 = uLightViewProjection[1] * vec4(worldPosition.xyz, 1.0);
    vLightPosition2 = uLightViewProjection[2] * vec4(worldPosition.xyz, 1.0);
    vec4 legacyLight = EvaluateObjectLight(aNormal, boneIndex) + uColorAdjustment;
    vLegacyLight = legacyLight;
    vec4 vertexPointLight = vec4(0.0);
    if(uPointLightParameters.y <= 0.5)
    {
        vertexPointLight = EvaluatePointLights(worldPosition.xyz);
        legacyLight += vertexPointLight;
    }
    vDiffuse = clamp(legacyLight, 0.0, 255.0) / 255.0;
    vSpecular = clamp(legacyLight.rgb - vec3(256.0), 0.0, 255.0) / 255.0;
    float colorClipLevel = uColorClipParameters.x > 0.5
        ? clamp(floor(max(gl_Position.w - uColorClipParameters.y, 0.0)
            * uColorClipParameters.z), 0.0, 255.0) / 256.0
        : 0.0;
    vColorClipLevel = colorClipLevel;
    vDiffuse *= 1.0 - colorClipLevel;
    vSpecular = mix(vSpecular, uColorClipTarget.rgb, colorClipLevel);
    vTexCoord[0] = aTexCoord0 + uTextureStage[0].xy;
    vTexCoord[1] = (uActorMaterialParameters.x > 0.5 ? aTexCoord0 : aTexCoord1) + uTextureStage[1].xy;
    vTexCoord[2] = aTexCoord2 + uTextureStage[2].xy;
    vTexCoord[3] = aTexCoord3 + uTextureStage[3].xy;
    vTexCoord[4] = aTexCoord4 + uTextureStage[4].xy;
    vTexCoord[5] = aTexCoord5 + uTextureStage[5].xy;
    vTexCoord[6] = aTexCoord6 + uTextureStage[6].xy;
    vTexCoord[7] = aTexCoord7 + uTextureStage[7].xy;
    for(int stage = 0; stage < 8; ++stage)
        vTexCoordCenter[stage] = vTexCoord[stage];
    vFogAmount = uFogParameters.x > 0.5
        ? clamp((gl_Position.w - uFogParameters.y) * uFogParameters.z, 0.0, 1.0)
        : 0.0;
    // Reuse this interpolator: environment mode reconstructs diffuse in FS.
    if(uEnvironmentAmbient.w > 0.5) vDiffuse = vertexPointLight;
    gl_Position = ApplyActorOutlineOffset(gl_Position);
}
