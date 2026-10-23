#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef PRISTON_RAY_QUERY
#extension GL_EXT_ray_query : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
#include "common.glsl"
#include "stage_constants.glsl"
#include "world_interface.glsl"

// Material stages 0-7: classic Priston layers or native metallic/roughness
// textures, each with the sampler state its material selects.
layout(binding = 0) uniform sampler2D uTexture[8];
layout(location = 0) out vec4 fragmentColor;
// The physical sky with its clouds by direction (atmosphere.frag's sky pass):
// rgb radiance, a the clouds' transmittance; wrapping in azimuth.
layout(binding = 23) uniform sampler2D uSkyView;

#include "occlusion_receiver.glsl"
#include "shadow_receiver.glsl"
#include "point_shadow.glsl"
#include "material.glsl"
#include "screen_reflection.glsl"
#include "pbr.glsl"
// LOD cross-fade: the same ordered 4x4 dither as LodDitherKeeps in StageLod.cpp.
bool LodDitherKeeps(uvec2 pixel, float dither)
{
    const float kRank[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    float rank = (kRank[(pixel.y & 3u) * 4u + (pixel.x & 3u)] + 0.5) / 16.0;
    return dither > 0.0 ? rank < dither : rank >= -dither;
}

// The physical sky along the view ray: the sky with its clouds (the mapping of
// AtmosphereSkyViewUv) and the sun's disc, darkened toward its limb and hidden
// by the clouds in front of it.
vec3 AtmosphereRadiance()
{
    vec3 direction = normalize(vShadowReceiverPosition + ReceiverOrigin() - uCameraPosition.xyz);
    float elevation = asin(clamp(direction.y, -1.0, 1.0));
    vec2 uv = vec2(atan(direction.z, direction.x) / 6.28318530718 + 0.5,
        0.5 + 0.5 * sign(elevation) * sqrt(abs(elevation) / 1.57079632679));
    vec4 sky = textureLod(uSkyView, uv, 0.0);
    vec3 radiance = sky.rgb * uAtmosphere.y;
    float cosine = dot(direction, uAtmosphereSun.xyz);
    if(cosine > uAtmosphere.z)
    {
        float sinRadius = sqrt(1.0 - uAtmosphere.z * uAtmosphere.z);
        float edge = sqrt(max(1.0 - cosine * cosine, 0.0)) / sinRadius;
        radiance += uAtmosphereSunColor.rgb * sky.a * (1.0 - 0.6 * (1.0 - sqrt(max(1.0 - edge * edge, 0.0))));
    }
    return radiance;
}

// Developer buffer views (RenderDebugView 1 albedo, 2 normals, 3 roughness,
// 5 occlusion), display-referred; 4, the lighting view, shades in main.
vec4 DebugView(int view)
{
    vec3 dx = dFdx(vShadowReceiverPosition), dy = ScreenDdy(vShadowReceiverPosition);
    bool pbr = uMaterialParameters.x > 0.5;
    vec4 albedo = pbr ? uMaterialBaseColor : vec4(1.0);
    if(uTextureStage[0].z > 0.5)
        albedo *= pbr ? PbrStage(0, vec2(0.0)) :
            textureGrad(uTexture[0], STAGE_UV(0), dFdx(STAGE_UV_CENTER(0)), dFdy(STAGE_UV_CENTER(0)));
    if(albedo.a < uAlphaRef)
        discard;
    vec3 normal = pbr ? PbrNormal(dx, dy, vec2(0.0)) : SurfaceShadingNormal(dx, dy, vShadingNormal);
    if(view == 2)
        return vec4(normal * 0.5 + 0.5, 1.0);
    if(view == 5)
        return vec4(vec3(DisplayOcclusion(gSceneOcclusion.x)), 1.0);
    if(view == 3)
    {
        float roughness = 1.0;
        if(pbr)
        {
            roughness = uMaterialEmissiveRoughness.w;
            if(uTextureStage[2].z > 0.5)
                roughness *= PbrStage(2, vec2(0.0))[int(uMaterialChannels.x)];
        }
        return vec4(vec3(roughness), 1.0);
    }
    return vec4(pbr ? PbrEncode(albedo.rgb) : albedo.rgb, 1.0);
}

void main()
{
    if(uLodParameters.x != 0.0 && !LodDitherKeeps(uvec2(gl_FragCoord.xy), uLodParameters.x))
        discard;
    // The sky keeps the dome's coverage and fade.
    if(uAtmosphere.x > 0.5)
    {
        float alpha = vDiffuse.a;
        if(uTextureStage[0].z > 0.5)
            alpha *= textureLod(uTexture[0], STAGE_UV(0), 0.0).a;
        if(alpha < uAlphaRef)
            discard;
        vec3 sky = AtmosphereRadiance();
        fragmentColor = uOutputParameters.x > 0.5 ? vec4(sky, alpha) : vec4(LinearToSrgb(min(sky, vec3(1.0))), alpha);
        return;
    }
    vec4 color = vDiffuse;
    if(uActorOutlineOffset.w > 0.5)
    {
        if(uTextureStage[0].z > 0.5)
        {
            ivec2 size = textureSize(uTexture[0], 0);
            ivec2 texel = min(ivec2(fract(STAGE_UV(0)) * vec2(size)), size - ivec2(1));
            color.a *= texelFetch(uTexture[0], texel, 0).a;
        }
        color.rgb *= uActorOutlineColor.rgb;
        if(color.a < uAlphaRef) discard;
        fragmentColor = SceneOutput(vec4(mix(color.rgb, uFogColor.rgb, vFogAmount), color.a));
        return;
    }
    gSceneOcclusion = SceneOcclusion();
    int debugView = int(uEnvironmentProbe.z + 0.5);
    if(debugView > 0 && debugView != 4)
    {
        fragmentColor = SceneOutput(DebugView(debugView));
        return;
    }
    if(uMaterialParameters.x > 0.5)
    {
        fragmentColor = SceneOutput(ShadePbr());
        return;
    }
    vec3 specular = vSpecular;
    float additiveLight = 1.0;
    if(uEnvironmentAmbient.w > 0.5)
    {
        vec3 normal = SurfaceShadingNormal(dFdx(vShadowReceiverPosition), ScreenDdy(vShadowReceiverPosition),
            vShadingNormal);
        // A cut-out leaf lit from behind transmits part of the sun: the shadow
        // map's visibility at the leaf without incidence, so only leaves that
        // the sun reaches through the canopy glow.
        bool leaf = uSurfaceMotion.y > 0.0;
        float shadow = EvaluateDirectionalShadowCore(false, !leaf);
        float facing = dot(normal, PbrUnit(uEnvironmentToSun.xyz));
        float sunlight = leaf ? saturate(facing) * shadow : shadow;
        sunlight += uSurfaceMotion.y * saturate(-facing) * shadow *
            LeafTransmission(ReceiverOrigin() + vShadowReceiverPosition);
        vec4 light = vLegacyLight;
        vec3 ambient = vComputedLight > 0.5 ?
            ClassicLocalAmbient(ReceiverOrigin() + vShadowReceiverPosition, PbrUnit(vShadingNormal)) :
            SkyAmbient(normal);
        // An actor takes the share of the ambient its floor's authored light shows.
        if(uActorMaterialParameters.y > 0.0)
            ambient *= uActorMaterialParameters.y;
        light.rgb *= ambient * DisplayOcclusion(gSceneOcclusion.x) + uEnvironmentSunlight.rgb * sunlight;
        // The classic shine reflects the sky and a quarter of the sun (Etervale's
        // surface model), occluded and shadowed like the surface: one in open
        // sunlight, where the art was authored, less in the shade.
        const vec3 kLuminance = vec3(0.2126, 0.7152, 0.0722);
        float skyLevel = dot(ambient, kLuminance);
        float sunLevel = 0.25 * dot(uEnvironmentSunlight.rgb, kLuminance);
        additiveLight = (skyLevel * DisplayOcclusion(gSceneOcclusion.x) + sunLevel * shadow) /
            max(skyLevel + sunLevel, 1e-4);
        light += uPointLightParameters.y > 0.5 ?
            EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal) : vDiffuse;
        color = saturate(light / 255.0) * (1.0 - vColorClipLevel);
        specular = mix(saturate((light.rgb - vec3(256.0)) / 255.0), uColorClipTarget.rgb, vColorClipLevel);
    }
    else if(uPointLightParameters.y > 0.5 && (uPointLightParameters.x > 0.5 || uLightClusterParameters.x > 0.0))
    {
        vec4 local = EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal);
        // Where no clustered lamp reaches, keep the interpolated vertex light.
        if(uLightClusterParameters.x <= 0.0 || any(notEqual(local, vec4(0.0))))
        {
            vec4 light = vLegacyLight + local;
            color = saturate(light / 255.0) * (1.0 - vColorClipLevel);
            specular = mix(saturate((light.rgb - vec3(256.0)) / 255.0), uColorClipTarget.rgb, vColorClipLevel);
        }
    }
    // SetD3DRendState uses TEXTURE as argument 1 and CURRENT as argument 2.
    // Preserve every operation accepted by the legacy material file contract;
    // alpha remains MODULATE exactly as configured by smRender.
    // Centroid coordinates are sampled with pixel-centre derivatives. Constant
    // UVs have no minification footprint: sample level zero explicitly, since
    // zero gradients with anisotropy can otherwise produce black texels on Mesa.
#define APPLY_STAGE(I) if (uTextureStage[I].z > 0.5) { \
        vec2 dx = dFdx(STAGE_UV_CENTER(I)) * TextureGradientScale(); \
        vec2 dy = dFdy(STAGE_UV_CENTER(I)) * TextureGradientScale(); \
        vec4 sampleColor = dot(dx, dx) + dot(dy, dy) == 0.0 \
            ? textureLod(uTexture[I], STAGE_UV(I), 0.0) \
            : textureGrad(uTexture[I], STAGE_UV(I), dx, dy); \
        if(debugView != 4) \
            color.rgb = ApplyTextureOperation(uTextureStage[I].w, sampleColor.rgb, color.rgb, additiveLight); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0)
    APPLY_STAGE(1)
    APPLY_STAGE(2)
    APPLY_STAGE(3)
    APPLY_STAGE(4)
    APPLY_STAGE(5)
    APPLY_STAGE(6)
    APPLY_STAGE(7)
#undef APPLY_STAGE
    // Baked classic light has no separate ambient term: occlusion scales all of it.
    if(uEnvironmentAmbient.w <= 0.5)
        color.rgb *= DisplayOcclusion(gSceneOcclusion.x);
    color.rgb = saturate(color.rgb + specular);
    if(uEnvironmentAmbient.w <= 0.5)
    {
        float shadow = EvaluateDirectionalShadow(color.a < uAlphaRef);
        color.rgb *= mix(1.0, shadow, saturate(uShadowParameters.x));
    }
    if (color.a < uAlphaRef)
    {
        discard;
    }
    color.rgb = ApplySceneFog(color.rgb);
    fragmentColor = SceneOutput(color);
}
