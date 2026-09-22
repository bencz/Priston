#pragma once

#include "render/scene/PointShadow.h"
#include <array>
#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Stable light-to-layer ownership, independent of the graphics API. Resident
// maps survive frames in which their update is not scheduled. Retiring owners
// fade before a layer can be reassigned; newly assigned layers are invalid.
class PointShadowCache
{
public:
    struct Slot
    {
        RenderPointLight light{};
        float strength = 0;
        std::uint64_t lastRendered = 0;
        bool occupied = false;
        bool desired = false;
        bool valid = false;
        bool poseDirty = false;
        std::vector<std::uint64_t> casterRevisions;
    };

    void Select(const FramePointLights& candidates, const float focus[3], float seconds)
    {
        ++frame_;
        fadeStep_ = std::clamp(seconds, 0.0f, 0.1f) / 0.2f;
        std::array<const RenderPointLight*, kPointShadowLightCount> selected{};
        std::array<float, kPointShadowLightCount> scores{};
        unsigned count = 0;
        for(unsigned i = 0; i < std::min(candidates.count, kMaxFramePointLights); ++i)
        {
            const auto& light = candidates.lights[i];
            float score = PointShadowScore(light, focus);
            for(const auto& slot : slots_)
                if(slot.occupied && SamePointShadowLight(slot.light.positionRange, light.positionRange))
                { score *= 1.15f; break; }
            unsigned insertion = count;
            while(insertion && score > scores[insertion - 1]) --insertion;
            if(score <= 0 || insertion >= selected.size()) continue;
            for(unsigned move = std::min(count, kPointShadowLightCount - 1); move > insertion; --move)
            { selected[move] = selected[move - 1]; scores[move] = scores[move - 1]; }
            selected[insertion] = &light;
            scores[insertion] = score;
            count = std::min(count + 1, kPointShadowLightCount);
        }
        for(auto& slot : slots_)
        {
            slot.desired = false;
            if(!slot.occupied) continue;
            for(unsigned i = 0; i < count; ++i)
                if(SamePointShadowLight(slot.light.positionRange, selected[i]->positionRange))
                { slot.desired = true; slot.light = *selected[i]; break; }
            if(slot.desired && slot.valid) slot.strength = std::min(1.0f, slot.strength + fadeStep_);
            if(!slot.desired)
            {
                slot.strength = std::max(0.0f, slot.strength - fadeStep_);
                if(slot.strength == 0) slot = {};
            }
        }
        for(unsigned i = 0; i < count; ++i)
        {
            bool found = false;
            for(const auto& slot : slots_)
                found |= slot.occupied && SamePointShadowLight(slot.light.positionRange, selected[i]->positionRange);
            if(found) continue;
            for(auto& slot : slots_)
                if(!slot.occupied)
                {
                    slot = {};
                    slot.light = *selected[i];
                    slot.occupied = slot.desired = true;
                    // Initial scene maps have no preceding image to transition
                    // from. Subsequent admissions fade in after their first render.
                    slot.strength = initialized_ ? 0.0f : 1.0f;
                    break;
                }
        }
        if(count) initialized_ = true;
    }

    // Caller supplies sorted unique pose generations for intersecting actors.
    // Removal is a change too: the old silhouette must not stay in the map.
    void SetCasterRevisions(unsigned index, const std::vector<std::uint64_t>& revisions)
    {
        if(index >= slots_.size() || !slots_[index].occupied) return;
        auto& slot = slots_[index];
        if(slot.casterRevisions != revisions)
        {
            slot.casterRevisions = revisions;
            slot.poseDirty = slot.valid;
        }
    }

    int NextUpdate(bool dirtyOnly = false) const
    {
        int best = -1;
        for(unsigned i = 0; i < slots_.size(); ++i)
        {
            const auto& slot = slots_[i];
            if(!slot.occupied || slot.lastRendered == frame_ ||
                (dirtyOnly ? !slot.poseDirty : (!slot.desired && !slot.poseDirty))) continue;
            if(best < 0 || (slots_[best].valid && !slot.valid) ||
                (slots_[best].valid == slot.valid && slot.lastRendered < slots_[best].lastRendered))
                best = static_cast<int>(i);
        }
        return best;
    }
    void MarkRendered(unsigned index)
    {
        if(index >= slots_.size()) return;
        auto& slot = slots_[index];
        slot.valid = true;
        slot.poseDirty = false;
        slot.lastRendered = frame_;
        if(slot.strength == 0 && slot.desired) slot.strength = std::min(1.0f, fadeStep_);
    }
    const std::array<Slot, kPointShadowLightCount>& Slots() const { return slots_; }

private:
    std::array<Slot, kPointShadowLightCount> slots_{};
    std::uint64_t frame_ = 0;
    float fadeStep_ = 0;
    bool initialized_ = false;
};
}
