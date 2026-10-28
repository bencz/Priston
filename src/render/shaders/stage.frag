#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef PRISTON_RAY_QUERY
#extension GL_EXT_ray_query : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
#include "common.glsl"
#include "stage_constants.glsl"
#include "world_interface.glsl"

// Programs compiled from this source (shaders.txt): PRISTON_STAGE_OUTDOOR for
// classic surfaces in the outdoor light, one per sun-shadow filter
// (PRISTON_SHADOW_FILTER); PRISTON_STAGE_CLASSIC for the other classic draws
// (interiors, overlays); PRISTON_STAGE_PBR for physically based surfaces;
// PRISTON_STAGE_BACKDROP for the sky and distant scenery; and the full program
// (every path: developer views, ray queries). Each variant holds only its own
// path, so the GPU allocates the registers of that path alone: the full
// program takes 128 per thread, which leaves a quarter of the warps.
#if !defined(PRISTON_STAGE_CLASSIC) && !defined(PRISTON_STAGE_OUTDOOR) && !defined(PRISTON_STAGE_PBR) && \
    !defined(PRISTON_STAGE_BACKDROP)
#define PRISTON_STAGE_FULL
#endif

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

// A fragment the cross-fade drops is rejected with the alpha test, after the
// derivatives its quad needs.
bool gLodRejected = false;

#include "occlusion_receiver.glsl"
#include "shadow_receiver.glsl"
#include "point_shadow.glsl"
#include "material.glsl"
#include "screen_reflection.glsl"
#include "pbr.glsl"
// LOD cross-fade: the same ordered 4x4 dither as LodDitherKeeps in StageLod.cpp,
// the Bayer matrix 4 B(x mod 2, y mod 2) + B(x/2 mod 2, y/2 mod 2) with
// B(x, y) = 2 (x xor y) + y, computed rather than indexed (a table indexed per
// pixel lives in local memory).
bool LodDitherKeeps(uvec2 pixel, float dither)
{
    uvec2 low = pixel & 1u, high = (pixel >> 1u) & 1u;
    uint rank = 4u * (2u * (low.x ^ low.y) + low.y) + 2u * (high.x ^ high.y) + high.y;
    float threshold = (float(rank) + 0.5) / 16.0;
    return dither > 0.0 ? threshold < dither : threshold >= -dither;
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
vec3 Stars(vec3 direction, float pixelSpread)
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
    float spread = max(pixelSpread * 0.8, 0.0006);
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
// the clouds in front of them; pixelSpread is the direction's screen footprint.
vec3 AtmosphereRadiance(vec3 direction, float pixelSpread)
{
    vec4 sky = SkyAlong(direction);
    vec3 radiance = sky.rgb * uAtmosphere.y;
    radiance += (Moon(direction) + Stars(direction, pixelSpread) * uAtmosphereNight.y * 2.0 * uAtmosphere.y) * sky.a;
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
    ResolveSceneOcclusion();
    bool pbr = uMaterialParameters.x > 0.5;
    vec4 albedo = pbr ? uMaterialBaseColor : vec4(1.0);
    if(uTextureStage[0].z > 0.5)
        albedo *= pbr ? PbrStage(0, vec2(0.0)) :
            texture(uTexture[0], STAGE_UV(0));
    if(albedo.a < uAlphaRef || gLodRejected)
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

// Applies the material's texture stages to COLOR (CURRENT): each stage's
// operation on rgb when RGB holds (the lighting view keeps the light) and the
// modulated alpha. The level comes from the coordinates' own derivatives,
// biased by the temporal jitter's log2 scale (outputParameters.y), which
// textureGrad with scaled derivatives cost 0.3 ms of the High world pass to do.
// Constant UVs have no minification footprint: sample level zero explicitly,
// since zero gradients with anisotropy can otherwise produce black texels on
// Mesa. The test takes the quad's coarse derivatives, so the four fragments
// take the same branch around the implicit-level sample. PRISTON_STAGE_LIMIT 2 compiles stages 0 and 1 alone, for the materials
// that use no others (most of them): the stages skipped at run time still cost
// their registers and instructions, 0.6 ms of that pass.
#define APPLY_STAGE(I, COLOR, RGB) if (uTextureStage[I].z > 0.5) { \
        vec2 dx = dFdxCoarse(STAGE_UV(I)), dy = dFdyCoarse(STAGE_UV(I)); \
        vec4 sampleColor; \
        if(dot(dx, dx) + dot(dy, dy) == 0.0) \
            sampleColor = textureLod(uTexture[I], STAGE_UV(I), 0.0); \
        else \
            sampleColor = texture(uTexture[I], STAGE_UV(I), uOutputParameters.y); \
        if(RGB) \
            COLOR.rgb = ApplyTextureOperation(uTextureStage[I].w, sampleColor.rgb, COLOR.rgb); \
        COLOR.a *= sampleColor.a; }
#if defined(PRISTON_STAGE_LIMIT) && PRISTON_STAGE_LIMIT <= 2
#define APPLY_UPPER_STAGES(COLOR, RGB)
#else
#define APPLY_UPPER_STAGES(COLOR, RGB) \
    APPLY_STAGE(2, COLOR, RGB) APPLY_STAGE(3, COLOR, RGB) \
    APPLY_STAGE(4, COLOR, RGB) APPLY_STAGE(5, COLOR, RGB) \
    APPLY_STAGE(6, COLOR, RGB) APPLY_STAGE(7, COLOR, RGB)
#endif
#define APPLY_STAGES(COLOR, RGB) \
    APPLY_STAGE(0, COLOR, RGB) APPLY_STAGE(1, COLOR, RGB) APPLY_UPPER_STAGES(COLOR, RGB)

// A classic surface outdoors (Etervale's Surface.fx): its authored vertex
// light is the art's tint, the texture stages composed over it as the original
// renderer composed them give the albedo in display terms, and the sky and the
// ground (SkyAmbient: the authored light already holds the surroundings'
// occlusion and bounce), the sun or moon and the lamps light it as a
// Lambertian surface in linear pre-exposed radiance; like the original, it has
// no specular lobe. A character whose light the sun computes is white, tinted
// by the authored light of the floor under it.
// The texture stages and the alpha test come first: a cutout's rejected texels
// discard right after the derivatives, before the sun's filter and the lamps.
vec4 ShadeClassicPhotometric(int debugView)
{
    vec3 position = ReceiverOrigin() + vShadowReceiverPosition;
    vec3 worldDx = dFdx(vShadowReceiverPosition), worldDy = ScreenDdy(vShadowReceiverPosition);
    vec3 normal = SurfaceShadingNormal(worldDx, worldDy, vShadingNormal);
    // A character has no authored light: the local probe gives it the light of
    // the world around it.
    bool computed = uActorMaterialParameters.w > 0.5;
    vec4 surface = vec4(computed ? vec3(1.0) : saturate((vLegacyLight.rgb - uColorAdjustment.rgb) / 255.0),
        saturate(vLegacyLight.a / 255.0));
    APPLY_STAGES(surface, debugView != 4)
    surface.a *= 1.0 - vColorClipLevel;
    bool leaf = ThinSheet();
    float shadow = EvaluateDirectionalShadowCore(surface.a < uAlphaRef || gLodRejected, !leaf);
    vec3 sun = uEnvironmentSunlight.rgb * shadow;
    if(leaf)
        sun *= ThinSheetSunlight(normal, position);
    // Without clusters or selected lights, vDiffuse holds the (empty) vertex lamps.
    vec3 lamps = (uPointLightParameters.y > 0.5 && (uPointLightParameters.x > 0.5 || uLightClusterParameters.x > 0.0) ?
        EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal, worldDx, worldDy) : vDiffuse).rgb / 255.0;
    vec3 irradiance = (computed ? PbrIrradiance(normal, position) : SkyAmbient(normal)) * gSceneOcclusion.x;
    vec3 albedo = debugView == 4 ? vec3(1.0) : SrgbToLinear(surface.rgb);
    if(computed && uActorMaterialParameters.y > 0.0 && debugView != 4)
        albedo *= uActorMaterialParameters.y;
    vec3 radiance = albedo * (irradiance + sun + lamps);
    // Gameplay tints add light in the original display units.
    radiance = max(radiance + albedo * (uColorAdjustment.rgb - uEnvironmentColorBase.rgb) / 255.0, vec3(0.0));
    radiance = mix(radiance, SrgbToLinear(uColorClipTarget.rgb), vColorClipLevel);
    radiance = ApplySceneFogLinear(radiance);
    return uOutputParameters.x > 0.5 ? vec4(radiance, surface.a) : vec4(LinearToSrgb(radiance), surface.a);
}

void main()
{
    gLodRejected = uLodParameters.x != 0.0 && !LodDitherKeeps(uvec2(gl_FragCoord.xy), uLodParameters.x);
#if defined(PRISTON_STAGE_FULL) || defined(PRISTON_STAGE_BACKDROP)
    // The sky keeps the dome's coverage and fade.
    if(uAtmosphere.x > 0.5 && uAtmosphere.x < 1.5)
    {
        float alpha = vDiffuse.a;
        if(uTextureStage[0].z > 0.5)
            alpha *= textureLod(uTexture[0], STAGE_UV(0), 0.0).a;
        vec3 direction = ViewDirection();
        float pixelSpread = length(fwidth(direction));
        if(alpha < uAlphaRef || gLodRejected)
            discard;
        vec3 sky = AtmosphereRadiance(direction, pixelSpread);
        fragmentColor = uOutputParameters.x > 0.5 ? vec4(sky, alpha) : vec4(LinearToSrgb(min(sky, vec3(1.0))), alpha);
        return;
    }
#endif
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
        if(color.a < uAlphaRef || gLodRejected) discard;
        fragmentColor = SceneOutput(vec4(mix(color.rgb, uFogColor.rgb, vFogAmount), color.a));
        return;
    }
#ifdef PRISTON_STAGE_FULL
    int debugView = int(uEnvironmentProbe.z + 0.5);
    if(debugView > 0 && debugView != 4)
    {
        fragmentColor = SceneOutput(DebugView(debugView));
        return;
    }
#else
    const int debugView = 0;
#endif
#if defined(PRISTON_STAGE_FULL)
    if(uMaterialParameters.x > 0.5)
    {
        fragmentColor = SceneOutput(SceneryThroughAir(ShadePbr()));
        return;
    }
#elif defined(PRISTON_STAGE_PBR)
    fragmentColor = SceneOutput(ShadePbr());
#endif
#if defined(PRISTON_STAGE_FULL)
    if(PhotometricReceiver())
    {
        fragmentColor = ShadeClassicPhotometric(debugView);
        return;
    }
#elif defined(PRISTON_STAGE_OUTDOOR)
    fragmentColor = ShadeClassicPhotometric(debugView);
#endif
#if !defined(PRISTON_STAGE_PBR) && !defined(PRISTON_STAGE_OUTDOOR)
    vec3 specular = vSpecular;
    if(uPointLightParameters.y > 0.5 && (uPointLightParameters.x > 0.5 || uLightClusterParameters.x > 0.0))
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
    APPLY_STAGES(color, debugView != 4)
    // Rejected texels discard here, before the occlusion is fetched.
    float shadow = mix(1.0, EvaluateDirectionalShadow(color.a < uAlphaRef || gLodRejected), saturate(uShadowParameters.x));
    // Baked classic light has no separate ambient term: occlusion scales all of it.
    color.rgb *= DisplayOcclusion(gSceneOcclusion.x);
    color.rgb = saturate(color.rgb + specular) * shadow;
#if defined(PRISTON_STAGE_FULL) || defined(PRISTON_STAGE_BACKDROP)
    color = SceneryThroughAir(color);
#endif
    color.rgb = ApplySceneFog(color.rgb);
    fragmentColor = SceneOutput(color);
#endif
}
