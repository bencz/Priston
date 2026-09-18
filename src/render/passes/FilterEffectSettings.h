#pragma once
#include <algorithm>

namespace Priston
{
namespace Render
{
	struct FilterEffectSettings
	{
		bool motionBlur = false;
		bool brightContrast = false;
		float motionAlpha = 0.0f;
		float brightContrastAlpha = 0.0f;
	};

    inline void ApplyFilterSettings(const FilterEffectSettings &incoming, FilterEffectSettings &current,
                                    bool &historyValid)
    {
        const bool motionWasEnabled = current.motionBlur;
        current = incoming;
        current.motionAlpha = std::clamp(incoming.motionAlpha, 0.0f, 1.0f);
        current.brightContrastAlpha = std::clamp(incoming.brightContrastAlpha, 0.0f, 1.0f);
        if (!current.motionBlur || !motionWasEnabled)
            historyValid = false;
    }
}
}
