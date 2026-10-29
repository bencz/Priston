#pragma once

// A spell's damage: base plus a share of the caster's level, Spirit and weapon damage.
struct SPELL_DAMAGE
{
	short	Base[2];				// min, max
	short	LevelPercent;			// % of the character level, added to both
	short	SpiritDivisor[2];		// Spirit / divisor (0: none)
	short	WeaponMultiplier[2];	// weapon min / max damage times this
};
