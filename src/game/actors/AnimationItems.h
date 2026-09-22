#pragma once

#include <cstddef>
#include <cstdint>

struct smMODELINFO;

namespace Priston::Game
{
inline constexpr std::uint16_t UnarmedMotionItem = 0xffff;
inline constexpr std::uint16_t UnavailableMotionItem = 0xfffe;

// Bind the shipped player INX weapon references to the current sItem indices.
// Call once on the freshly read model, before linked motions are published.
// Unrelated models are untouched. An unidentified player layout returns false
// without mutation; it must not be interpreted using a different item order.
bool BindAnimationItems(const char* path, std::size_t fileSize, smMODELINFO& model);

// Equipment that shares a weapon model also shares its authored animation.
// Tiers without a verified asset reference use the preceding authored tier of
// the same family, handedness, attack mode and model attachment. Equipment
// identity/model/stats are never changed. If no compatible tier exists, keep CODE.
std::uint32_t AnimationWeaponCode(std::uint32_t equippedCode);
}
