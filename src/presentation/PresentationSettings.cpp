#include "presentation/PresentationSettings.h"

#include <algorithm>
#include <cstdlib>

namespace
{
constexpr unsigned int kMaximumPacingRate = 1000;

bool EqualsAsciiIgnoreCase(const char* value, const char* expected)
{
    if(!value || !expected)
        return false;
    while(*value && *expected)
    {
        const unsigned char left = static_cast<unsigned char>(*value++);
        const unsigned char right = static_cast<unsigned char>(*expected++);
        const unsigned char normalizedLeft = left >= 'A' && left <= 'Z'
            ? static_cast<unsigned char>(left + ('a' - 'A')) : left;
        const unsigned char normalizedRight = right >= 'A' && right <= 'Z'
            ? static_cast<unsigned char>(right + ('a' - 'A')) : right;
        if(normalizedLeft != normalizedRight)
            return false;
    }
    return *value == '\0' && *expected == '\0';
}

Priston::Presentation::PresentationSettings currentSettings;
}

namespace Priston::Presentation
{
PresentationSettings ParsePresentationSettings(const char* multisample, const char* developerOverride)
{
    PresentationSettings settings;
    settings.synchronized = !EqualsAsciiIgnoreCase(developerOverride, "unlimited");
    if(EqualsAsciiIgnoreCase(multisample, "off") || EqualsAsciiIgnoreCase(multisample, "1"))
        settings.multisampleLimit = 1;
    else if(EqualsAsciiIgnoreCase(multisample, "2"))
        settings.multisampleLimit = 2;
    else if(EqualsAsciiIgnoreCase(multisample, "4"))
        settings.multisampleLimit = 4;
    return settings;
}

const PresentationSettings& CurrentPresentationSettings()
{
    return currentSettings;
}

void ConfigurePresentationSettings(const char* multisample)
{
    currentSettings = ParsePresentationSettings(multisample, std::getenv("PRISTON_PRESENTATION"));
}

void SetPresentationPacingRate(unsigned int hertz)
{
    currentSettings.pacingRate = currentSettings.synchronized ? std::min(hertz, kMaximumPacingRate) : 0;
}
}
