#include "presentation/PresentationSettings.h"

#include <climits>

namespace
{
constexpr unsigned int kDefaultFrameRateLimit = 144;
constexpr unsigned int kMaximumFrameRateLimit = 1000;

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

bool ParseFrameRateLimit(const char* value, unsigned int* limit)
{
    if(!value || !*value || !limit)
        return false;

    unsigned int parsed = 0;
    for(const char* cursor = value; *cursor; ++cursor)
    {
        const unsigned char character = static_cast<unsigned char>(*cursor);
        if(character < '0' || character > '9')
            return false;
        const unsigned int digit = character - '0';
        if(parsed > (UINT_MAX - digit) / 10)
            return false;
        parsed = parsed * 10 + digit;
    }

    if(parsed == 0 || parsed > kMaximumFrameRateLimit)
        return false;
    *limit = parsed;
    return true;
}

Priston::Presentation::PresentationSettings currentSettings;
}

namespace Priston::Presentation
{
PresentationSettings ParsePresentationSettings(const char* mode, const char* frameRateLimit)
{
    PresentationSettings settings;
    settings.frameRateLimit = kDefaultFrameRateLimit;

    if(EqualsAsciiIgnoreCase(mode, "synchronized"))
        settings.mode = PresentationMode::Synchronized;
    else if(EqualsAsciiIgnoreCase(mode, "unlimited"))
        settings.mode = PresentationMode::Unlimited;
    else
        settings.mode = PresentationMode::Capped;

    unsigned int limit = 0;
    if(ParseFrameRateLimit(frameRateLimit, &limit))
        settings.frameRateLimit = limit;
    return settings;
}

const PresentationSettings& CurrentPresentationSettings()
{
    return currentSettings;
}

void ConfigurePresentationSettings(const char* mode, const char* frameRateLimit)
{
    currentSettings = ParsePresentationSettings(mode, frameRateLimit);
}
}
