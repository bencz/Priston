#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace Priston::Render
{
// Frame-local identity of immutable position palettes. StageRenderer owns the
// actual buffers; this shared index keeps D3D11 and GL reuse/budget rules equal.
// Unlike ConstantBufferCache, non-adjacent poses must survive intervening draws.
class SkinningPaletteCache
{
public:
    // At most 2 MiB of additional 256-matrix storage per renderer. Exhaustion
    // uses the ordinary upload buffer, never drops an actor or a bone.
    static constexpr std::size_t Capacity = 128;
    struct Entry
    {
        std::uint64_t revision = 0;
        unsigned int slot = 0;
        int boneCount = 0;
        bool uploaded = false;
    };

    void BeginFrame() noexcept { count_ = 0; }

    // Revision zero means the caller cannot promise immutable palette bytes.
    // Commit uploaded only after the backend upload succeeds. Entries are not
    // retained by callers across another Acquire or BeginFrame.
    Entry* Acquire(std::uint64_t revision, int boneCount) noexcept
    {
        if(!revision) return nullptr;
        auto last = entries_.begin() + count_;
        auto found = std::lower_bound(entries_.begin(), last, revision,
            [](const Entry& entry, std::uint64_t key) { return entry.revision < key; });
        if(found != last && found->revision == revision)
        {
            // An inconsistent identity must not access an incompletely sized
            // palette. Leave the cached generation intact and use scratch.
            return found->boneCount == boneCount ? &*found : nullptr;
        }
        if(count_ == Capacity) return nullptr;
        const auto slot = static_cast<unsigned int>(count_++);
        std::move_backward(found, last, last + 1);
        *found = {revision, slot, boneCount, false};
        return &*found;
    }

private:
    std::array<Entry, Capacity> entries_{};
    std::size_t count_ = 0;
};
}
