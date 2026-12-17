#include "presentation/environment/EnvironmentLighting.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"
#include "render/shared/HdrComposition.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const std::string &message)
{
    if(!condition) throw std::runtime_error(message);
}

// Straight up the optical depth has a closed form: each exponential layer
// contributes its coefficient times its scale height (less the part above the
// top), and the ozone tent its peak times its half width.
void TestTransmittance()
{
    const AtmosphereParameters atmosphere;
    float zenith[3];
    AtmosphereTransmittance(atmosphere, 0.0f, 1.0f, zenith);
    const double thickness = atmosphere.topRadius - atmosphere.bottomRadius;
    for(int c = 0; c < 3; ++c)
    {
        const double depth =
            atmosphere.rayleighScattering[c] * atmosphere.rayleighScaleHeight *
                (1.0 - std::exp(-thickness / atmosphere.rayleighScaleHeight)) +
            atmosphere.mieExtinction * atmosphere.mieScaleHeight * (1.0 - std::exp(-thickness / atmosphere.mieScaleHeight)) +
            atmosphere.ozoneAbsorption[c] * atmosphere.ozoneHalfWidth;
        Require(std::abs(zenith[c] - std::exp(-depth)) < 2e-4, "The zenith transmittance is not the closed form");
    }
    float horizontal[3], downward[3], high[3];
    AtmosphereTransmittance(atmosphere, 0.0f, 0.0f, horizontal);
    AtmosphereTransmittance(atmosphere, 0.0f, -0.5f, downward);
    AtmosphereTransmittance(atmosphere, 10.0f, 1.0f, high);
    Require(horizontal[2] < zenith[2] && horizontal[0] / horizontal[2] > zenith[0] / zenith[2],
        "A low sun is not dimmer and redder");
    Require(downward[0] == 0.0f && downward[1] == 0.0f && downward[2] == 0.0f, "A ray into the ground transmits");
    Require(high[2] > zenith[2], "Thinner air above does not transmit more");
    float hazy[3];
    AtmosphereTransmittance(AtmosphereForTurbidity(3.0f), 0.0f, 1.0f, hazy);
    Require(hazy[1] < zenith[1], "Turbidity does not dim the sun");
    std::printf("Transmittance: zenith (%.3f, %.3f, %.3f), horizon (%.4f, %.4f, %.4f)\n", zenith[0], zenith[1],
        zenith[2], horizontal[0], horizontal[1], horizontal[2]);
}

void TestSkyViewMapping()
{
    for(const auto &direction : {std::array<float, 3>{1, 0, 0}, std::array<float, 3>{0.6f, 0.8f, 0},
        std::array<float, 3>{-0.48f, 0.6f, -0.64f}, std::array<float, 3>{0, -1, 0}, std::array<float, 3>{0, 0.05f, -0.99875f}})
    {
        float uv[2], back[3];
        AtmosphereSkyViewUv(direction.data(), uv);
        AtmosphereSkyViewDirection(uv, back);
        Require(uv[0] >= 0.0f && uv[0] <= 1.0f && uv[1] >= 0.0f && uv[1] <= 1.0f, "Sky-view coordinates leave the table");
        Require(std::abs(back[0] - direction[0]) < 1e-4f && std::abs(back[1] - direction[1]) < 1e-4f &&
            std::abs(back[2] - direction[2]) < 1e-4f, "The sky-view mapping does not invert");
    }
    // The clouds' projection: inverse above the horizon, by azimuth and the
    // square root of the elevation.
    for(const auto &direction : {std::array<float, 3>{0, 1, 0}, std::array<float, 3>{0.6f, 0.8f, 0},
        std::array<float, 3>{-0.48f, 0.6f, -0.64f}, std::array<float, 3>{0, 0.05f, -0.99875f}})
    {
        float cloudUv[2], back[3];
        AtmosphereCloudsUv(direction.data(), cloudUv);
        AtmosphereCloudsDirection(cloudUv, back);
        Require(std::abs(back[0] - direction[0]) < 1e-4f && std::abs(back[1] - direction[1]) < 1e-4f &&
            std::abs(back[2] - direction[2]) < 1e-4f, "The clouds' projection does not invert");
    }
    {
        const float zenith[3] = {0, 1, 0}, north[3] = {0, 0, 1}, oneDegree[3] = {0, 0.0174524f, 0.9998477f};
        float cloudUv[2];
        AtmosphereCloudsUv(zenith, cloudUv);
        Require(std::abs(cloudUv[1] - 1.0f) < 1e-6f, "The zenith is not the clouds' top row");
        AtmosphereCloudsUv(north, cloudUv);
        Require(cloudUv[0] == 0.5f && cloudUv[1] == 0.0f, "The horizon is not the clouds' bottom row");
        // The low sky holds most of the rows: its first degree takes a tenth of them.
        AtmosphereCloudsUv(oneDegree, cloudUv);
        Require(cloudUv[1] > 0.1f, "The clouds' image does not resolve the low sky");
    }
    float uv[2];
    const float horizon[3] = {0, 0, 1}, up[3] = {0, 1, 0}, slightly[3] = {0, 0.0174524f, 0.9998477f};
    AtmosphereSkyViewUv(horizon, uv);
    Require(std::abs(uv[1] - 0.5f) < 1e-6f, "The horizon is not the table's middle row");
    AtmosphereSkyViewUv(up, uv);
    Require(std::abs(uv[1] - 1.0f) < 1e-6f, "The zenith is not the table's top row");
    // One degree above the horizon takes far more than its share of rows.
    AtmosphereSkyViewUv(slightly, uv);
    Require((uv[1] - 0.5f) * kAtmosphereSkyViewHeight > 5.0f, "The table does not resolve the horizon");
}

void TestConstants()
{
    const AtmosphereParameters atmosphere;
    const float sun[3] = {0, 1, 0}, moon[3] = {1, 0, 0};
    AtmosphereShaderConstants constants;
    BuildAtmosphereConstants(atmosphere, sun, 0.75f, moon, 0.05f, 256, 128, &constants);
    Require(constants.rayleigh[2] == atmosphere.rayleighScattering[2] && constants.rayleigh[3] == 8.0f &&
        constants.mie[3] == atmosphere.mieAnisotropy && constants.radii[0] == 6360.0f && constants.radii[1] == 6460.0f &&
        constants.toSun[1] == 1.0f && constants.toSun[3] == 0.75f && constants.toMoon[0] == 1.0f &&
        constants.toMoon[3] == 0.05f && constants.targetSize[0] == 256.0f && constants.targetSize[3] == 1.0f / 128.0f,
        "The atmosphere constants are not packed");
}

// The sun rises in +x at dawn, crosses the sky by day and continues below the
// horizon at night, where the moon takes the sky; both arcs are continuous.
void TestSkyLights()
{
    using namespace Priston::Presentation;
    Priston::Render::EnvironmentLightingFrame noon, beforeDark, afterDark, midnight, beforeDawn, afterDawn;
    ResolveSkyLights(720.0f, noon);
    ResolveSkyLights(Priston::Game::World::kDarknessMinute - 0.01f, beforeDark);
    ResolveSkyLights(Priston::Game::World::kDarknessMinute + 0.01f, afterDark);
    ResolveSkyLights(60.0f, midnight);
    ResolveSkyLights(Priston::Game::World::kDawnMinute - 0.01f, beforeDawn);
    ResolveSkyLights(Priston::Game::World::kDawnMinute + 0.01f, afterDawn);
    Require(noon.sky && noon.skyToSun[1] > 0.9f && noon.skyMoonIlluminance == 0.0f, "The noon sun is not high");
    const auto close = [](const float a[3], const float b[3]) {
        return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]) < 0.01f;
    };
    Require(close(beforeDark.skyToSun, afterDark.skyToSun) && close(beforeDawn.skyToSun, afterDawn.skyToSun),
        "The sun jumps at darkness or dawn");
    Require(midnight.skyToSun[1] < -0.5f && midnight.skyToMoon[1] > 0.5f &&
        midnight.skyMoonIlluminance == kMoonSkyIlluminance, "At night the sun is not below and the moon above");
    Require(afterDark.skyMoonIlluminance < 0.01f * kMoonSkyIlluminance, "The moon does not fade in");
    const float length = std::sqrt(midnight.skyToSun[0] * midnight.skyToSun[0] +
        midnight.skyToSun[1] * midnight.skyToSun[1] + midnight.skyToSun[2] * midnight.skyToSun[2]);
    Require(std::abs(length - 1.0f) < 1e-4f, "The night sun is not a unit direction");
    const auto lighting = ResolveEnvironmentLighting(720.0f, 0.0f, 0.0f);
    Require(lighting.sky && close(lighting.skyToSun, noon.skyToSun), "Environment lighting does not carry the sky");
}
// The noise volume tiles (each channel wraps across the unit cube), stays in
// range and is not flat; coverage rises with the weather and stays a share.
void TestClouds()
{
    for(const auto &point : {std::array<float, 3>{0.1f, 0.2f, 0.3f}, std::array<float, 3>{0.73f, 0.05f, 0.91f}})
    {
        float a[4], b[4], c[4];
        CloudNoise(point[0], point[1], point[2], a);
        CloudNoise(point[0] + 1.0f, point[1], point[2] - 1.0f, b);
        CloudNoise(point[0], point[1] + 2.0f, point[2], c);
        for(int channel = 0; channel < 4; ++channel)
            Require(std::abs(a[channel] - b[channel]) < 1e-4f && std::abs(a[channel] - c[channel]) < 1e-4f &&
                a[channel] >= 0.0f && a[channel] <= 1.0f, "The cloud noise does not tile");
    }
    const auto texels = GenerateCloudNoise(16);
    Require(texels.size() == 16u * 16u * 16u * 4u, "The cloud noise volume has the wrong size");
    double sum = 0.0;
    float least = 1.0f, most = 0.0f;
    for(std::size_t i = 0; i < texels.size(); i += 4)
    {
        const float value = HalfToFloat(texels[i]);
        sum += value;
        least = std::min(least, value);
        most = std::max(most, value);
    }
    const double mean = sum / (texels.size() / 4);
    Require(mean > 0.2 && mean < 0.8 && least == 0.0f && most == 1.0f, "The cloud shape noise is flat or biased");
    Require(CloudCoverage(0.0f, 0.0f, 0.0f) == 0.0f &&
        CloudCoverage(0.25f, 0.0f, 0.0f) < CloudCoverage(0.25f, 1.0f, 0.0f) &&
        CloudCoverage(0.25f, 1.0f, 0.0f) < CloudCoverage(0.25f, 1.0f, 1.0f) &&
        CloudCoverage(0.25f, 1.0f, 1.0f) == 1.0f && CloudCoverageForSky(1.0f) == 0.75f,
        "Cloud cover does not follow the weather");
    Require(CloudDensity(1.0f) > CloudDensity(0.0f), "Rain clouds are not denser");
    // The coverage slice holds the volume's shape channel as its eased lookup reads it at kCloudCoverageSlice.
    {
        const auto volume = GenerateCloudNoise(kCloudNoiseSize);
        const auto slice = CloudCoverageSlice(volume, kCloudNoiseSize);
        Require(slice.size() == std::size_t(kCloudNoiseSize) * kCloudNoiseSize, "The coverage slice has the wrong size");
        const float position = kCloudCoverageSlice * kCloudNoiseSize + 0.5f;
        const unsigned cell = static_cast<unsigned>(position);
        const float f = position - static_cast<float>(cell), weight = f * f * (3.0f - 2.0f * f);
        float largest = 0.0f;
        for(unsigned z = 0; z < kCloudNoiseSize; z += 7)
            for(unsigned x = 0; x < kCloudNoiseSize; x += 5)
            {
                const auto shape = [&](unsigned y) {
                    return HalfToFloat(volume[((std::size_t(z) * kCloudNoiseSize + y) * kCloudNoiseSize + x) * 4]);
                };
                const float expected = shape(cell - 1) * (1.0f - weight) + shape(cell) * weight;
                largest = std::max(largest,
                    std::abs(HalfToFloat(slice[std::size_t(z) * kCloudNoiseSize + x]) - expected));
            }
        Require(largest < 1e-3f, "The coverage slice is not the volume's eased slice");
    }
    std::printf("Cloud noise: shape mean %.2f, range %.2f..%.2f\n", mean, least, most);
}
// The clouds' density as clouds.glsl computes it (keep the two in step), on
// the CPU over the same noise volume with eased trilinear wrapping lookups
// (SmoothCloudNoise): it measures the share of the visible sky the clouds
// cover, the calibration of CloudCoverageForSky.
struct CloudField
{
    std::vector<std::uint16_t> texels = GenerateCloudNoise(kCloudNoiseSize);
    std::vector<std::uint16_t> coverage = CloudCoverageSlice(texels, kCloudNoiseSize);

    static float Ease(float f)
    {
        return f * f * (3.0f - 2.0f * f);
    }

    std::array<float, 4> Sample(float u, float v, float w) const
    {
        const int size = static_cast<int>(kCloudNoiseSize);
        const float x = u * size - 0.5f, y = v * size - 0.5f, z = w * size - 0.5f;
        const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y)),
            z0 = static_cast<int>(std::floor(z));
        const float fx = Ease(x - x0), fy = Ease(y - y0), fz = Ease(z - z0);
        std::array<float, 4> result{};
        for(int corner = 0; corner < 8; ++corner)
        {
            const int dx = corner & 1, dy = (corner >> 1) & 1, dz = corner >> 2;
            const int ix = ((x0 + dx) % size + size) % size, iy = ((y0 + dy) % size + size) % size,
                iz = ((z0 + dz) % size + size) % size;
            const float weight = (dx ? fx : 1 - fx) * (dy ? fy : 1 - fy) * (dz ? fz : 1 - fz);
            const std::uint16_t *texel = &texels[((std::size_t(iz) * size + iy) * size + ix) * 4];
            for(int c = 0; c < 4; ++c)
                result[c] += weight * HalfToFloat(texel[c]);
        }
        return result;
    }

    // The coverage pattern (CloudCoverageAt): the slice with eased bilinear wrapping lookups.
    float Pattern(float u, float w) const
    {
        const int size = static_cast<int>(kCloudNoiseSize);
        const float x = u * size - 0.5f, z = w * size - 0.5f;
        const int x0 = static_cast<int>(std::floor(x)), z0 = static_cast<int>(std::floor(z));
        const float fx = Ease(x - x0), fz = Ease(z - z0);
        float result = 0.0f;
        for(int corner = 0; corner < 4; ++corner)
        {
            const int dx = corner & 1, dz = corner >> 1;
            const int ix = ((x0 + dx) % size + size) % size, iz = ((z0 + dz) % size + size) % size;
            result += (dx ? fx : 1 - fx) * (dz ? fz : 1 - fz) * HalfToFloat(coverage[std::size_t(iz) * size + ix]);
        }
        return result;
    }

    static float Remap(float value, float low, float high, float newLow, float newHigh)
    {
        return newLow + (value - low) * (newHigh - newLow) / std::max(high - low, 1e-5f);
    }

    // detail: the eroding detail's weight (the march fades it out with distance).
    float Density(float x, float altitude, float z, float height, float coverage, float detail = 1.0f) const
    {
        if(height <= 0.0f || height >= 1.0f)
            return 0.0f;
        const float pattern = Pattern(x / kCloudCoverageTile, z / kCloudCoverageTile);
        const float local = std::clamp(coverage + (pattern - 0.5f) * 0.7f, 0.0f, 1.0f);
        float density = 0.0f;
        if(local > 0.0f)
        {
            const float profile = std::clamp(height * 5.0f, 0.0f, 1.0f) *
                std::clamp((1.0f - height) * (1.0f + 2.0f * (1.0f - local)), 0.0f, 1.0f);
            const auto shapeNoise = Sample(x / kCloudNoiseTile, altitude / kCloudNoiseTile, z / kCloudNoiseTile);
            const float fbm = shapeNoise[1] * 0.625f + shapeNoise[2] * 0.25f + shapeNoise[3] * 0.125f;
            const float shape = Remap(shapeNoise[0], fbm - 1.0f, 1.0f, 0.0f, 1.0f) * profile;
            density = std::clamp(Remap(shape, 1.0f - local, 1.0f, 0.0f, 1.0f), 0.0f, 1.0f) * local;
            if(detail > 0.0f && density > 0.0f)
            {
                const auto detailNoise = Sample(x / kCloudDetailTile, altitude / kCloudDetailTile,
                    z / kCloudDetailTile);
                float erosion = detailNoise[1] * 0.625f + detailNoise[2] * 0.25f + detailNoise[3] * 0.125f;
                erosion += (1.0f - 2.0f * erosion) * std::clamp(height * 4.0f, 0.0f, 1.0f);
                const float eroded = std::clamp(Remap(density, erosion * 0.38f, 1.0f, 0.0f, 1.0f), 0.0f, 1.0f);
                density += (eroded - density) * detail;
            }
        }
        const float stratus = std::clamp((coverage - 0.7f) / 0.3f, 0.0f, 1.0f) * std::clamp(height * 8.0f, 0.0f, 1.0f) *
            std::clamp((0.6f - height) * 4.0f, 0.0f, 1.0f);
        return std::max(density, stratus * 0.35f);
    }

    // Share of the visible sky (uniform in solid angle, flat ground, within
    // 60 km as the clouds' march, its detail fading from 12 to 30 km) whose
    // optical depth exceeds one half.
    float SkyShare(float coverage) const
    {
        constexpr int kRings = 40, kSegments = 80, kSteps = 48;
        int covered = 0;
        for(int ring = 0; ring < kRings; ++ring)
        {
            const float y = (ring + 0.5f) / kRings, horizontal = std::sqrt(1.0f - y * y);
            for(int segment = 0; segment < kSegments; ++segment)
            {
                const float angle = 6.2831853f * (segment + 0.5f) / kSegments;
                const float dx = horizontal * std::cos(angle), dz = horizontal * std::sin(angle);
                const float enter = kCloudBottom / y;
                const float step = (std::min((kCloudBottom + kCloudThickness) / y, enter + 60.0f) - enter) / kSteps;
                float depth = 0.0f;
                for(int k = 0; k < kSteps && depth < 0.5f; ++k)
                {
                    const float t = enter + (k + 0.5f) * step, altitude = y * t;
                    depth += Density(dx * t + 7.0f, altitude, dz * t + 11.0f, (altitude - kCloudBottom) / kCloudThickness,
                        coverage, std::clamp((30.0f - t) / 18.0f, 0.0f, 1.0f)) * kCloudExtinction * step;
                }
                covered += depth > 0.5f ? 1 : 0;
            }
        }
        return static_cast<float>(covered) / (kRings * kSegments);
    }

    struct Ground
    {
        double underCloud, shaded, light;
    };

    // Under an overhead sun over 60 km of ground: the share under a visible
    // cloud (vertical optical depth above one half, 24 steps), and the share
    // the shadow map (atmosphere.frag's cloud shadow pass: ten steps through
    // the layer with the eroding detail, half the optical depth) shades
    // below half the direct light and the mean light it lets through.
    Ground GroundShadow(float coverage) const
    {
        constexpr int kSide = 100, kSteps = 24;
        Ground ground{};
        for(int j = 0; j < kSide; ++j)
            for(int i = 0; i < kSide; ++i)
            {
                const float x = 60.0f * (i + 0.5f) / kSide, z = 60.0f * (j + 0.5f) / kSide;
                float depth = 0.0f;
                for(int k = 0; k < kSteps; ++k)
                {
                    const float height = (k + 0.5f) / kSteps;
                    depth += Density(x, kCloudBottom + height * kCloudThickness, z, height, coverage) *
                        kCloudExtinction * kCloudThickness / kSteps;
                }
                float shadowDepth = 0.0f;
                for(int k = 0; k < 10; ++k)
                {
                    const float height = (k + 0.5f) / 10.0f;
                    shadowDepth += Density(x, kCloudBottom + height * kCloudThickness, z, height, coverage) *
                        kCloudThickness / 10.0f;
                }
                const float light = std::exp(-shadowDepth * kCloudExtinction * 0.5f);
                ground.underCloud += depth > 0.5f ? 1.0 : 0.0;
                ground.shaded += light < 0.5f ? 1.0 : 0.0;
                ground.light += light;
            }
        ground.underCloud /= kSide * kSide;
        ground.shaded /= kSide * kSide;
        ground.light /= kSide * kSide;
        return ground;
    }
};

// A requested share of the visible sky is the share the clouds cover, in fair
// weather, as the weather clouds over and in rain.
void TestCloudCover()
{
    const CloudField field;
    for(const float share : {0.1f, 0.25f, 0.5f, 0.8f})
    {
        const float measured = field.SkyShare(CloudCoverage(share, 0.0f, 0.0f));
        std::printf("Cloud cover: %.2f of the sky requested, %.3f covered\n", share, measured);
        Require(std::abs(measured - share) < 0.05f, "The clouds do not cover the requested share of the sky");
    }
    const float overcast = field.SkyShare(CloudCoverage(kFairWeatherCloudCover, 1.0f, 0.0f));
    const float rain = field.SkyShare(CloudCoverage(kFairWeatherCloudCover, 1.0f, 1.0f));
    std::printf("Cloud cover: overcast %.3f, rain %.3f\n", overcast, rain);
    Require(std::abs(overcast - kOvercastCloudCover) < 0.05f && rain > 0.995f,
        "The weather does not cloud the sky over and close it in rain");
}

// The clouds' shadow falls on the ground under the visible clouds and no
// wider, its core dark and its edges softened by the light the clouds scatter
// forward; a fair-weather sky leaves most of the sun's light.
void TestCloudShadow()
{
    const CloudField field;
    for(const float share : {0.25f, 0.5f, 0.8f})
    {
        const auto ground = field.GroundShadow(CloudCoverage(share, 0.0f, 0.0f));
        std::printf("Cloud shadow: %.2f of the sky, %.3f of the ground under clouds, %.3f shaded, light %.3f\n",
            share, ground.underCloud, ground.shaded, ground.light);
        Require(ground.shaded <= ground.underCloud && ground.shaded > 0.5 * ground.underCloud,
            "The clouds' shadow is not under the clouds");
        Require(share != kFairWeatherCloudCover || ground.light > 0.8, "Fair-weather clouds shade too much ground");
    }
    Require(field.GroundShadow(CloudCoverage(1.0f, 0.0f, 0.0f)).light < 0.05, "A closed sky casts no shadow");
}

// The sky's weather and night effects: the sun reaches the ground through the
// weather's clouds by the square of the clear share, or kSunBreakLight of it
// through a break; the night's sights fade in
// as the sun sinks from 2 to 12 degrees below the horizon; the rainbow stands in
// a light rain with a low sun shining through the clouds.
void TestSkyEffects()
{
    Require(SunThroughClouds(0.0f, 0.0f) == 1.0f && SunThroughClouds(1.0f, 0.0f) == 0.0f &&
        std::abs(SunThroughClouds(0.5f, 0.0f) - 0.25f) < 1e-6f &&
        std::abs(SunThroughClouds(1.0f, 1.0f) - Priston::Render::Photometry::kSunBreakLight) < 1e-6f,
        "The sun does not dim with the clouds nor shine through a break");
    const auto sine = [](float degrees) { return std::sin(degrees * 3.14159265f / 180.0f); };
    Require(NightShare(sine(10.0f)) == 0.0f && NightShare(sine(-2.0f)) == 0.0f &&
        std::abs(NightShare(sine(-7.0f)) - 0.5f) < 1e-3f && NightShare(sine(-12.0f)) == 1.0f,
        "The night's sights do not follow the sun's depth");
    const float low = 20.0f * 3.14159265f / 180.0f;
    std::printf("Rainbow: light rain %.2f, no rain %.2f, downpour %.2f, high sun %.2f, set sun %.2f, overcast %.2f\n",
        RainbowStrength(1.0f, 0.2f, low), RainbowStrength(1.0f, 0.0f, low), RainbowStrength(1.0f, 1.0f, low),
        RainbowStrength(1.0f, 0.2f, 1.0f), RainbowStrength(1.0f, 0.2f, -0.05f), RainbowStrength(0.0f, 0.2f, low));
    // The morning mist rises from 3:00, is thickest at 4:30 and lifts by 8:00; rain and mist bring the fog nearer and
    // make it denser.
    Require(MorningMist(1.0f, 179.0f) == 0.0f && MorningMist(0.8f, 270.0f) == 0.8f && MorningMist(1.0f, 480.0f) == 0.0f &&
        MorningMist(1.0f, 375.0f) > 0.4f && MorningMist(1.0f, 375.0f) < 0.6f && MorningMist(0.0f, 270.0f) == 0.0f,
        "The morning mist does not follow the hours");
    float startScale = 0.0f, densityScale = 0.0f;
    WeatherFog(1.0f, 0.0f, &startScale, &densityScale);
    Require(std::abs(startScale - kRainFogStart) < 1e-6f && std::abs(densityScale - kRainFogDensity) < 1e-6f, "The rain's fog");
    WeatherFog(0.0f, 1.0f, &startScale, &densityScale);
    Require(std::abs(startScale - 1.0f / 3.0f) < 1e-6f && std::abs(densityScale - 3.0f) < 1e-6f, "The mist's fog");
    WeatherFog(0.0f, 0.0f, &startScale, &densityScale);
    Require(startScale == 1.0f && densityScale == 1.0f, "A clear day changed the field's fog");
    Require(RainbowStrength(1.0f, 0.2f, low) > 0.99f && RainbowStrength(1.0f, 0.0f, low) == 0.0f &&
        RainbowStrength(1.0f, 1.0f, low) == 0.0f && RainbowStrength(1.0f, 0.2f, 1.0f) == 0.0f &&
        RainbowStrength(1.0f, 0.2f, -0.05f) == 0.0f && RainbowStrength(0.0f, 0.2f, low) == 0.0f,
        "The rainbow does not need a light rain and a low sun through the clouds");
}

} // namespace

int main()
{
    try
    {
        TestTransmittance();
        TestSkyViewMapping();
        TestConstants();
        TestSkyLights();
        TestClouds();
        TestCloudCover();
        TestCloudShadow();
        TestSkyEffects();
        std::printf("Atmosphere tests passed\n");
        return 0;
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
