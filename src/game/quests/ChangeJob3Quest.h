#pragma once

#include "game/items/ItemConstants.h"
#include "network/protocol/smPacket.h"

// Per-class rules of the tier-3 job change quest (SIN_QUEST_CODE_CHANGEJOB3), from the ePT client.
namespace Priston::ChangeJob3Quest
{
// The quest weapon's family decides how kills count and which quest texts are shown.
enum Group : int
{
	GROUP_MELEE = 0,			// counts kills of the named monster
	GROUP_RANGED = 1,			// counts kills of the named monster
	GROUP_MAGIC = 2,			// counts kills in the named field
};

inline Group GroupOfJob( int jobCode )
{
	switch ( jobCode ) {
	case JOBCODE_ARCHER:
	case JOBCODE_ATALANTA:
		return GROUP_RANGED;
	case JOBCODE_MAGICIAN:
	case JOBCODE_PRIESTESS:
	case JOBCODE_SHAMAN:
		return GROUP_MAGIC;
	default:
		return GROUP_MELEE;
	}
}

// Quest weapon crafted from three QT106 at the 2 -> 3 job change; 0 for no class.
inline DWORD Weapon( int jobCode )
{
	switch ( jobCode ) {
	case JOBCODE_FIGHTER:		return sinWA1|sin08;
	case JOBCODE_MECHANICIAN:	return sinWC1|sin08;
	case JOBCODE_ARCHER:		return sinWS1|sin10;
	case JOBCODE_PIKEMAN:		return sinWP1|sin09;
	case JOBCODE_ATALANTA:		return sinWT1|sin09;
	case JOBCODE_KNIGHT:		return sinWS2|sin10;
	case JOBCODE_MAGICIAN:
	case JOBCODE_PRIESTESS:		return sinWM1|sin09;
	case JOBCODE_ASSASSIN:		return sinWD1|sin09;
	case JOBCODE_SHAMAN:		return sinWN1|sin09;
	case JOBCODE_MARTIALARTIST:	return sinWV1|sin09;
	default:					return 0;
	}
}

// Index of the quest weapon's name in Quest3ItemName; -1 for no class.
inline int WeaponNameIndex( int jobCode )
{
	if ( jobCode>=JOBCODE_FIGHTER && jobCode<=JOBCODE_MAGICIAN ) return jobCode-1;
	if ( jobCode==JOBCODE_PRIESTESS ) return JOBCODE_MAGICIAN-1;
	if ( jobCode>=JOBCODE_ASSASSIN && jobCode<=JOBCODE_MARTIALARTIST ) return jobCode-2;
	return -1;
}

// Ring given with the 1 -> 2 job change; the Assassin gets the casters' ring in the ePT client.
inline DWORD Ring( int jobCode )
{
	switch ( jobCode ) {
	case JOBCODE_MAGICIAN:
	case JOBCODE_PRIESTESS:
	case JOBCODE_ASSASSIN:
		return sinOR2|sin02;
	case JOBCODE_ARCHER:
	case JOBCODE_ATALANTA:
		return sinOR2|sin04;
	default:
		return sinOR2|sin03;
	}
}
}
