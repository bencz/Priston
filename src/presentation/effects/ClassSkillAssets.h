#pragma once

#include <cstddef>
#include <array>
#include <string_view>

namespace Priston::Presentation
{
// Asset sets, NOT JOB_CODE/JobBitMask or network skill identifiers.
enum class ClassAssetSet { Assassin, Shaman };

enum class ParticleAssetStatus { Loadable, InvalidEventTiming };

struct ClassParticleAsset
{
    const char* name = nullptr;
    ParticleAssetStatus status = ParticleAssetStatus::Loadable;
    constexpr ClassParticleAsset() = default;
    constexpr ClassParticleAsset(const char* name, ParticleAssetStatus status = ParticleAssetStatus::Loadable)
        : name(name), status(status) {}
};

struct ClassSkillAssets
{
    const char* name;
    const char* buttonStem;
    // Candidate components from the client asset pack. Ordering does not specify
    // execution order, attachment, duration, or animation hit timing.
    // Three is the largest component bundle in this T1-T4 asset set, not an
    // emitter or gameplay limit. Unused array entries are nullptr.
    std::array<ClassParticleAsset, 3> particles;
    std::array<const char*, 3> sounds;
};

struct ClassPresentationAssets
{
    const char* name;
    const char* animationIndex;
    const char* buttonDirectory;
    const char* soundDirectory;
    // UI order: four skills per tier, T1-T4 only. Never serialize these offsets.
    const ClassSkillAssets* skills;
    std::size_t skillCount;
};

// Immutable, process-lifetime data. Unknown sets/names return nullptr.
// These APIs do not register a playable class, preload assets or start effects.
const ClassPresentationAssets* FindClassPresentationAssets(ClassAssetSet set) noexcept;
const ClassSkillAssets* FindClassSkillAssets(ClassAssetSet set, std::string_view name) noexcept;
}
