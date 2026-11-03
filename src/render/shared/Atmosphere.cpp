#include "render/shared/Atmosphere.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

void ExtinctionAt(const AtmosphereParameters &atmosphere, double altitude, double extinction[3])
{
    const double rayleigh = std::exp(-altitude / atmosphere.rayleighScaleHeight);
    const double mie = std::exp(-altitude / atmosphere.mieScaleHeight);
    const double ozone = std::max(0.0, 1.0 - std::abs(altitude - atmosphere.ozoneCenter) / atmosphere.ozoneHalfWidth);
    for(int c = 0; c < 3; ++c)
        extinction[c] = atmosphere.rayleighScattering[c] * rayleigh + atmosphere.mieExtinction * mie +
            atmosphere.ozoneAbsorption[c] * ozone;
}
} // namespace

float RainbowStrength(float sunThrough, float rain, float sunElevation)
{
    const auto smooth = [](float x) {
        x = std::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    };
    const float light = std::clamp(sunThrough * kRainbowSunShare, 0.0f, 1.0f);
    const float falling = smooth(rain / kRainbowRainStart) *
        (1.0f - smooth((rain - kRainbowRainFadeStart) / kRainbowRainFade));
    const float low = std::clamp(sunElevation / kRainbowLeastSun, 0.0f, 1.0f) *
        std::clamp((kRainbowRadius - sunElevation) / kRainbowSunFade, 0.0f, 1.0f);
    return light * falling * low;
}

float MorningMist(float strength, float dayMinute)
{
    if(!(strength > 0.0f))
        return 0.0f;
    const float rising = std::clamp((dayMinute - kMistStartMinute) / (kMistPeakMinute - kMistStartMinute), 0.0f, 1.0f);
    const float lifting = std::clamp((kMistEndMinute - dayMinute) / (kMistEndMinute - kMistPeakMinute), 0.0f, 1.0f);
    const float share = std::min(rising, lifting);
    return strength * share * share * (3.0f - 2.0f * share);
}

void WeatherFog(float rain, float mist, float *startScale, float *densityScale)
{
    rain = std::clamp(rain, 0.0f, 1.0f);
    mist = std::max(mist, 0.0f);
    *startScale = (1.0f + (kRainFogStart - 1.0f) * rain) / (1.0f + kMistFogNear * mist);
    *densityScale = (1.0f + (kRainFogDensity - 1.0f) * rain) * (1.0f + kMistFogDensity * mist);
}

AtmosphereParameters AtmosphereForTurbidity(float turbidity)
{
    AtmosphereParameters atmosphere;
    const float scale = std::max(turbidity, 0.0f);
    atmosphere.mieScattering *= scale;
    atmosphere.mieExtinction *= scale;
    return atmosphere;
}

void AtmosphereTransmittance(const AtmosphereParameters &atmosphere, float altitude, float cosZenith, float rgb[3])
{
    const double r = atmosphere.bottomRadius + std::max(altitude, 0.0f);
    const double mu = std::clamp(static_cast<double>(cosZenith), -1.0, 1.0);
    // The ray (sqrt(1 - mu^2), mu) from (0, r): it meets the ground when it
    // descends and passes within the ground's radius.
    const double ground = r * r * (mu * mu - 1.0) + double(atmosphere.bottomRadius) * atmosphere.bottomRadius;
    if(mu < 0.0 && ground >= 0.0)
    {
        rgb[0] = rgb[1] = rgb[2] = 0.0f;
        return;
    }
    const double top = double(atmosphere.topRadius);
    const double length = -r * mu + std::sqrt(std::max(r * r * (mu * mu - 1.0) + top * top, 0.0));
    constexpr int kSteps = 256;
    const double step = length / kSteps;
    double depth[3] = {};
    const double sine = std::sqrt(1.0 - mu * mu);
    for(int i = 0; i < kSteps; ++i)
    {
        const double t = (i + 0.5) * step;
        const double x = sine * t, y = r + mu * t;
        double extinction[3];
        ExtinctionAt(atmosphere, std::sqrt(x * x + y * y) - atmosphere.bottomRadius, extinction);
        for(int c = 0; c < 3; ++c)
            depth[c] += extinction[c] * step;
    }
    for(int c = 0; c < 3; ++c)
        rgb[c] = static_cast<float>(std::exp(-depth[c]));
}

void AtmosphereSkyViewUv(const float direction[3], float uv[2])
{
    const double elevation = std::asin(std::clamp(static_cast<double>(direction[1]), -1.0, 1.0));
    const double azimuth = std::atan2(static_cast<double>(direction[2]), static_cast<double>(direction[0]));
    const double s = (elevation < 0.0 ? -1.0 : 1.0) * std::sqrt(std::abs(elevation) / (kPi * 0.5));
    uv[0] = static_cast<float>(azimuth / (2.0 * kPi) + 0.5);
    uv[1] = static_cast<float>(0.5 + 0.5 * s);
}

void AtmosphereSkyViewDirection(const float uv[2], float direction[3])
{
    const double s = 2.0 * uv[1] - 1.0;
    const double elevation = (s < 0.0 ? -1.0 : 1.0) * s * s * kPi * 0.5;
    const double azimuth = (uv[0] - 0.5) * 2.0 * kPi;
    direction[0] = static_cast<float>(std::cos(elevation) * std::cos(azimuth));
    direction[1] = static_cast<float>(std::sin(elevation));
    direction[2] = static_cast<float>(std::cos(elevation) * std::sin(azimuth));
}

void AtmosphereCloudsUv(const float direction[3], float uv[2])
{
    const double elevation = std::asin(std::clamp(static_cast<double>(direction[1]), 0.0, 1.0));
    uv[0] = static_cast<float>(std::atan2(direction[0], direction[2]) / (2.0 * kPi) + 0.5);
    uv[1] = static_cast<float>(std::sqrt(elevation / (0.5 * kPi)));
}

void AtmosphereCloudsDirection(const float uv[2], float direction[3])
{
    const double elevation = static_cast<double>(uv[1]) * uv[1] * 0.5 * kPi;
    const double azimuth = (uv[0] - 0.5) * 2.0 * kPi;
    direction[0] = static_cast<float>(std::sin(azimuth) * std::cos(elevation));
    direction[1] = static_cast<float>(std::sin(elevation));
    direction[2] = static_cast<float>(std::cos(azimuth) * std::cos(elevation));
}

void BuildAtmosphereConstants(const AtmosphereParameters &atmosphere, const float toSun[3], float sunIlluminance,
    const float toMoon[3], float moonIlluminance, int width, int height, AtmosphereShaderConstants *constants)
{
    *constants = {};
    for(int c = 0; c < 3; ++c)
    {
        constants->rayleigh[c] = atmosphere.rayleighScattering[c];
        constants->ozone[c] = atmosphere.ozoneAbsorption[c];
        constants->ground[c] = atmosphere.groundAlbedo;
        constants->toSun[c] = toSun[c];
        constants->toMoon[c] = toMoon[c];
        constants->moonColor[c] = kMoonSkyColor[c];
    }
    constants->rayleigh[3] = atmosphere.rayleighScaleHeight;
    constants->mie[0] = atmosphere.mieScattering;
    constants->mie[1] = atmosphere.mieExtinction;
    constants->mie[2] = atmosphere.mieScaleHeight;
    constants->mie[3] = atmosphere.mieAnisotropy;
    constants->ozone[3] = atmosphere.ozoneCenter;
    constants->radii[0] = atmosphere.bottomRadius;
    constants->radii[1] = atmosphere.topRadius;
    constants->radii[2] = atmosphere.observerAltitude;
    constants->radii[3] = atmosphere.ozoneHalfWidth;
    constants->ground[3] = kNightSkyGlow;
    constants->toSun[3] = sunIlluminance;
    constants->toMoon[3] = moonIlluminance;
    constants->targetSize[0] = static_cast<float>(width);
    constants->targetSize[1] = static_cast<float>(height);
    constants->targetSize[2] = 1.0f / static_cast<float>(width);
    constants->targetSize[3] = 1.0f / static_cast<float>(height);
}
} // namespace Priston::Render
