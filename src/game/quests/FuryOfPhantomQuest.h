#pragma once

#include "game/items/ItemConstants.h"
#include "platform/Types.h"

// Level-100 quest "Fury of Phantom" (HAQUEST_CODE_FURYOFPHANTOM): the legendary weapon the player picks at the end.
namespace Priston::FuryOfPhantomQuest
{
constexpr int CHOICES = 11;

// Weapon of choice 1..CHOICES, in the order of the reward list (v3215 server); 0 for any other choice.
inline DWORD Weapon( int choice )
{
	static const DWORD weapons[CHOICES] = {
		sinWA1|sin20, sinWC1|sin20, sinWH1|sin21, sinWP1|sin21, sinWS1|sin22, sinWS2|sin23,
		sinWT1|sin21, sinWM1|sin21, sinWD1|sin21, sinWN1|sin21, sinWV1|sin21,
	};
	return choice>=1 && choice<=CHOICES ? weapons[choice-1] : 0;
}
}
