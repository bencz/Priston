#include "presentation/PresentationSettings.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

void SetOverride(const char* value)
{
#ifdef _WIN32
    _putenv_s("PRISTON_PRESENTATION", value ? value : "");
#else
    if(value) setenv("PRISTON_PRESENTATION", value, 1);
    else unsetenv("PRISTON_PRESENTATION");
#endif
}
}

int main()
{
    using namespace Priston::Presentation;
    try
    {
        const auto& initial = CurrentPresentationSettings();
        Require(initial.synchronized && initial.multisampleLimit == 8 && initial.pacingRate == 0,
            "default presentation policy changed");
        Require(ParsePresentationSettings(nullptr).synchronized &&
            ParsePresentationSettings(nullptr, "capped").synchronized &&
            ParsePresentationSettings(nullptr, "").synchronized,
            "only the developer override may disable synchronization");
        Require(!ParsePresentationSettings(nullptr, "unlimited").synchronized &&
            !ParsePresentationSettings(nullptr, "UnLimited").synchronized,
            "developer override did not parse case-insensitively");

        Require(ParsePresentationSettings(nullptr).multisampleLimit == 8 &&
            ParsePresentationSettings("OFF").multisampleLimit == 1 &&
            ParsePresentationSettings("1").multisampleLimit == 1 &&
            ParsePresentationSettings("2").multisampleLimit == 2 &&
            ParsePresentationSettings("4").multisampleLimit == 4 &&
            ParsePresentationSettings("8").multisampleLimit == 8 &&
            ParsePresentationSettings("16").multisampleLimit == 8 &&
            ParsePresentationSettings("x4").multisampleLimit == 8,
            "multisample limit parsing changed");

        SetOverride(nullptr);
        ConfigurePresentationSettings("4");
        Require(CurrentPresentationSettings().synchronized && CurrentPresentationSettings().multisampleLimit == 4,
            "configured multisample limit was not retained");
        SetPresentationPacingRate(144);
        Require(CurrentPresentationSettings().pacingRate == 144, "fallback pacing rate was not retained");
        SetPresentationPacingRate(5000);
        Require(CurrentPresentationSettings().pacingRate == 1000, "fallback pacing rate was not bounded");
        SetPresentationPacingRate(0);
        Require(CurrentPresentationSettings().pacingRate == 0, "fallback pacing could not be disabled");

        SetOverride("unlimited");
        ConfigurePresentationSettings(nullptr);
        SetPresentationPacingRate(144);
        Require(!CurrentPresentationSettings().synchronized && CurrentPresentationSettings().pacingRate == 0,
            "unsynchronized measurements were paced");
        SetOverride(nullptr);
        ConfigurePresentationSettings(nullptr);
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
