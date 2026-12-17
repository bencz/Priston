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

#include "cloud_image.glsl"

// The sky's radiance along a direction (the mapping of AtmosphereSkyViewUv).
vec3 SkyViewAlong(vec3 direction)
{
    float elevation = asin(clamp(direction.y, -1.0, 1.0));
    float u = atan(direction.z, direction.x) / 6.28318530718 + 0.5;
    return textureLod(uSkyView, vec2(u, 0.5 + 0.5 * sign(elevation) * sqrt(abs(elevation) / 1.57079632679)), 0.0).rgb;
}

// The clouds in front of the sky along a direction above the horizon: rgb their light, a the sky's share they let
// through.
vec4 CloudsAlong(vec3 direction)
{
    return direction.y > 0.0 && uAtmosphereDrift.w > 0.5 ? CloudImageShown(uClouds, CloudImageUv(direction)) :
        vec4(0.0, 0.0, 0.0, 1.0);
}

// The sky with its clouds along a direction, a the clouds' transmittance.
vec4 SkyAlong(vec3 direction)
{
    vec4 clouds = CloudsAlong(direction);
    return vec4(SkyViewAlong(direction) * clouds.a + clouds.rgb, clouds.a);
}

vec3 ViewDirection()
{
    return normalize(vShadowReceiverPosition + ReceiverOrigin() - uCameraPosition.xyz);
}

// The air's transmittance from space along a direction: its optical depth straight up times the relative air mass
// (Kasten and Young), which grows to about 38 at the horizon.
vec3 AirTransmittance(vec3 direction)
{
    float elevation = degrees(asin(clamp(direction.y, 0.0, 1.0)));
    float airMass = 1.0 / (sin(radians(elevation)) + 0.50572 * pow(elevation + 6.07995, -1.6364));
    return exp(-uAtmosphereAir.rgb * airMass);
}

float StarHash(vec3 p)
{
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

// Stars: one in a share of the cells of the sky turning with the hour, twinkling (each at a whole number of cycles in
// the sky clock's period, so its wrap shows no jump), a brighter few; the Milky Way a faint band along a tilted great
// circle, mottled by the cloud noise.
vec3 Stars(vec3 direction)
{
    if(uAtmosphereNight.y <= 0.0)
        return vec3(0.0);
    float turn = uAtmosphereNight.z;
    vec3 d = vec3(direction.x * cos(turn) - direction.z * sin(turn), direction.y,
        direction.x * sin(turn) + direction.z * cos(turn));
    vec3 scaled = d * 180.0;
    vec3 cell = floor(scaled);
    float h = StarHash(cell);
    vec3 stars = vec3(0.0);
    if(h > 0.92)
    {
        vec3 centre = cell + vec3(StarHash(cell + 1.7), StarHash(cell + 3.1), StarHash(cell + 5.3));
        float brightness = pow((h - 0.92) / 0.08, 6.0) * 6.0 + 0.4;
        float twinkle = 0.75 + 0.25 * sin(6.28318530718 * floor(150.0 + h * 600.0) * uAtmosphereDrift.z / 500.0 +
            h * 40.0);
        vec3 tint = mix(vec3(0.75, 0.82, 1.0), vec3(1.0, 0.88, 0.7), StarHash(cell + 7.9));
        stars = tint * brightness * twinkle * clamp(1.0 - length(scaled - centre) * 2.2, 0.0, 1.0);
    }
    float band = exp(-pow(dot(d, normalize(vec3(0.3, 0.45, 0.84))), 2.0) * 40.0);
    float mottle = textureLod(uCloudNoise, d * 1.5, 0.0).r;
    return (stars + vec3(0.55, 0.6, 0.8) * band * mottle * 0.35) * uAtmosphereNight.y;
}

// The aurora: thin folded curtains across the sky between the horizon and the zenith, green below and violet at
// their tops, waving slowly. The layers sample the same curtains from a little higher each, so they stand in vertical
// rays.
vec3 Aurora(vec3 direction)
{
    if(uAtmosphereNight.w <= 0.0 || direction.y < 0.05)
        return vec3(0.0);
    const int kLayers = 20;
    float t = uAtmosphereDrift.z * 0.02;
    vec3 colour = vec3(0.0);
    for(int layer = 0; layer < kLayers; ++layer)
    {
        float rise = float(layer) / float(kLayers);
        vec2 at = direction.xz / direction.y * (1.0 + rise * 0.15);
        float warp = textureLod(uCloudNoise, vec3(at.x * 0.03 + t, 0.21, at.y * 0.03 - t * 0.3), 0.0).r;
        float stripe = sin(at.x * 8.0 + at.y * 2.5 + warp * 10.0);
        float rays = textureLod(uCloudNoise, vec3(at.x * 1.5, 0.45, at.y * 0.2), 0.0).b;
        float curtain = pow(clamp(stripe, 0.0, 1.0), 12.0) * (0.25 + 0.75 * rays);
        colour += mix(vec3(0.15, 1.0, 0.45), vec3(0.65, 0.2, 1.0), rise * rise) * curtain * (1.0 - rise * 0.7);
    }
    float band = smoothstep(0.05, 0.25, direction.y) * smoothstep(0.95, 0.6, direction.y);
    return colour * (3.0 / float(kLayers)) * uAtmosphereNight.w * band;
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

// The rainbow opposite the sun: the primary bow (red outside) and the fainter secondary (red inside), their inner and
// outer angles in degrees from the antisolar point (Atmosphere.h kRainbowRadius holds the primary's radius).
const vec2 kRainbowPrimary = vec2(40.6, 42.5);
const vec2 kRainbowSecondary = vec2(50.5, 53.5);
const float kRainbowSecondaryShare = 0.35;
vec3 Spectrum(float t)
{
    float hue = (1.0 - t) * 0.8;
    return clamp(abs(fract(hue + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0) *
        sin(3.14159265359 * clamp(t, 0.0, 1.0));
}

vec3 Rainbow(vec3 direction)
{
    if(uAtmosphereEffects.x <= 0.0 || direction.y < 0.0)
        return vec3(0.0);
    float angle = degrees(acos(clamp(dot(direction, -uAtmosphereSun.xyz), -1.0, 1.0)));
    vec3 bow = vec3(0.0);
    if(angle > kRainbowPrimary.x && angle < kRainbowPrimary.y)
        bow += Spectrum((angle - kRainbowPrimary.x) / (kRainbowPrimary.y - kRainbowPrimary.x));
    if(angle > kRainbowSecondary.x && angle < kRainbowSecondary.y)
        bow += kRainbowSecondaryShare *
            Spectrum(1.0 - (angle - kRainbowSecondary.x) / (kRainbowSecondary.y - kRainbowSecondary.x));
    return bow * uAtmosphereEffects.x * clamp(direction.y * 8.0, 0.0, 1.0);
}

// Cirrus 8 km up, above the cumulus: a few patches of fine fibres combed along the wind. A broad pattern places the
// patches and leaves most of the sky clear; fine stretched noise draws the fibres inside them, so they read as
// hair-thin wisps instead of smears. Lit by the hour's light, faint against the sky; a the share of the sky they let
// through.
vec4 Cirrus(vec3 direction, vec3 sky)
{
    if(uAtmosphereEffects.w <= 0.0 || direction.y < 0.03)
        return vec4(0.0, 0.0, 0.0, 1.0);
    vec2 at = direction.xz / direction.y * 8.0 + uAtmosphereDrift.xy * 2.0;
    float pattern = textureLod(uCloudNoise, vec3(at.x * 0.012, 0.73, at.y * 0.012), 0.0).r;
    float placed = clamp((pattern - (1.0 - uAtmosphereEffects.w * 0.5)) * 4.0, 0.0, 1.0);
    if(placed <= 0.0)
        return vec4(0.0, 0.0, 0.0, 1.0);
    float fibres = textureLod(uCloudNoise, vec3(at.x * 0.03, 0.31, at.y * 0.6), 0.0).g;
    float fine = textureLod(uCloudNoise, vec3(at.x * 0.08, 0.57, at.y * 1.7), 0.0).b;
    float wisp = placed * clamp((fibres * 0.6 + fine * 0.4 - 0.55) * 5.0, 0.0, 1.0) *
        clamp((direction.y - 0.03) * 8.0, 0.0, 1.0);
    float opacity = wisp * 0.3;
    return vec4((uAtmosphereSunColor.rgb * 0.04 + sky * 1.2) * opacity, 1.0 - opacity);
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

// The sun's disc: its angular radius (radians, a little larger than true, to read at the game's view), its edge's
// softness (a share of the radius) and the limb's darkening; the aureole the air scatters around it, a tight core and
// a wide glow (falloff per radian), at kSunAureole of the sun's light at the disc's edge.
// The disc's radiance per unit of the sun's light: the sun's illuminance over its solid angle would outshine the
// classic colour domain by four orders of magnitude, so the disc keeps a bright but bounded level that bloom spreads
// into its glare.
const float kSunRadius = 0.008;
const float kSunDiscRadiance = 80.0;
const float kSunEdge = 0.15;
const float kSunAureole = 6.0;
const float kSunGlowTight = 60.0;
const float kSunGlowWide = 14.0;
// The wide glow's falloff in the mist and the share of the disc it lets through.
const float kSunGlowMist = 5.0;
const float kSunThroughMist = 0.04;

// The physical sky along the view ray, in classic scene light. Behind the clouds: the stars and the Milky Way, the
// aurora and the moon, which a cloud with a body hides (they outshine a dark cloud's share of them), and the sun's disc
// with its aureole, which outshines the sky thousands of times: the share of it a cloud lets through would still clip
// white, so any cloud with a body (and an overcast sky without drawn clouds) hides it, and the light it sends through
// the cloud is the cloud's own forward scattering. Under a closing sky the deck reaches the horizon; without drawn
// clouds an overcast sky turns a flat grey of its own light.
vec3 AtmosphereRadiance(vec3 direction)
{
    vec3 sky = SkyViewAlong(direction);
    float above = clamp(direction.y * 30.0 + 0.5, 0.0, 1.0);
    vec4 clouds = CloudsAlong(direction);
    vec4 cirrus = Cirrus(direction, sky);
    vec3 colour = sky;
    // Below the horizon the space and the sun add nothing, so neither is computed there.
    if(above > 0.0)
    {
        float behind = smoothstep(0.5, 0.95, clouds.a);
        vec3 space = Stars(direction) + Aurora(direction) + Moon(direction) / uAtmosphere.y;
        if(any(greaterThan(space, vec3(0.0))))
            colour += space * behind * AirTransmittance(direction) * above;
        float veiled = smoothstep(0.6, 0.97, clouds.a) * cirrus.a * clamp(1.0 - uAtmosphereEffects.z * 1.5, 0.0, 1.0);
        float angle = acos(clamp(dot(direction, uAtmosphereSun.xyz), -1.0, 1.0));
        float edge = clamp((kSunRadius - angle) / (kSunRadius * kSunEdge), 0.0, 1.0);
        float centre = clamp(1.0 - angle / kSunRadius, 0.0, 1.0);
        // A mist veils the disc and widens the glow, so the sun shows as a soft bright patch through it.
        float mist = uAtmosphereAir.w;
        float disc = kSunDiscRadiance * edge * (0.45 + 0.55 * sqrt(centre)) * mix(1.0, kSunThroughMist, mist);
        float wide = mix(kSunGlowWide, kSunGlowMist, mist);
        float aureole = kSunAureole * (exp(-angle * kSunGlowTight) + 0.25 * exp(-angle * wide)) * (1.0 + 3.0 * mist);
        colour += uAtmosphereSunColor.rgb * veiled * above * (disc + aureole);
    }
    colour = colour * cirrus.a + cirrus.rgb;
    // A strike lights the clouds from inside, on its side of the sky; it flashes too briefly for their history.
    float strike = exp(-(1.0 - dot(direction, uAtmosphereFlash.xyz)) * 6.0) * uAtmosphereFlash.w;
    colour = colour * clouds.a + clouds.rgb + strike * (1.0 - clouds.a) * vec3(0.85, 0.9, 1.0);
    // The band below the clouds' hemisphere takes the deck of its azimuth only while the deck closes the low sky.
    if(direction.y <= 0.004 && uAtmosphereEffects.y > 0.0)
    {
        vec4 deck = CloudsAlong(normalize(vec3(direction.x, 0.01, direction.z)));
        colour = mix(colour, colour * deck.a + deck.rgb, uAtmosphereEffects.y);
    }
    colour = mix(colour, vec3(Luminance(sky)) * 0.8, uAtmosphereEffects.z * above);
    colour += Rainbow(direction) * sky * 1.6;
    return colour * uAtmosphere.y;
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
        if(alpha < uAlphaRef || gLodRejected)
            discard;
        vec3 sky = AtmosphereRadiance(ViewDirection());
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
