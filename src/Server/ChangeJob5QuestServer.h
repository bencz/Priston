#pragma once

#include "game/quests/ChangeJob5Quest.h"

class rsPLAYINFO;
class smCHAR;

// Server authority over the tier-5 job change quest (game/quests/ChangeJob5Quest.h). The progress lives on the
// connection that loaded the character record; that connection's saves write it back.

// Record load (saved progress) or new character (nullptr).
void rsChangeJob5QuestBegin( rsPLAYINFO *lpPlayInfo , const Priston::ChangeJob5Quest::Progress *saved );
// A connection slot is (re)initialised.
void rsChangeJob5QuestReset( rsPLAYINFO *lpPlayInfo );
// Overwrites the progress of a save the client sent with the server's.
void rsChangeJob5QuestSave( rsPLAYINFO *lpPlayInfo , Priston::ChangeJob5Quest::Progress *record );
// smTRANSCODE_CHANGEJOB5_QUEST.
void rsChangeJob5QuestRequest( rsPLAYINFO *lpPlayInfo , const void *packet , int size );
// The player killed a monster (credited the kill experience).
void rsChangeJob5QuestMonsterKilled( rsPLAYINFO *lpPlayInfo , const smCHAR *lpMonster );
// Hestian lost her last life point.
void rsChangeJob5QuestHestianDefeated( smCHAR *lpHestian );
// Hunt and fight time limits, and a fighter who left the arena. Called every server frame.
void rsChangeJob5QuestUpdate();
// The player's connection closes.
void rsChangeJob5QuestDisconnect( rsPLAYINFO *lpPlayInfo );
