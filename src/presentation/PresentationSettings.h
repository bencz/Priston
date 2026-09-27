#pragma once

namespace Priston::Presentation
{
// Presentation policy only. It never supplies timing to simulation or gameplay.
// The engine synchronizes presentation with the display; the developer
// override PRISTON_PRESENTATION=unlimited removes it for measurements.
struct PresentationSettings
{
    bool synchronized = true;
    // Upper bound for scene MSAA; the backend uses the largest supported count.
    unsigned int multisampleLimit = 8;
    // Nonzero only when synchronization was requested but the swap chain runs
    // unsynchronized: the frame loop then paces itself to the display rate.
    unsigned int pacingRate = 0;
};

// Parses registry-style ASCII strings without retaining either input pointer.
// Multisampling accepts off (or 1), 2, 4 and 8; anything else keeps 8. The
// override is ASCII case-insensitive "unlimited"; anything else synchronizes.
PresentationSettings ParsePresentationSettings(const char* multisample, const char* developerOverride = nullptr);

const PresentationSettings& CurrentPresentationSettings();
// Reads the developer override from the environment.
void ConfigurePresentationSettings(const char* multisample);
void SetPresentationPacingRate(unsigned int hertz);
}
