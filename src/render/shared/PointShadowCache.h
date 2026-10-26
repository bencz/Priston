#pragma once

#include "render/scene/PointShadow.h"
#include <array>
#include <cstdint>

namespace Priston::Render
{
// Stable light-to-slot ownership, independent of the graphics API. A slot owns
// the six faces of one lamp's depth map, drawn from the animated models that
// reach each face. Face keys identify those casters; a face is redrawn only when
// its key changes. Retiring owners fade before a slot can be reassigned; newly
// assigned slots are invalid until every face is drawn.
class PointShadowCache
{
public:
    static constexpr unsigned kAllFaces = (1u << kPointShadowFaceCount) - 1;
    using FaceKeys = std::array<std::uint64_t, kPointShadowFaceCount>;

    struct Slot
    {
        RenderPointLight light{};
        float strength = 0;
        FaceKeys faceKeys{}, pendingFaceKeys{};
        unsigned composedFaces = 0;
        bool occupied = false;
        bool desired = false;
        bool valid = false;
    };

    void Select(const FramePointLights& candidates, const float focus[3], float seconds)
    {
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

    // Face keys must change whenever a caster that can reach the face changes,
    // appears or disappears; removal must not leave the old silhouette behind.
    void SetKeys(unsigned index, const FaceKeys& faceKeys)
    {
        if(index >= slots_.size() || !slots_[index].occupied) return;
        slots_[index].pendingFaceKeys = faceKeys;
    }

    // Faces never drawn since the slot was assigned.
    unsigned UncomposedFaces(unsigned index) const
    {
        return index < slots_.size() ? kAllFaces & ~slots_[index].composedFaces : 0;
    }
    // Faces to redraw: never drawn or changed casters.
    unsigned ComposeMask(unsigned index) const
    {
        if(index >= slots_.size() || !slots_[index].occupied) return 0;
        const auto& slot = slots_[index];
        unsigned faces = kAllFaces & ~slot.composedFaces;
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
            if(slot.faceKeys[face] != slot.pendingFaceKeys[face]) faces |= 1u << face;
        return faces;
    }
    void MarkComposed(unsigned index, unsigned faces)
    {
        if(index >= slots_.size()) return;
        auto& slot = slots_[index];
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
            if(faces & (1u << face)) slot.faceKeys[face] = slot.pendingFaceKeys[face];
        slot.composedFaces |= faces & kAllFaces;
        if(slot.composedFaces != kAllFaces) return;
        slot.valid = true;
        if(slot.strength == 0 && slot.desired) slot.strength = std::min(1.0f, fadeStep_);
    }
    const std::array<Slot, kPointShadowLightCount>& Slots() const { return slots_; }

private:
    std::array<Slot, kPointShadowLightCount> slots_{};
    float fadeStep_ = 0;
    bool initialized_ = false;
};
}
