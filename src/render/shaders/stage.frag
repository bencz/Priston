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
// The physical sky (atmosphere.frag): its clouds over the upper hemisphere
// (rgb their light, a their transmittance) and the sky's radiance behind them
// by direction, both wrapping in azimuth.
layout(binding = 23) uniform sampler2D uClouds;
layout(binding = 25) uniform sampler2D uSkyView;
// The clouds' noise volume: the moon's maria.
layout(binding = 24) uniform sampler3D uCloudNoise;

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

// Cubic B-spline filtering from four bilinear taps (Sigg and Hadwiger): the
// clouds' texels, magnified several times on screen, show no grid.
vec4 TextureBicubic(sampler2D source, vec2 uv)
{
    vec2 size = vec2(textureSize(source, 0));
    vec2 position = uv * size - 0.5;
    vec2 base = floor(position);
    vec2 f = position - base;
    vec2 f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
    vec2 w2 = (1.0 + 3.0 * f + 3.0 * f2 - 3.0 * f3) / 6.0;
    vec2 w3 = f3 / 6.0;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 h0 = (base - 0.5 + w1 / g0) / size, h1 = (base + 1.5 + w3 / g1) / size;
    return g0.y * (g0.x * textureLod(source, vec2(h0.x, h0.y), 0.0) + g1.x * textureLod(source, vec2(h1.x, h0.y), 0.0)) +
        g1.y * (g0.x * textureLod(source, vec2(h0.x, h1.y), 0.0) + g1.x * textureLod(source, vec2(h1.x, h1.y), 0.0));
}

// The sky with its clouds along a direction (the mappings of AtmosphereSkyViewUv
// and AtmosphereCloudsUv), a the clouds' transmittance.
vec4 SkyAlong(vec3 direction)
{
    float elevation = asin(clamp(direction.y, -1.0, 1.0));
    float u = atan(direction.z, direction.x) / 6.28318530718 + 0.5;
    vec3 sky = textureLod(uSkyView, vec2(u, 0.5 + 0.5 * sign(elevation) * sqrt(abs(elevation) / 1.57079632679)), 0.0).rgb;
    vec4 clouds = elevation > 0.0 ? TextureBicubic(uClouds, direction.xz / (1.0 + direction.y) * 0.5 + 0.5) :
        vec4(0.0, 0.0, 0.0, 1.0);
    return vec4(sky * clouds.a + clouds.rgb, clouds.a);
}

vec3 ViewDirection()
{
    return normalize(vShadowReceiverPosition + ReceiverOrigin() - uCameraPosition.xyz);
}

float StarHash(vec3 p)
{
    p = fract(p * vec3(443.897, 441.423, 437.195));
    p += dot(p, p.yzx + 19.19);
    return fract((p.x + p.y) * p.z);
}

// Fixed stars: one in seventy cells of a cube-mapped grid holds a star, most
// of them faint; each spreads over at least a pixel so it does not flicker.
vec3 Stars(vec3 direction)
{
    vec3 magnitude = abs(direction);
    float face = magnitude.x > magnitude.y && magnitude.x > magnitude.z ? (direction.x > 0.0 ? 0.0 : 1.0) :
        magnitude.y > magnitude.z ? (direction.y > 0.0 ? 2.0 : 3.0) : (direction.z > 0.0 ? 4.0 : 5.0);
    vec2 uv = face < 1.5 ? direction.yz / magnitude.x : face < 3.5 ? direction.xz / magnitude.y :
        direction.xy / magnitude.z;
    const float kCells = 320.0;
    vec2 cell = floor(uv * kCells);
    if(StarHash(vec3(cell, face)) < 0.986)
        return vec3(0.0);
    vec2 centre = 0.2 + 0.6 * vec2(StarHash(vec3(cell, face + 7.0)), StarHash(vec3(cell, face + 13.0)));
    float angle = length(uv * kCells - cell - centre) * (1.57079632679 / kCells);
    float spread = max(length(fwidth(direction)) * 0.8, 0.0006);
    float brightness = pow(StarHash(vec3(cell, face + 29.0)), 6.0);
    vec3 tint = mix(vec3(0.8, 0.86, 1.0), vec3(1.0, 0.9, 0.78), StarHash(vec3(cell, face + 41.0)));
    return tint * brightness * exp(-angle * angle / (2.0 * spread * spread));
}

// The moon: a sphere lit from the sun's direction (its phase follows their
// angle), the maria from the cloud noise, a faint earthshine on its dark side.
vec3 Moon(vec3 direction)
{
    vec3 toMoon = uAtmosphereMoon.xyz;
    float cosine = dot(direction, toMoon);
    if(uAtmosphereMoon.w <= 0.0 || cosine <= uAtmosphereNight.x)
        return vec3(0.0);
    vec3 axisX = normalize(cross(toMoon, abs(toMoon.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 axisY = cross(axisX, toMoon);
    float sinRadius = sqrt(1.0 - uAtmosphereNight.x * uAtmosphereNight.x);
    vec2 disc = vec2(dot(direction, axisX), dot(direction, axisY)) / sinRadius;
    float r2 = dot(disc, disc);
    if(r2 >= 1.0)
        return vec3(0.0);
    vec3 normal = disc.x * axisX + disc.y * axisY - sqrt(1.0 - r2) * toMoon;
    float lit = max(dot(normal, uAtmosphereSun.xyz), 0.0);
    float maria = textureLod(uCloudNoise, normal * 0.35 + 0.5, 0.0).r;
    float albedo = mix(0.55, 1.0, smoothstep(0.3, 0.7, maria));
    float edge = clamp((1.0 - r2) * 12.0, 0.0, 1.0);
    return vec3(1.0, 0.97, 0.92) * uAtmosphereMoon.w * albedo * (lit + 0.015) * edge;
}

// Painted distant scenery (atmosphere.x two) takes a share of the air's colour
// just above the horizon in its direction; display-referred like its colour.
vec4 SceneryThroughAir(vec4 color)
{
    if(uAtmosphere.x < 1.5)
        return color;
    vec3 direction = ViewDirection();
    vec3 horizon = SkyAlong(normalize(vec3(direction.x, max(direction.y, 0.01), direction.z))).rgb * uAtmosphere.y;
    return vec4(mix(color.rgb, LinearToSrgb(min(horizon, vec3(1.0))), uAtmosphere.w), color.a);
}

// The physical sky along the view ray: the sky with its clouds, the sun's
// disc darkened toward its limb, the moon and the stars, the bodies hidden by
// the clouds in front of them.
vec3 AtmosphereRadiance()
{
    vec3 direction = ViewDirection();
    vec4 sky = SkyAlong(direction);
    vec3 radiance = sky.rgb * uAtmosphere.y;
    radiance += (Moon(direction) + Stars(direction) * uAtmosphereNight.y * 2.0 * uAtmosphere.y) * sky.a;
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
    if(uAtmosphere.x > 0.5 && uAtmosphere.x < 1.5)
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
        fragmentColor = SceneOutput(SceneryThroughAir(ShadePbr()));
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
    color = SceneryThroughAir(color);
    color.rgb = ApplySceneFog(color.rgb);
    fragmentColor = SceneOutput(color);
}
