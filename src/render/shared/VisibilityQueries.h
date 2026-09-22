#pragma once

#include <algorithm>
#include "render/scene/DepthVisibility.h"

namespace Priston::Render
{
// A completed occlusion result is a visibility bound, not an aesthetic fade
// target. Apply falling coverage immediately; smooth only reappearance.
inline float ResolveVisibilityOpacity(float current, float coverage, float elapsedSeconds)
{
    const float target = std::isfinite(coverage) ? std::clamp(coverage, 0.0f, 1.0f) : 0.0f;
    if(!std::isfinite(current) || target <= current) return target;
    const float elapsed = std::isfinite(elapsedSeconds) ? std::clamp(elapsedSeconds, 0.0f, 0.1f) : 0.0f;
    return current + (target - current) * (1.0f - std::exp(-12.0f * elapsed));
}

struct VisibilityQueryState
{
    bool pending = false;
    bool scheduled = false;
    bool hasIssued = false;
    float coverage = 0.0f; // Unknown sources cannot flash through an occluder.
    float normalizationSamples = 1.0f;
    std::uint64_t lastIssuedFrame = 0;
    std::uint64_t lastUsedFrame = 0;

    DepthVisibilityRequest Schedule(std::uint64_t key, std::uint64_t frame)
    {
        constexpr std::uint64_t cadence = 4;
        const auto slot = (key >> 4u) & (cadence - 1u);
        const bool issue =
            !pending && !scheduled && (!hasIssued || (lastIssuedFrame != frame && (frame & (cadence - 1u)) == slot));
        if (issue)
            scheduled = true;
        return {coverage, issue};
    }
    void Issued(std::uint64_t frame, float samples)
    {
        normalizationSamples = samples;
        pending = true;
        hasIssued = true;
        lastIssuedFrame = frame;
    }
};

template <class Queries, class Release>
void AdvanceVisibilityQueries(Queries &queries, std::uint64_t frame, Release &&release)
{
    constexpr std::uint64_t lifetime = 300;
    for (auto it = queries.begin(); it != queries.end();)
    {
        if (it->second.lastUsedFrame + lifetime >= frame)
        {
            it->second.scheduled = false;
            ++it;
        }
        else
        {
            release(it->second.object);
            it = queries.erase(it);
        }
    }
}
} // namespace Priston::Render
