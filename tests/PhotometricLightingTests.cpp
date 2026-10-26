#include "render/shared/PointLightFalloff.h"
#include "presentation/environment/PhotometricExposure.h"

#include <cmath>
#include <limits>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace Priston::Render;
namespace Presentation = Priston::Presentation;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

bool Near(double a, double b, double tolerance)
{
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::fabs(b));
}

void TestFalloff()
{
    // Classic lamps keep 1 - d^2/r^2.
    Require(PointLightAttenuation(0.0f, 10000.0f, false, 0.0f) == 1.0f &&
        PointLightAttenuation(2500.0f, 10000.0f, false, 0.0f) == 0.75f &&
        PointLightAttenuation(20000.0f, 10000.0f, false, 0.0f) == 0.0f, "The classic falloff changed");
    // Photometric lamps: inverse square well inside the range, zero at it.
    const float range = 1000.0f;
    const float closer = PointLightAttenuation(40.0f * 40.0f, range * range, true, 0.0f);
    const float farther = PointLightAttenuation(80.0f * 80.0f, range * range, true, 0.0f);
    Require(Near(closer, 1.0 / 1600.0, 1e-4) && Near(closer / farther, 4.0, 1e-3), "The photometric falloff is not an inverse square");
    Require(PointLightAttenuation(range * range, range * range, true, 0.0f) == 0.0f &&
        PointLightAttenuation(0.9f * range * 0.9f * range, range * range, true, 0.0f) > 0.0f,
        "The photometric window does not end at the range");
    // Never brighter than at the emitting sphere, or than at one unit.
    Require(PointLightAttenuation(10.0f, range * range, true, 6.0f) == PointLightAttenuation(36.0f, range * range, true, 6.0f) &&
        Near(PointLightAttenuation(0.0f, range * range, true, 0.0f), 1.0, 1e-6), "The photometric falloff is unbounded");

    RenderPointLight classic;
    classic.positionRange[3] = 200.0f;
    classic.color[0] = 255.0f;
    RenderPointLight photometric = classic;
    photometric.photometric = true;
    photometric.color[1] = -2.0e6f;
    Require(Near(PointLightStrength(photometric, 100.0f * 100.0f), 2.0e6 / 1.0e4 * std::pow(1.0 - 0.0625, 2.0), 1e-4),
        "The strength does not take the largest channel's magnitude");
    Require(Near(PointLightReferenceStrength(classic), 255.0 * (1.0 - 1.0 / 16.0), 1e-6),
        "The reference strength is not taken at a quarter of the range");
}

void TestExposure()
{
    // Interiors keep the classic day and lamp-lit night exposures.
    Require(Presentation::PhotometricExposureEv100(0, Presentation::kDaylightEv100) == Presentation::kDaylightEv100 &&
        Near(Presentation::PhotometricExposureEv100(220, Presentation::kDaylightEv100), Presentation::kNightEv100, 1e-6),
        "Interiors do not follow the lamp curve");
    const float dusk = Presentation::PhotometricExposureEv100(84, Presentation::kDaylightEv100);
    Require(dusk < Presentation::kDaylightEv100 && dusk > Presentation::kNightEv100, "Dusk is not between day and night");
    // One candela at one metre is one lux; a white surface then shows
    // E * H / pi, at 255 per unit.
    const double unitsPerMeter = 1.0 / Presentation::kWorldMetersPerUnit;
    const float exposure = Presentation::PhotometricExposure(0.0f);
    const double perMeter = Presentation::PhotometricLampScale(exposure) / (unitsPerMeter * unitsPerMeter);
    Require(Near(perMeter, 255.0 / 1.2 / 3.14159265358979, 1e-5), "Candela do not convert through the exposure");
    Require(Near(Presentation::PhotometricLampScale(Presentation::PhotometricExposure(4.0f)) * 16.0,
        Presentation::PhotometricLampScale(exposure), 1e-5), "Four stops do not divide the lamp scale by sixteen");
}
}

int main()
{
    try
    {
        TestFalloff();
        TestExposure();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
