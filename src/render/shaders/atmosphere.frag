#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Physical sky (Hillaire 2020, "A Scalable and Production Ready Sky and
// Atmosphere Rendering Technique"): lookup tables of the transmittance to
// space (PRISTON_ATMOSPHERE_TRANSMITTANCE), of the light every scattering
// order beyond the first adds (PRISTON_ATMOSPHERE_MULTIPLE) and of the sky's
// radiance around the viewer (PRISTON_ATMOSPHERE_SKY_VIEW), and the procedural
// clouds in front of it (PRISTON_ATMOSPHERE_CLOUDS). Lengths in km; the
// planet's centre is at the origin and y is up.
// AtmosphereConstants mirrors AtmosphereShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform AtmosphereConstants
{
    vec4 uRayleigh;
    vec4 uMie;
    vec4 uOzone;
    vec4 uRadii;
    vec4 uGround;
    vec4 uToSun;
    vec4 uToMoon;
    vec4 uMoonColor;
    vec4 uTargetSize;
    vec4 uClouds;
    vec4 uCloudOffset;
    vec4 uCloudMotion;
};
layout(binding = 0) uniform sampler2D uTransmittance;
layout(binding = 1) uniform sampler2D uMultipleScattering;
layout(location = 0) out vec4 fragmentColor;

const float kPi = 3.14159265359;
const vec2 kTransmittanceSize = vec2(256.0, 64.0);
const float kMultipleScatteringSize = 32.0;

// Distance to the far intersection with the sphere of radius r, or -1.
float SphereExit(vec3 origin, vec3 direction, float r)
{
    float b = dot(origin, direction);
    float discriminant = b * b - dot(origin, origin) + r * r;
    return discriminant < 0.0 ? -1.0 : -b + sqrt(discriminant);
}
// Distance to the near intersection ahead of an origin outside the sphere, or -1.
float SphereEnter(vec3 origin, vec3 direction, float r)
{
    float b = dot(origin, direction);
    float discriminant = b * b - dot(origin, origin) + r * r;
    if(discriminant < 0.0)
        return -1.0;
    float t = -b - sqrt(discriminant);
    return t >= 0.0 ? t : -1.0;
}

struct Medium
{
    vec3 rayleigh;
    float mie;
    vec3 scattering;
    vec3 extinction;
};
Medium MediumAt(float altitude)
{
    Medium medium;
    float mieDensity = exp(-altitude / uMie.z);
    medium.rayleigh = uRayleigh.rgb * exp(-altitude / uRayleigh.w);
    medium.mie = uMie.x * mieDensity;
    medium.scattering = medium.rayleigh + medium.mie;
    medium.extinction = medium.rayleigh + uMie.y * mieDensity +
        uOzone.rgb * max(0.0, 1.0 - abs(altitude - uOzone.w) / uRadii.w);
    return medium;
}

// Texel-centre coordinate of a unit-range value and back.
float UnitToTexel(float x, float size)
{
    return 0.5 / size + x * (1.0 - 1.0 / size);
}
float TexelToUnit(float u, float size)
{
    return (u - 0.5 / size) / (1.0 - 1.0 / size);
}

// Bruneton's transmittance parameterization: the distance to the top of the
// atmosphere between its extremes and the radius between ground and top.
vec2 TransmittanceUv(float r, float mu)
{
    float h = sqrt(uRadii.y * uRadii.y - uRadii.x * uRadii.x);
    float rho = sqrt(max(r * r - uRadii.x * uRadii.x, 0.0));
    float d = max(-r * mu + sqrt(max(r * r * (mu * mu - 1.0) + uRadii.y * uRadii.y, 0.0)), 0.0);
    float dMin = uRadii.y - r, dMax = rho + h;
    return vec2(UnitToTexel((d - dMin) / (dMax - dMin), kTransmittanceSize.x),
        UnitToTexel(rho / h, kTransmittanceSize.y));
}

// Light reaching a point from a direction outside the atmosphere: none where
// the planet is in the way.
vec3 TransmittanceToSpace(vec3 position, vec3 direction)
{
    if(SphereEnter(position, direction, uRadii.x) >= 0.0)
        return vec3(0.0);
    float r = length(position);
    return textureLod(uTransmittance, TransmittanceUv(r, dot(position, direction) / r), 0.0).rgb;
}

float RayleighPhase(float cosine)
{
    return 3.0 / (16.0 * kPi) * (1.0 + cosine * cosine);
}
// Cornette-Shanks.
float MiePhase(float cosine)
{
    float g = uMie.w;
    float k = 3.0 / (8.0 * kPi) * (1.0 - g * g) / (2.0 + g * g);
    return k * (1.0 + cosine * cosine) / pow(max(1.0 + g * g - 2.0 * g * cosine, 1e-4), 1.5);
}

#ifdef PRISTON_ATMOSPHERE_TRANSMITTANCE
void main()
{
    vec2 uv = gl_FragCoord.xy * uTargetSize.zw;
    float xMu = TexelToUnit(uv.x, kTransmittanceSize.x), xR = TexelToUnit(uv.y, kTransmittanceSize.y);
    float h = sqrt(uRadii.y * uRadii.y - uRadii.x * uRadii.x);
    float rho = h * xR;
    float r = sqrt(rho * rho + uRadii.x * uRadii.x);
    float dMin = uRadii.y - r, dMax = rho + h;
    float d = dMin + xMu * (dMax - dMin);
    float mu = d <= 0.0 ? 1.0 : clamp((h * h - rho * rho - d * d) / (2.0 * r * d), -1.0, 1.0);
    vec3 origin = vec3(0.0, r, 0.0), direction = vec3(sqrt(1.0 - mu * mu), mu, 0.0);
    const int kSteps = 40;
    float step = SphereExit(origin, direction, uRadii.y) / float(kSteps);
    vec3 depth = vec3(0.0);
    for(int i = 0; i < kSteps; ++i)
        depth += MediumAt(length(origin + direction * ((float(i) + 0.5) * step)) - uRadii.x).extinction * step;
    fragmentColor = vec4(exp(-depth), 1.0);
}
#endif

#ifdef PRISTON_ATMOSPHERE_MULTIPLE
// Second-order light toward a point from one direction under an isotropic
// phase (luminance) and the share of light the path scatters (transfer), for
// a unit sun; the ground reflects with its albedo.
void IntegrateIsotropic(vec3 origin, vec3 direction, vec3 toSun, out vec3 luminance, out vec3 transfer)
{
    luminance = transfer = vec3(0.0);
    float ground = SphereEnter(origin, direction, uRadii.x);
    float rayLength = ground >= 0.0 ? ground : SphereExit(origin, direction, uRadii.y);
    const int kSteps = 20;
    float step = rayLength / float(kSteps);
    vec3 throughput = vec3(1.0);
    for(int i = 0; i < kSteps; ++i)
    {
        vec3 position = origin + direction * ((float(i) + 0.5) * step);
        Medium medium = MediumAt(length(position) - uRadii.x);
        vec3 extinction = max(medium.extinction, vec3(1e-7));
        vec3 sampleTransmittance = exp(-extinction * step);
        vec3 scattered = medium.scattering * TransmittanceToSpace(position, toSun) / (4.0 * kPi);
        luminance += throughput * (scattered - scattered * sampleTransmittance) / extinction;
        transfer += throughput * (medium.scattering - medium.scattering * sampleTransmittance) / extinction;
        throughput *= sampleTransmittance;
    }
    if(ground >= 0.0)
    {
        vec3 position = origin + direction * ground;
        vec3 normal = normalize(position);
        luminance += throughput * TransmittanceToSpace(position + normal * 0.001, toSun) *
            max(dot(normal, toSun), 0.0) * uGround.rgb / kPi;
    }
}

void main()
{
    vec2 unit = (gl_FragCoord.xy - 0.5) / (kMultipleScatteringSize - 1.0);
    float cosSun = unit.x * 2.0 - 1.0;
    float r = uRadii.x + max(unit.y * (uRadii.y - uRadii.x), 0.001);
    vec3 origin = vec3(0.0, r, 0.0), toSun = vec3(sqrt(max(1.0 - cosSun * cosSun, 0.0)), cosSun, 0.0);
    const int kSqrtSamples = 8;
    vec3 luminance = vec3(0.0), transfer = vec3(0.0);
    for(int i = 0; i < kSqrtSamples; ++i)
        for(int j = 0; j < kSqrtSamples; ++j)
        {
            float cosTheta = 1.0 - 2.0 * (float(i) + 0.5) / float(kSqrtSamples);
            float phi = 2.0 * kPi * (float(j) + 0.5) / float(kSqrtSamples);
            float sinTheta = sqrt(max(1.0 - cosTheta * cosTheta, 0.0));
            vec3 direction = vec3(sinTheta * cos(phi), cosTheta, sinTheta * sin(phi));
            vec3 l, f;
            IntegrateIsotropic(origin, direction, toSun, l, f);
            luminance += l;
            transfer += f;
        }
    float count = float(kSqrtSamples * kSqrtSamples);
    // Every further order scatters the transfer's share again: a geometric series.
    fragmentColor = vec4(luminance / count / (1.0 - min(transfer / count, vec3(0.99))), 1.0);
}
#endif

#ifdef PRISTON_ATMOSPHERE_SKY_VIEW
vec3 MultipleScattering(vec3 position, vec3 toLight)
{
    float r = length(position);
    vec2 unit = vec2(dot(position, toLight) / r * 0.5 + 0.5, (r - uRadii.x) / (uRadii.y - uRadii.x));
    return textureLod(uMultipleScattering, vec2(UnitToTexel(clamp(unit.x, 0.0, 1.0), kMultipleScatteringSize),
        UnitToTexel(clamp(unit.y, 0.0, 1.0), kMultipleScatteringSize)), 0.0).rgb;
}

// Scattered light of one light source at a point, per unit illuminance.
vec3 LightScattering(Medium medium, vec3 position, vec3 direction, vec3 toLight)
{
    float cosine = dot(direction, toLight);
    return (medium.rayleigh * RayleighPhase(cosine) + medium.mie * MiePhase(cosine)) *
        TransmittanceToSpace(position, toLight) + MultipleScattering(position, toLight) * medium.scattering;
}

void main()
{
    vec2 uv = gl_FragCoord.xy * uTargetSize.zw;
    float s = 2.0 * uv.y - 1.0;
    float elevation = sign(s) * s * s * kPi * 0.5;
    float azimuth = (uv.x - 0.5) * 2.0 * kPi;
    vec3 direction = vec3(cos(elevation) * cos(azimuth), sin(elevation), cos(elevation) * sin(azimuth));
    vec3 origin = vec3(0.0, uRadii.x + uRadii.z, 0.0);
    vec3 toSun = normalize(uToSun.xyz), toMoon = normalize(uToMoon.xyz);
    vec3 moonlight = uMoonColor.rgb * uToMoon.w;
    float ground = SphereEnter(origin, direction, uRadii.x);
    float rayLength = ground >= 0.0 ? ground : SphereExit(origin, direction, uRadii.y);
    // Samples crowd toward the viewer, where the air is densest.
    const int kSteps = 32;
    vec3 radiance = vec3(0.0), throughput = vec3(1.0);
    float previous = 0.0;
    for(int i = 0; i < kSteps; ++i)
    {
        float next = rayLength * pow((float(i) + 1.0) / float(kSteps), 2.0);
        float t = previous + (next - previous) * 0.3;
        float step = next - previous;
        previous = next;
        vec3 position = origin + direction * t;
        Medium medium = MediumAt(length(position) - uRadii.x);
        vec3 extinction = max(medium.extinction, vec3(1e-7));
        vec3 sampleTransmittance = exp(-extinction * step);
        vec3 scattered = LightScattering(medium, position, direction, toSun) * uToSun.w;
        if(uToMoon.w > 0.0)
            scattered += LightScattering(medium, position, direction, toMoon) * moonlight;
        radiance += throughput * (scattered - scattered * sampleTransmittance) / extinction;
        throughput *= sampleTransmittance;
    }
    if(ground >= 0.0)
    {
        vec3 position = origin + direction * ground;
        vec3 normal = normalize(position);
        vec3 lit = TransmittanceToSpace(position + normal * 0.001, toSun) * max(dot(normal, toSun), 0.0) * uToSun.w +
            TransmittanceToSpace(position + normal * 0.001, toMoon) * max(dot(normal, toMoon), 0.0) * moonlight;
        radiance += throughput * lit * uGround.rgb / kPi;
    }
    // Airglow and starlight: a faint blue that brightens toward the horizon.
    radiance += uGround.w * vec3(0.35, 0.5, 1.0) * (2.0 - abs(direction.y));
    fragmentColor = vec4(radiance, 1.0);
}
#endif

#if defined(PRISTON_ATMOSPHERE_CLOUDS) || defined(PRISTON_ATMOSPHERE_CLOUD_SHADOW) || \
    defined(PRISTON_ATMOSPHERE_CLOUD_MERGE)
// The clouds over the upper hemisphere (cloud_image.glsl): one texel of each 2x2 block marches each frame and blends
// into the history, which the merge first moves with the clouds' drift, so the march's jitter averages out over about
// forty frames and a drifting cloud leaves no second, wavering edge; the other three texels keep the moved history.
// The march (PRISTON_ATMOSPHERE_CLOUDS) renders into a target of half the image's width and height, each fragment
// marching the texel of its block that the frame's phase names, so neighbouring fragments march neighbouring
// directions and no lane idles; the merge (PRISTON_ATMOSPHERE_CLOUD_MERGE) writes the image. The clouds' shadow map
// (PRISTON_ATMOSPHERE_CLOUD_SHADOW) shares the code.
layout(binding = 2) uniform sampler2D uSkyView;
layout(binding = 3) uniform sampler3D uCloudNoise;
layout(binding = 6) uniform sampler2D uCloudCoverage;
layout(binding = 4) uniform sampler2D uCloudHistory;
layout(binding = 5) uniform sampler2D uCloudUpdate;

// The frame's texel of each 2x2 block.
ivec2 CloudPhase()
{
    int frame = int(uCloudOffset.z);
    return ivec2(frame & 1, (frame >> 1) & 1);
}
#include "clouds.glsl"
#include "cloud_image.glsl"

// How far a ray marches through the layer (km) before the haze takes the rest, in steps of about kCloudStep km, at
// least kCloudLeastSteps and at most kCloudSteps; the eroding detail fades out between kCloudDetailNear and
// kCloudDetailFar km and far clouds into the haze over kCloudHaze km.
const float kCloudFarthest = 60.0;
const float kCloudStep = 0.25;
const int kCloudLeastSteps = 12;
const int kCloudSteps = 48;
const float kCloudDetailNear = 12.0;
const float kCloudDetailFar = 30.0;
const float kCloudHaze = 35.0;
// The height through the layer (0..1) at which the history follows the clouds' drift.
const float kCloudReprojectionHeight = 0.35;

vec3 SkyViewAt(vec3 direction)
{
    float elevation = asin(clamp(direction.y, -1.0, 1.0));
    vec2 uv = vec2(atan(direction.z, direction.x) / (2.0 * kPi) + 0.5,
        0.5 + 0.5 * sign(elevation) * sqrt(abs(elevation) / (0.5 * kPi)));
    return textureLod(uSkyView, uv, 0.0).rgb;
}

// Henyey-Greenstein, normalized over the sphere.
float HenyeyGreenstein(float cosine, float g)
{
    float denominator = max(1.0 + g * g - 2.0 * g * cosine, 1e-4);
    return (1.0 - g * g) / (4.0 * kPi * denominator * sqrt(denominator));
}
// Strong forward scattering with a weaker backward lobe.
float CloudPhase(float cosine)
{
    return mix(HenyeyGreenstein(cosine, 0.8), HenyeyGreenstein(cosine, -0.3), 0.3);
}

// Optical depth from a point toward a light through the layer, in four lengthening steps without detail, each sample
// at jitter of its step: fixed sample points would light the clouds in contour bands that drift with them, while a
// jitter that changes each march averages out in the history.
float CloudLightDepth(vec3 position, vec3 toLight, float jitter)
{
    float depth = 0.0, travelled = 0.0, step = 0.12;
    for(int i = 0; i < 4; ++i)
    {
        travelled += step;
        vec3 point = position + toLight * (travelled - step * (1.0 - jitter));
        depth += CloudDensityAt(uCloudNoise, uCloudCoverage, point, (point.y - uClouds.x) / uClouds.y, uClouds.z, 0.0) *
            uClouds.w * step;
        step *= 1.8;
    }
    return depth * kCloudExtinction;
}

#ifdef PRISTON_ATMOSPHERE_CLOUD_MERGE
// The history moved with the clouds: the cloud at a texel's direction (taken kCloudReprojectionHeight up the layer)
// stood uCloudMotion farther back last frame, so the history is read where that point was seen. This frame's marched
// texels then blend into it by uCloudOffset.w; a new sky (uCloudOffset.w one) fills its four phases in turn and keeps
// the other texels unresampled, so nothing undefined spreads.
void main()
{
    ivec2 texel = ivec2(gl_FragCoord.xy);
    bool marched = (texel & ivec2(1)) == CloudPhase();
    if(uCloudOffset.w >= 1.0)
    {
        fragmentColor = marched ? texelFetch(uCloudUpdate, texel >> 1, 0) : texelFetch(uCloudHistory, texel, 0);
        return;
    }
    vec3 direction = CloudImageDirection((vec2(texel) + 0.5) * uTargetSize.zw);
    vec3 origin = vec3(0.0, uRadii.x + uRadii.z, 0.0);
    vec3 cloud = origin + direction *
        SphereExit(origin, direction, uRadii.x + uClouds.x + uClouds.y * kCloudReprojectionHeight);
    vec3 seen = normalize(cloud + vec3(uCloudMotion.x, 0.0, uCloudMotion.y) - origin);
    vec4 history = CloudImageAt(uCloudHistory, CloudImageUv(seen));
    fragmentColor = marched ? mix(history, texelFetch(uCloudUpdate, texel >> 1, 0), uCloudOffset.w) : history;
}
#endif

#ifdef PRISTON_ATMOSPHERE_CLOUDS
// The sine of the sun's elevation below which the moon lights the clouds; the deck's closing of the low sky from the
// coverage kDeckClosesAt over kDeckCloses (none under a fair sky, a third overcast, all of it in a storm).
const float kMoonLightsClouds = -0.02;
const float kDeckClosesAt = 0.45;
const float kDeckCloses = 0.35;

void main()
{
    ivec2 texel = ivec2(gl_FragCoord.xy) * 2 + CloudPhase();
    vec3 direction = CloudImageDirection((vec2(texel) + 0.5) / (2.0 * uTargetSize.xy));
    if(direction.y < 0.003 || uClouds.z <= 0.0)
    {
        fragmentColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec3 origin = vec3(0.0, uRadii.x + uRadii.z, 0.0);
    float bottom = uRadii.x + uClouds.x;
    float enter = SphereExit(origin, direction, bottom);
    float end = min(SphereExit(origin, direction, bottom + uClouds.y), enter + kCloudFarthest);
    int steps = int(clamp(ceil((end - enter) / kCloudStep), float(kCloudLeastSteps), float(kCloudSteps)));
    float dt = (end - enter) / float(steps);
    // Interleaved gradient noise stepped by the golden ratio once per march of the texel (every kCloudUpdatePhases
    // frames), so its successive jitters spread evenly over the history it averages.
    float jitter = fract(52.9829189 * fract(dot(vec2(texel) + 0.5, vec2(0.06711056, 0.00583715))) +
        floor(uCloudOffset.z / 4.0) * 0.618034);
    // The sun lights the clouds while it is up, the moon after it sets; the sky's zenith and horizon give their
    // ambient light.
    bool moonLights = uToSun.y < kMoonLightsClouds && uToMoon.w > 0.0;
    vec3 toLight = normalize(moonLights ? uToMoon.xyz : uToSun.xyz);
    vec3 lightLevel = moonLights ? uMoonColor.rgb * uToMoon.w : vec3(uToSun.w);
    float phase = CloudPhase(dot(direction, toLight));
    vec3 zenith = SkyViewAt(vec3(0.0, 1.0, 0.0));
    vec3 horizon = SkyViewAt(normalize(vec3(direction.x, 0.05, direction.z)));
    vec3 radiance = vec3(0.0);
    float transmittance = 1.0;
    for(int i = 0; i < steps && transmittance > 0.01; ++i)
    {
        float t = enter + (float(i) + jitter) * dt;
        vec3 position = origin + direction * t;
        float altitude = length(position) - uRadii.x;
        float height = (altitude - uClouds.x) / uClouds.y;
        vec3 point = vec3(position.x + uCloudOffset.x, altitude, position.z + uCloudOffset.y);
        float detail = clamp((kCloudDetailFar - t) / (kCloudDetailFar - kCloudDetailNear), 0.0, 1.0);
        float density = CloudDensityAt(uCloudNoise, uCloudCoverage, point, height, uClouds.z, detail) * uClouds.w;
        if(density <= 0.0)
            continue;
        float lightDepth = CloudLightDepth(point, toLight, fract(jitter + float(i) * 0.618034));
        // Single scattering by Beer's law with the dark sunward edges of a dense cloud (powder), and the light that
        // scatters many times and diffuses through thick cloud (two-stream transmittance, white and nearly
        // isotropic), which keeps an overcast deck's base grey instead of the sky's blue.
        float single = exp(-lightDepth) * mix(1.0, 1.0 - exp(-lightDepth * 2.0 - 0.1), 0.5) * phase;
        float diffuse = 0.25 / (1.0 + 0.11 * lightDepth);
        vec3 light = TransmittanceToSpace(position, toLight) * lightLevel;
        // A rain cloud's denser body keeps the sky's light from its base; under a closing sky the clouds light each
        // other and their ambient light turns grey; at night they keep a glow of their own (the night sky's, the
        // moon's and the towns' light below them), so a stormy night shows its deck against the darker sky.
        vec3 ambient = mix(horizon, zenith, height) * (0.5 + 0.5 * height) / uClouds.w;
        ambient = mix(ambient, vec3(Luminance(ambient)), clamp(uClouds.z, 0.0, 1.0));
        ambient += uCloudMotion.z * vec3(0.75, 0.8, 1.0) * (1.2 - height * 0.4);
        vec3 scattered = light * (single + diffuse * (0.4 + 0.6 * height) / uClouds.w) + ambient;
        float sampleTransmittance = exp(-density * kCloudExtinction * dt);
        radiance += transmittance * scattered * (1.0 - sampleTransmittance);
        transmittance *= sampleTransmittance;
    }
    // Far clouds fade into the haze between them and the viewer; under a closing sky the deck goes on past the march,
    // so the haze takes the deck's grey instead of opening onto the sky.
    float haze = exp(-enter / kCloudHaze);
    float closed = clamp((uClouds.z - kDeckClosesAt) / kDeckCloses, 0.0, 1.0);
    vec3 deck = (Luminance(mix(horizon, zenith, 0.3)) * 0.6 / uClouds.w + uCloudMotion.z) * vec3(0.92, 0.95, 1.0);
    fragmentColor = vec4(radiance * haze + deck * (1.0 - haze) * closed,
        mix(1.0, transmittance, haze) * (1.0 - (1.0 - haze) * closed));
}
#endif
#endif

#ifdef PRISTON_ATMOSPHERE_CLOUD_SHADOW
// The clouds' shadow on the ground: their transmittance toward the sun of every texel of kCloudShadowExtent km around
// the camera, marched through the layer with the eroding detail the sky shows, so only the ground under a visible cloud
// is shaded (without it the clouds' faint fringes shaded four times as much ground); the ground takes
// kCloudShadowDarkness of the optical depth (the light the clouds scatter forward softens the shadow's edges). The surfaces read it only while the sun stands
// above kSunCastsCloudShadows, so the march needs no other light.
const float kCloudShadowDarkness = 0.5;

void main()
{
    vec2 ground = (gl_FragCoord.xy * uTargetSize.zw - 0.5) * kCloudShadowExtent;
    vec3 position = vec3(ground.x, uRadii.x, ground.y);
    vec3 toSun = normalize(uToSun.xyz);
    vec3 toLight = normalize(vec3(toSun.x, max(toSun.y, kSunCastsCloudShadows), toSun.z));
    float enter = SphereExit(position, toLight, uRadii.x + uClouds.x);
    float exit = SphereExit(position, toLight, uRadii.x + uClouds.x + uClouds.y);
    const int kSteps = 10;
    float dt = (exit - enter) / float(kSteps);
    float depth = 0.0;
    for(int i = 0; i < kSteps; ++i)
    {
        vec3 crossing = position + toLight * (enter + (float(i) + 0.5) * dt);
        float altitude = length(crossing) - uRadii.x;
        depth += CloudDensityAt(uCloudNoise, uCloudCoverage, vec3(crossing.x + uCloudOffset.x, altitude, crossing.z + uCloudOffset.y),
            (altitude - uClouds.x) / uClouds.y, uClouds.z, 1.0) * dt;
    }
    fragmentColor = vec4(exp(-depth * kCloudExtinction * uClouds.w * kCloudShadowDarkness));
}
#endif
