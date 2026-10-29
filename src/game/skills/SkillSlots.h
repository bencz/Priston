#pragma once

#include <algorithm>

// Usable skill slots: slot 0 is the normal attack, then four per job tier (slots 1-4 tier 1 ... 17-20 tier 5).
// The save record keeps slots 1..SKILL_SLOT_COUNT at index slot-1.
constexpr int SKILL_SLOTS_PER_TIER = 4;
constexpr int SKILL_TIER_COUNT = 5;
constexpr int SKILL_SLOT_COUNT = SKILL_SLOTS_PER_TIER * SKILL_TIER_COUNT;
constexpr int CHANGE_JOB_MAX = SKILL_TIER_COUNT - 1;

// Tiers 4 and 5 (slots 13..20) spend the elite pool (SkillPoint4); tiers 1-3 the normal one.
constexpr int ELITE_SKILL_FIRST_SLOT = 13;
constexpr int TIER5_SKILL_FIRST_SLOT = 17;

// The highest learnable skill level and the character levels between two learned levels of one skill.
constexpr int SKILL_POINT_MAX = 10;
constexpr int SKILL_LEVELS_PER_POINT = 2;

inline bool IsEliteSkillSlot( int slot )
{
	return slot>=ELITE_SKILL_FIRST_SLOT;
}

// Slots open at job tier ChangeJob (0..CHANGE_JOB_MAX): the normal attack plus four per reached tier.
inline int SkillSlotsForChangeJob( int changeJob )
{
	return 1 + SKILL_SLOTS_PER_TIER*( std::clamp( changeJob , 0 , CHANGE_JOB_MAX )+1 );
}

// The character level that learning the skill's next level needs: RequireLevel, then 2 more per learned level.
inline int SkillPointRequiredLevel( int requireLevel , int learnedPoints )
{
	return requireLevel + SKILL_LEVELS_PER_POINT*learnedPoints;
}
