#include "presentation/PresentationSettings.h"

#include <cstdio>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

void RequireSettings(const Priston::Presentation::PresentationSettings& settings,
    Priston::Presentation::PresentationMode mode, unsigned int limit,
    bool vsync, bool manualPacing, const char* message)
{
    Require(settings.mode == mode && settings.frameRateLimit == limit &&
        settings.UsesVsync() == vsync && settings.UsesManualPacing() == manualPacing, message);
}
}

int main()
{
    using namespace Priston::Presentation;
    try
    {
        RequireSettings(CurrentPresentationSettings(), PresentationMode::Capped, 144, false, true,
            "default presentation policy changed");
        RequireSettings(ParsePresentationSettings("cApPeD", "240"), PresentationMode::Capped, 240, false, true,
            "capped mode did not parse case-insensitively");
        RequireSettings(ParsePresentationSettings("SYNCHRONIZED", "60"), PresentationMode::Synchronized, 60, true, false,
            "synchronized mode did not disable manual pacing");
        RequireSettings(ParsePresentationSettings("unlimited", "1000"), PresentationMode::Unlimited, 1000, false, false,
            "unlimited mode has the wrong presentation policy");

        RequireSettings(ParsePresentationSettings(nullptr, nullptr), PresentationMode::Capped, 144, false, true,
            "missing registry values did not use defaults");
        RequireSettings(ParsePresentationSettings("unknown", "invalid"), PresentationMode::Capped, 144, false, true,
            "invalid registry values did not use defaults");
        RequireSettings(ParsePresentationSettings("synchronized", "0"), PresentationMode::Synchronized, 144, true, false,
            "zero frame limit was accepted");
        RequireSettings(ParsePresentationSettings("capped", "1001"), PresentationMode::Capped, 144, false, true,
            "out-of-range frame limit was accepted");
        RequireSettings(ParsePresentationSettings("capped", "120hz"), PresentationMode::Capped, 144, false, true,
            "non-numeric frame limit was accepted");

        ConfigurePresentationSettings("unlimited", "360");
        RequireSettings(CurrentPresentationSettings(), PresentationMode::Unlimited, 360, false, false,
            "configured presentation policy was not retained");
        ConfigurePresentationSettings("capped", "144");
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
