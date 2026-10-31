#pragma once

#include "game/quests/EliteQuest.h"

class rsPLAYINFO;
class smCHAR;

// Server authority over the elite skill-point quests (game/quests/EliteQuest.h). The progress and the completed bits
// live on the connection that loaded the character record; the saves of that connection write them back.
void rsEliteQuestReset( rsPLAYINFO *lpPlayInfo );
// The record was loaded: progress and both quest logs as saved (nullptr values for a new character).
void rsEliteQuestBegin( rsPLAYINFO *lpPlayInfo , const Priston::EliteQuest::Progress *saved , DWORD elementaryLog ,
	DWORD levelLog );
// Writes the server's progress, completed bits and state-point bit over the client's save.
void rsEliteQuestSave( const rsPLAYINFO *lpPlayInfo , Priston::EliteQuest::Progress *record , DWORD *elementaryLog ,
	DWORD *levelLog );
void rsEliteQuestRequest( rsPLAYINFO *lpPlayInfo , const void *packet , int size );
void rsEliteQuestMonsterKilled( rsPLAYINFO *lpPlayInfo , const smCHAR *lpMonster );
void rsEliteQuestUpdate();
void rsEliteQuestDisconnect( rsPLAYINFO *lpPlayInfo );
