#include "presentation/environment/WeatherPresentation.h"

#include <algorithm>
#include <cmath>

namespace Priston::Presentation
{
namespace
{
constexpr float kTau = 6.28318530718f;
// A flash's pulse fades by e this many times a second.
constexpr float kPulseDecay = 9.0f;

using Game::World::WeatherKind;
using Game::World::WeatherState;

float Clouded(const WeatherState &weather)
{
    return weather.kind == WeatherKind::Clear ? 0.0f : 1.0f;
}

float Rained(const WeatherState &weather)
{
    return weather.Raining() ? static_cast<float>(weather.intensity) / 255.0f : 0.0f;
}

// 0 toward +z, 64 toward +x.
void Blown(const WeatherState &weather, float wind[2])
{
    const float angle = static_cast<float>(weather.windHeading) / 256.0f * kTau;
    const float speed = static_cast<float>(weather.wind) / 255.0f * WeatherPresentation::kMaxWind;
    wind[0] = std::sin(angle) * speed;
    wind[1] = std::cos(angle) * speed;
}

// Moves toward the target at a pace that crosses the whole range in span seconds.
float Ease(float value, float target, float seconds, float span)
{
    const float step = seconds / span;
    return value < target ? std::min(target, value + step) : std::max(target, value - step);
}

float Lerp(float from, float to, float t)
{
    return from + (to - from) * t;
}
} // namespace

WeatherPresentation::WeatherPresentation(std::uint32_t seed) : random_(seed) {}

void WeatherPresentation::Snap(const WeatherState &weather, bool shown)
{
    const WeatherState target = shown ? weather : WeatherState{};
    cloud_ = Clouded(target);
    rain_ = Rained(target);
    Blown(target, wind_);
}

void WeatherPresentation::Update(const WeatherState &weather, bool shown, float seconds)
{
    seconds = std::isfinite(seconds) ? std::max(seconds, 0.0f) : 0.0f;
    const WeatherState target = shown ? weather : WeatherState{};
    cloud_ = Ease(cloud_, Clouded(target), seconds, kCloudSeconds);
    rain_ = Ease(rain_, Rained(target), seconds, kRainSeconds);
    float wind[2];
    Blown(target, wind);
    const float turn = 1.0f - std::exp(-seconds * 3.0f / kWindSeconds);
    for(int axis = 0; axis < 2; ++axis)
        wind_[axis] = Lerp(wind_[axis], wind[axis], turn);
    sounding_.clear();
    UpdateLightning(target.kind == WeatherKind::Storm, seconds);
    UpdateSunBreaks(target, seconds);
}

// A light rain's clouds break over the sun in kBreakChance of the spells (kBreakMinSeconds to kBreakMaxSeconds each),
// the break opening and closing over kBreakSeconds; no other weather breaks.
void WeatherPresentation::UpdateSunBreaks(const WeatherState &weather, float seconds)
{
    const bool light = weather.Raining() && weather.intensity <= Game::World::kLightRainMost;
    if((untilBreak_ -= seconds) <= 0.0f)
    {
        untilBreak_ = Between(kBreakMinSeconds, kBreakMaxSeconds);
        breakTarget_ = Between(0.0f, 1.0f) < kBreakChance ? Between(0.5f, 1.0f) : 0.0f;
    }
    sunBreak_ = Ease(sunBreak_, light ? breakTarget_ : 0.0f, seconds, kBreakSeconds);
}

void WeatherPresentation::UpdateLightning(bool storm, float seconds)
{
    if(!storm)
        untilStrike_ = -1.0f;
    else
    {
        WanderActivity(seconds);
        if(untilStrike_ < 0.0f)
            untilStrike_ = NextStrike();
        else if((untilStrike_ -= seconds) <= 0.0f)
            Strike();
    }
    sinceStrike_ += seconds;
    float flash = 0.0f;
    for(int pulse = 0; pulse < pulseCount_; ++pulse)
    {
        const float age = sinceStrike_ - pulseTimes_[pulse];
        if(age >= 0.0f)
            flash = std::max(flash, pulses_[pulse] * std::exp(-age * kPulseDecay));
    }
    flash_ = flash;
    for(auto thunder = thunders_.begin(); thunder != thunders_.end();)
    {
        thunder->delay -= seconds;
        if(thunder->delay < 0.0f)
        {
            sounding_.push_back(thunder->volume);
            thunder = thunders_.erase(thunder);
        }
        else
            ++thunder;
    }
}

// The storm's activity eases toward a level drawn for each spell, so quiet and fierce spells come and go.
void WeatherPresentation::WanderActivity(float seconds)
{
    if((untilSpell_ -= seconds) <= 0.0f)
    {
        untilSpell_ = kActivitySpellSeconds * Between(0.5f, 1.5f);
        activityTarget_ = Between(kLeastActivity, kMostActivity);
    }
    activity_ = Lerp(activity_, activityTarget_, 1.0f - std::exp(-seconds / (kActivitySpellSeconds * 0.25f)));
}

// The wait to the next strike: soon after this one now and then, else exponential around the activity's mean.
float WeatherPresentation::NextStrike()
{
    if(Between(0.0f, 1.0f) < kFollowUpChance)
        return Between(kLeastStrikeSeconds, kFollowUpSeconds);
    const float mean = kMeanStrikeSeconds / std::max(activity_, kLeastActivity);
    return std::max(kLeastStrikeSeconds, -mean * std::log(1.0f - Between(0.0f, 1.0f) * 0.999f));
}

// Most strikes are far: nearness is drawn with its square. The near ones flash hardest and thunder soonest and loudest;
// the later flashes of one strike are fainter and come at uneven intervals.
void WeatherPresentation::Strike()
{
    untilStrike_ = NextStrike();
    sinceStrike_ = 0.0f;
    flashAzimuth_ = Between(0.0f, kTau);
    float nearness = Between(0.0f, 1.0f);
    nearness *= nearness;
    pulseCount_ = 1 + std::uniform_int_distribution<int>(0, kMostPulses - 1)(random_);
    pulses_[0] = Lerp(0.25f, 1.0f, nearness);
    pulseTimes_[0] = 0.0f;
    for(int pulse = 1; pulse < pulseCount_; ++pulse)
    {
        pulses_[pulse] = pulses_[0] * Between(0.3f, 0.95f);
        pulseTimes_[pulse] = pulseTimes_[pulse - 1] + Between(0.04f, 0.2f);
    }
    const float volume = Lerp(0.1f, 1.0f, nearness);
    if(volume >= kLeastThunder)
        thunders_.push_back({Lerp(kThunderMaxDelay, kThunderMinDelay, nearness) * Between(0.85f, 1.15f), volume});
}

float WeatherPresentation::Between(float low, float high)
{
    return low + std::uniform_real_distribution<float>(0.0f, 1.0f)(random_) * (high - low);
}
} // namespace Priston::Presentation
