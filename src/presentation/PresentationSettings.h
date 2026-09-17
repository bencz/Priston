#pragma once

namespace Priston::Presentation
{
enum class PresentationMode
{
    Capped,
    Synchronized,
    Unlimited
};

// Presentation policy only. It never supplies timing to simulation or gameplay.
struct PresentationSettings
{
    PresentationMode mode = PresentationMode::Capped;
    unsigned int frameRateLimit = 144;

    bool UsesVsync() const { return mode == PresentationMode::Synchronized; }
    bool UsesManualPacing() const { return mode == PresentationMode::Capped; }
};

// Parses registry-style ASCII strings without retaining either input pointer.
// Missing or invalid modes select capped presentation; an invalid limit selects
// the default 144 Hz cap. Limits from 1 through 1000 Hz are accepted.
PresentationSettings ParsePresentationSettings(const char* mode, const char* frameRateLimit);

const PresentationSettings& CurrentPresentationSettings();
void ConfigurePresentationSettings(const char* mode, const char* frameRateLimit);
}
