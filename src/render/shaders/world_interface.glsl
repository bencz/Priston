// Interpolators of the stage and actor programs. Thirteen vectors plus the
// position fit the 16 output registers of a Direct3D 10.0 vertex shader.
#ifdef PRISTON_VERTEX_SHADER
#define WORLD_VARYING out
#else
#define WORLD_VARYING in
#endif
// Environment-lit surfaces and native materials carry the vertex lamps here;
// classic surfaces carry their saturated vertex light.
layout(location = 0) centroid WORLD_VARYING vec4 vDiffuse;
layout(location = 1) centroid WORLD_VARYING vec4 vLegacyLight;
// Classic surfaces: overflow light (xyz) and colour-clip level (w). Native
// materials: tangent (xyz) and bitangent sign (w).
layout(location = 2) centroid WORLD_VARYING vec4 vSpecularClip;
// Stage coordinates two per vector: centroid ones are sampled, the pixel-centre
// copies give derivatives that do not jump at multisampled edges.
layout(location = 3) centroid WORLD_VARYING vec4 vTexCoord01;
layout(location = 4) centroid WORLD_VARYING vec4 vTexCoord23;
layout(location = 5) centroid WORLD_VARYING vec4 vTexCoord45;
layout(location = 6) centroid WORLD_VARYING vec4 vTexCoord67;
layout(location = 7) WORLD_VARYING vec4 vTexCoordCenter01;
layout(location = 8) WORLD_VARYING vec4 vTexCoordCenter23;
layout(location = 9) WORLD_VARYING vec4 vTexCoordCenter45;
layout(location = 10) WORLD_VARYING vec4 vTexCoordCenter67;
// xyz world position relative to the receiver origin, w fog amount.
layout(location = 11) WORLD_VARYING vec4 vReceiverFog;
// xyz shading normal; w one where a character computes its light from the
// sun (its ambient takes the local probe's indirect light).
layout(location = 12) WORLD_VARYING vec4 vShadingNormalLight;

#define vShadingNormal vShadingNormalLight.xyz
#define vComputedLight vShadingNormalLight.w
#define vSpecular vSpecularClip.xyz
#define vColorClipLevel vSpecularClip.w
#define vShadowReceiverPosition vReceiverFog.xyz
#define vFogAmount vReceiverFog.w

// I is a literal stage index; sampler arrays take constant indices.
#define STAGE_UV(I) STAGE_UV_##I
#define STAGE_UV_CENTER(I) STAGE_UV_CENTER_##I
#define STAGE_UV_0 vTexCoord01.xy
#define STAGE_UV_1 vTexCoord01.zw
#define STAGE_UV_2 vTexCoord23.xy
#define STAGE_UV_3 vTexCoord23.zw
#define STAGE_UV_4 vTexCoord45.xy
#define STAGE_UV_5 vTexCoord45.zw
#define STAGE_UV_6 vTexCoord67.xy
#define STAGE_UV_7 vTexCoord67.zw
#define STAGE_UV_CENTER_0 vTexCoordCenter01.xy
#define STAGE_UV_CENTER_1 vTexCoordCenter01.zw
#define STAGE_UV_CENTER_2 vTexCoordCenter23.xy
#define STAGE_UV_CENTER_3 vTexCoordCenter23.zw
#define STAGE_UV_CENTER_4 vTexCoordCenter45.xy
#define STAGE_UV_CENTER_5 vTexCoordCenter45.zw
#define STAGE_UV_CENTER_6 vTexCoordCenter67.xy
#define STAGE_UV_CENTER_7 vTexCoordCenter67.zw

#ifdef PRISTON_VERTEX_SHADER
// Writes the stage coordinates: authored UVs plus each stage's animated offset.
// Equipment overlays without authored UV1 read UV0 for their second stage.
void WriteStageCoordinates(vec2 uv0, vec2 uv1, vec2 uv2, vec2 uv3, vec2 uv4, vec2 uv5, vec2 uv6, vec2 uv7)
{
    vec2 second = uActorMaterialParameters.x > 0.5 ? uv0 : uv1;
    vTexCoord01 = vec4(uv0 + uTextureStage[0].xy, second + uTextureStage[1].xy);
    vTexCoord23 = vec4(uv2 + uTextureStage[2].xy, uv3 + uTextureStage[3].xy);
    vTexCoord45 = vec4(uv4 + uTextureStage[4].xy, uv5 + uTextureStage[5].xy);
    vTexCoord67 = vec4(uv6 + uTextureStage[6].xy, uv7 + uTextureStage[7].xy);
    vTexCoordCenter01 = vTexCoord01;
    vTexCoordCenter23 = vTexCoord23;
    vTexCoordCenter45 = vTexCoord45;
    vTexCoordCenter67 = vTexCoord67;
}

// The shared outputs of the stage and actor vertex shaders. worldPosition is
// absolute; legacyLight is the vertex light before the colour adjustment.
void WriteWorldOutputs(vec3 worldPosition, vec3 normal, vec4 tangent, vec4 legacyLight)
{
    worldPosition += SurfaceDisplacement(worldPosition, uSurfaceMotion.z);
    gl_Position = uWorldViewProjection * vec4(worldPosition, 1.0);
    vShadowReceiverPosition = worldPosition - ReceiverOrigin();
    legacyLight += uColorAdjustment;
    vLegacyLight = legacyLight;
    vShadingNormal = normal;
    vComputedLight = 0.0;
    vec4 vertexPointLight = vec4(0.0);
    if(uPointLightParameters.y <= 0.5)
    {
        vertexPointLight = EvaluatePointLights(worldPosition);
        legacyLight += vertexPointLight;
    }
    vDiffuse = clamp(legacyLight, 0.0, 255.0) / 255.0;
    vSpecular = clamp(legacyLight.rgb - vec3(256.0), 0.0, 255.0) / 255.0;
    float colorClipLevel = uColorClipParameters.x > 0.5
        ? clamp(floor(max(gl_Position.w - uColorClipParameters.y, 0.0) * uColorClipParameters.z), 0.0, 255.0) / 256.0
        : 0.0;
    vColorClipLevel = colorClipLevel;
    vDiffuse *= 1.0 - colorClipLevel;
    vSpecular = mix(vSpecular, uColorClipTarget.rgb, colorClipLevel);
    // w: share of the fog removed for the field (zero keeps all of it).
    vFogAmount = uFogParameters.x > 0.5 ?
        saturate((gl_Position.w - uFogParameters.y) * uFogParameters.z) * (1.0 - uFogParameters.w) : 0.0;
    // Environment-lit surfaces and native materials add vertex lamps to their own base light.
    if(uEnvironmentAmbient.w > 0.5 || uMaterialParameters.x > 0.5) vDiffuse = vertexPointLight;
    if(uMaterialParameters.x > 0.5) vSpecularClip = tangent;
    gl_Position = ApplyActorOutlineOffset(gl_Position);
    gl_Position.xy += uOutputParameters.zw * gl_Position.w;
}
#else
// Light-space position for a directional cascade. The cascades are orthographic,
// so transforming the interpolated position equals interpolating the transform.
vec4 CascadePosition(int cascade)
{
    return uLightViewProjection[cascade] * vec4(vShadowReceiverPosition + ReceiverOrigin(), 1.0);
}
#endif
