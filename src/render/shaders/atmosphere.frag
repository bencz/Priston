#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Physical sky (Hillaire 2020, "A Scalable and Production Ready Sky and
// Atmosphere Rendering Technique"): lookup tables of the transmittance to
// space (PRISTON_ATMOSPHERE_TRANSMITTANCE), of the light every scattering
// order beyond the first adds (PRISTON_ATMOSPHERE_MULTIPLE) and of the sky's
// radiance around the viewer (PRISTON_ATMOSPHERE_SKY_VIEW), and the sky the
// stage shows with its procedural clouds (PRISTON_ATMOSPHERE_SKY). Lengths in
// km; the planet's centre is at the origin and y is up.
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

#ifdef PRISTON_ATMOSPHERE_SKY
// The sky-view table's coordinates of a direction (AtmosphereSkyViewUv) and
// back; this pass's target shares them at a finer resolution.
layout(binding = 2) uniform sampler2D uSkyView;
layout(binding = 3) uniform sampler3D uCloudNoise;
#include "clouds.glsl"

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
    float denominator = 1.0 + g * g - 2.0 * g * cosine;
    return (1.0 - g * g) / (4.0 * kPi * denominator * sqrt(denominator));
}
// Strong forward scattering with a weaker backward lobe.
float CloudPhase(float cosine, float spread)
{
    return mix(HenyeyGreenstein(cosine, 0.8 * spread), HenyeyGreenstein(cosine, -0.25 * spread), 0.35);
}

// Optical depth from a point toward a light through the layer, in six
// lengthening steps without detail.
float CloudLightDepth(vec3 position, vec3 toLight)
{
    float depth = 0.0, travelled = 0.0;
    for(int i = 0; i < 6; ++i)
    {
        float step = 0.08 * float(i + 1);
        vec3 point = position + toLight * (travelled + 0.5 * step);
        travelled += step;
        depth += CloudDensityAt(uCloudNoise, point, (point.y - uClouds.x) / uClouds.y, uClouds.z, false) *
            uClouds.w * step;
    }
    return depth * kCloudExtinction;
}

void main()
{
    ivec2 texel = ivec2(gl_FragCoord.xy);
    // One texel in eight per frame, unless the whole sky is new.
    if(uCloudOffset.w < 0.5 && ((texel.x & 3) | ((texel.y & 1) << 2)) != int(uCloudOffset.z))
        discard;
    vec2 uv = gl_FragCoord.xy * uTargetSize.zw;
    float s = 2.0 * uv.y - 1.0;
    float elevation = sign(s) * s * s * kPi * 0.5;
    float azimuth = (uv.x - 0.5) * 2.0 * kPi;
    vec3 direction = vec3(cos(elevation) * cos(azimuth), sin(elevation), cos(elevation) * sin(azimuth));
    vec3 sky = SkyViewAt(direction);
    if(uClouds.z <= 0.0 || direction.y <= 0.0)
    {
        fragmentColor = vec4(sky, 1.0);
        return;
    }
    vec3 origin = vec3(0.0, uRadii.x + uRadii.z, 0.0);
    float bottom = uRadii.x + uClouds.x;
    float enter = SphereExit(origin, direction, bottom);
    float span = min(SphereExit(origin, direction, bottom + uClouds.y) - enter, 120.0);
    const int kSteps = 48;
    float step = span / float(kSteps);
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 toSun = normalize(uToSun.xyz), toMoon = normalize(uToMoon.xyz);
    // The dominant light's path through the cloud lights both.
    vec3 toLight = toSun.y > -0.1 || uToMoon.w <= 0.0 ? toSun : toMoon;
    float cosSun = dot(direction, toSun), cosMoon = dot(direction, toMoon);
    // The sky's light on the clouds: zenith and horizon around the view.
    vec3 skyLight = 0.5 * (SkyViewAt(vec3(0.0, 1.0, 0.0)) +
        SkyViewAt(normalize(vec3(direction.x, 0.05, direction.z)))) * 0.7;
    vec3 radiance = vec3(0.0);
    float transmittance = 1.0;
    for(int i = 0; i < kSteps; ++i)
    {
        float t = enter + (float(i) + jitter) * step;
        vec3 position = origin + direction * t;
        float altitude = length(position) - uRadii.x;
        float height = (altitude - uClouds.x) / uClouds.y;
        vec3 point = vec3(position.x + uCloudOffset.x, altitude, position.z + uCloudOffset.y);
        float density = CloudDensityAt(uCloudNoise, point, height, uClouds.z, true) * uClouds.w;
        if(density <= 0.001)
            continue;
        float extinction = density * kCloudExtinction;
        float lightDepth = CloudLightDepth(point, toLight);
        // Multiple scattering as fading octaves (Wrenninge): deeper light
        // keeps a wider, weaker share.
        float sunScatter = 0.0, moonScatter = 0.0;
        float weight = 1.0, attenuation = 1.0, spread = 1.0;
        for(int octave = 0; octave < 3; ++octave)
        {
            float through = weight * exp(-lightDepth * attenuation);
            sunScatter += through * CloudPhase(cosSun, spread);
            moonScatter += through * CloudPhase(cosMoon, spread);
            weight *= 0.5;
            attenuation *= 0.5;
            spread *= 0.5;
        }
        // Light gathers inside a cloud before it scatters out (powder), and
        // what diffuses through the cloud's depth arrives without direction:
        // about a tenth of the light under the thickest clouds.
        float powder = 1.0 - exp(-2.0 * lightDepth);
        float diffuse = 1.0 / (4.0 * kPi * (1.0 + 0.11 * lightDepth));
        vec3 light = TransmittanceToSpace(position, toSun) * uToSun.w * (sunScatter * mix(1.0, powder, 0.5) + diffuse);
        if(uToMoon.w > 0.0)
            light += TransmittanceToSpace(position, toMoon) * uMoonColor.rgb * uToMoon.w * (moonScatter + diffuse);
        // The base sees the ground and the air below, the top the blue sky.
        light += mix(vec3(dot(skyLight, vec3(0.2126, 0.7152, 0.0722))) * 0.5, skyLight, height);
        float sampleTransmittance = exp(-extinction * step);
        radiance += transmittance * light * (1.0 - sampleTransmittance);
        transmittance *= sampleTransmittance;
        // What the rest of the cloud lets through is lost; the sun's disc,
        // far brighter than the sky, must not show through the remainder.
        if(transmittance < 0.01)
        {
            transmittance = 0.0;
            break;
        }
    }
    // Distant clouds fade into the air in front of them.
    // Distant clouds take the colour of the air in front of them and keep
    // covering what lies behind.
    float haze = exp(-max(enter + 0.5 * span - 8.0, 0.0) / 25.0);
    radiance = radiance * haze + sky * (1.0 - transmittance) * (1.0 - haze);
    fragmentColor = vec4(sky * transmittance + radiance, transmittance);
}
#endif
