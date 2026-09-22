#pragma once

#include "game/world/GameTime.h"
#include <algorithm>
#include <cmath>

namespace Priston::Presentation
{
struct SkyLightSample
{
    float darkness = 0;
    float color[3]{};
};

// Weather changes the visible dome, not the map's day/glow/night base-light
// profile. Unrecognized/special sky overrides keep their separate owner.
inline int OutdoorLightingCode(int drawnCode, bool weatherDome,
    const int (&fieldCodes)[3], float minutes)
{
    if(weatherDome) return fieldCodes[Game::World::SkyPeriod(minutes)];
    for(int code : fieldCodes) if(code == drawnCode) return drawnCode;
    return -1;
}

// Authored sky light and darkness share one server-time transition.
// Changing channels in independent tick/delay loops can brighten twilight
// again after darkness has already reached its target.
class SkyLightingBlend
{
public:
    SkyLightSample Sample(SkyLightSample requested, int skyCode, float minutes)
    {
        const float minute = Game::World::WrapTimeOfDay(minutes);
        if(!initialized_)
        {
            from_ = target_ = requested_ = requested;
            skyCode_ = skyCode;
            start_ = minute;
            initialized_ = true;
        }
        else if(skyCode != skyCode_ || requested.darkness != requested_.darkness ||
            !std::equal(requested.color, requested.color + 3, requested_.color))
        {
            from_ = Evaluate(minute);
            requested_ = target_ = requested;
            skyCode_ = skyCode;
            start_ = minute;
            // Authored warm RGB must not increase base brightness while the
            // clear-sky cycle is darkening. Preserve all three target colors;
            // raise darkness only by the compensation necessary to prevent it.
            if(Game::World::SkyPeriod(minute) != 0 && target_.darkness >= from_.darkness)
                for(int c = 0; c < 3; ++c)
                    target_.darkness = std::max(target_.darkness,
                        from_.darkness + target_.color[c] - from_.color[c]);
        }
        return Evaluate(minute);
    }

    void Reset() { initialized_ = false; }
    const SkyLightSample& Target() const { return target_; }

private:
    SkyLightSample Evaluate(float minute) const
    {
        float elapsed = minute - start_;
        if(elapsed < -720) elapsed += Game::World::kMinutesPerDay;
        float t = std::clamp(elapsed / 10.0f, 0.0f, 1.0f);
        t = t * t * (3.0f - 2.0f * t);
        SkyLightSample result;
        result.darkness = from_.darkness + (target_.darkness - from_.darkness) * t;
        for(int c = 0; c < 3; ++c)
            result.color[c] = from_.color[c] + (target_.color[c] - from_.color[c]) * t;
        return result;
    }

    SkyLightSample from_{}, target_{}, requested_{};
    float start_ = 0;
    int skyCode_ = -1;
    bool initialized_ = false;
};
}
