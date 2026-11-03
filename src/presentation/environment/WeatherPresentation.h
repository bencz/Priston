#pragma once

#include "game/world/WeatherSchedule.h"

#include <cstdint>
#include <random>
#include <vector>

namespace Priston::Presentation
{
// The weather the client shows (after Etervale's WeatherPresentation): the field's weather eased in, clear while the
// setting is off. The clouds gather and part over kCloudSeconds, the rain swells and stops over kRainSeconds and the
// wind turns over kWindSeconds. A storm's lightning comes as a real storm's does, never on a beat: its activity wanders
// between quiet and fierce spells, the time to the next strike is drawn from an exponential law around
// kMeanStrikeSeconds over the activity, and a strike often brings another soon after. Most strikes are far off: a faint
// flash and a late, low rumble, or none for the farthest; a few are near, bright and loud at once. Each flickers in one
// to four flashes. Under a light rain the clouds now and then break over the sun for a while (SunBreak). It draws from
// its own generator, so it takes no number from the game's.
class WeatherPresentation
{
  public:
    static constexpr float kCloudSeconds = 6.0f;
    static constexpr float kRainSeconds = 4.0f;
    static constexpr float kWindSeconds = 3.0f;
    // Ground speed of the strongest wind, world units per second.
    static constexpr float kMaxWind = 360.0f;
    static constexpr float kMeanStrikeSeconds = 9.0f;
    static constexpr float kLeastActivity = 0.25f;
    static constexpr float kMostActivity = 1.8f;
    static constexpr float kActivitySpellSeconds = 40.0f;
    static constexpr float kFollowUpChance = 0.3f;
    static constexpr float kFollowUpSeconds = 2.5f;
    static constexpr float kLeastStrikeSeconds = 0.35f;
    static constexpr float kThunderMinDelay = 0.2f;
    static constexpr float kThunderMaxDelay = 6.0f;
    static constexpr float kLeastThunder = 0.18f;
    static constexpr float kBreakChance = 0.4f;
    static constexpr float kBreakMinSeconds = 20.0f;
    static constexpr float kBreakMaxSeconds = 60.0f;
    static constexpr float kBreakSeconds = 6.0f;

    explicit WeatherPresentation(std::uint32_t seed = 0x57454154u);

    // Takes the weather at once (entering the world) instead of easing in.
    void Snap(const Game::World::WeatherState &weather, bool shown);
    // Eases toward the weather over seconds of real time; thunders that sound now go to Thunders().
    void Update(const Game::World::WeatherState &weather, bool shown, float seconds);

    float Cloud() const { return cloud_; }
    float Rain() const { return rain_; }
    // The lightning's flash (0..1) and the last strike's compass heading (radians), where it lights the clouds.
    float Flash() const { return flash_; }
    float FlashAzimuth() const { return flashAzimuth_; }
    // A break in the clouds passing the sun (0..1), only in a light rain.
    float SunBreak() const { return sunBreak_; }
    // The wind on the ground (world units per second along x and z).
    const float *Wind() const { return wind_; }
    // The volumes (0..1) of the thunders that sound in this update.
    const std::vector<float> &Thunders() const { return sounding_; }

  private:
    void UpdateLightning(bool storm, float seconds);
    void UpdateSunBreaks(const Game::World::WeatherState &weather, float seconds);
    void WanderActivity(float seconds);
    float NextStrike();
    void Strike();
    float Between(float low, float high);

    static constexpr int kMostPulses = 4;
    std::mt19937 random_;
    float cloud_ = 0.0f, rain_ = 0.0f, flash_ = 0.0f, flashAzimuth_ = 0.0f, sunBreak_ = 0.0f;
    float wind_[2] = {};
    float pulses_[kMostPulses] = {}, pulseTimes_[kMostPulses] = {};
    int pulseCount_ = 0;
    float sinceStrike_ = 1e9f, untilStrike_ = -1.0f;
    float activity_ = 1.0f, activityTarget_ = 1.0f, untilSpell_ = 0.0f;
    float breakTarget_ = 0.0f, untilBreak_ = 0.0f;
    struct Thunder
    {
        float delay;
        float volume;
    };
    std::vector<Thunder> thunders_;
    std::vector<float> sounding_;
};
} // namespace Priston::Presentation
