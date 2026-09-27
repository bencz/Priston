
in vec3 aPosition;
in vec3 aNormal;
in vec4 aTangent;
in vec4 aLight;
in vec4 aJoints;
in vec4 aWeights;
in vec3 aLightingVector;
in float aLightingMode;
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
void main()
{
    mat4 skin = SkinTransform(aJoints, aWeights);
    vec3 worldPosition = SkinPosition(skin, aPosition);
    vec3 skinnedNormal;
    vec4 skinnedTangent;
    SkinDirections(skin, aNormal, aTangent, aJoints, aWeights, skinnedNormal, skinnedTangent);
    gl_Position = uWorldViewProjection * vec4(worldPosition, 1.0);
    // Shared matrices use Direct3D's [0,1] NDC depth. Convert only the clip
    // coordinate consumed by OpenGL.
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowReceiverPosition = worldPosition - vec3(uShadowReceiverOriginX,
        uShadowReceiverOriginY, uShadowReceiverOriginZ);
    vLightPosition0 = uLightViewProjection[0] * vec4(worldPosition, 1.0);
    vLightPosition1 = uLightViewProjection[1] * vec4(worldPosition, 1.0);
    vLightPosition2 = uLightViewProjection[2] * vec4(worldPosition, 1.0);
    vec4 legacyLight = SkinVertexLight(skin, aLightingVector, aLightingMode, aLight) + uColorAdjustment;
    vLegacyLight = legacyLight;
    vShadingNormal = skinnedNormal;
    vec4 vertexPointLight = vec4(0.0);
    if(uPointLightParameters.y <= 0.5)
    {
        vertexPointLight = EvaluatePointLights(worldPosition);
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
    // Environment-lit surfaces and native materials add vertex lamps to their own base light.
    if(uEnvironmentAmbient.w > 0.5 || uMaterialParameters.x > 0.5) vDiffuse = vertexPointLight;
    // Preserve the GL3.3 minimum varying budget by reusing legacy-only values.
    if(uMaterialParameters.x > 0.5)
    {
        vSpecular = skinnedTangent.xyz;
        vColorClipLevel = skinnedTangent.w;
    }
    gl_Position = ApplyActorOutlineOffset(gl_Position);
}
