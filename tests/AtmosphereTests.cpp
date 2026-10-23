#include "presentation/environment/EnvironmentLighting.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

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
    // The clouds' projection: inverse above the horizon, the zenith at the
    // centre, the horizon on the circle, beyond it the horizon again.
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
        const float zenith[3] = {0, 1, 0}, east[3] = {1, 0, 0}, corner[2] = {1, 1};
        float cloudUv[2], back[3];
        AtmosphereCloudsUv(zenith, cloudUv);
        Require(cloudUv[0] == 0.5f && cloudUv[1] == 0.5f, "The zenith is not the clouds' centre");
        AtmosphereCloudsUv(east, cloudUv);
        Require(cloudUv[0] == 1.0f && cloudUv[1] == 0.5f, "The horizon is not the clouds' circle");
        AtmosphereCloudsDirection(corner, back);
        Require(std::abs(back[1]) < 1e-6f && std::abs(back[0] - back[2]) < 1e-6f, "Beyond the circle is not the horizon");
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
    const auto lighting = ResolveEnvironmentLighting(720.0f, 0.0f, 0.0f, 0);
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
    int least = 255, most = 0;
    for(std::size_t i = 0; i < texels.size(); i += 4)
    {
        sum += texels[i];
        least = std::min<int>(least, texels[i]);
        most = std::max<int>(most, texels[i]);
    }
    const double mean = sum / (texels.size() / 4) / 255.0;
    Require(mean > 0.2 && mean < 0.8 && most - least > 100, "The cloud shape noise is flat or biased");
    Require(CloudCoverage(0.0f, 0.0f, 0.0f) == 0.0f && CloudCoverage(0.4f, 0.0f, 0.0f) == 0.4f &&
        CloudCoverage(0.4f, 1.0f, 0.0f) > 0.8f && CloudCoverage(0.4f, 1.0f, 1.0f) == 1.0f &&
        CloudCoverage(0.9f, 1.0f, 0.0f) >= 0.9f, "Cloud cover does not follow the weather");
    Require(CloudDensity(1.0f) > CloudDensity(0.0f), "Rain clouds are not denser");
    std::printf("Cloud noise: shape mean %.2f, range %d..%d\n", mean, least, most);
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
        std::printf("Atmosphere tests passed\n");
        return 0;
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
