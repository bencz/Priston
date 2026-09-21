#pragma once

#include <cstdint>

namespace Priston::Items
{
// An appearance is not a catalogue index or a wire identity. assetNumber == 0
// selects the existing class/costume table; otherwise it names a body INX tier.
struct ArmorAppearance
{
    int legacySlot = 0;
    int assetNumber = 0;

    constexpr bool operator==(ArmorAppearance other) const noexcept
    {
        return legacySlot == other.legacySlot && assetNumber == other.assetNumber;
    }
};

ArmorAppearance ResolveArmorAppearance(std::uint32_t code) noexcept;
// Returns false for legacy appearances, invalid tiers/jobs or an undersized buffer.
bool FormatArmorAsset(ArmorAppearance appearance, int jobCode, char* output,
    unsigned capacity) noexcept;
}
