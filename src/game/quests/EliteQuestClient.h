#pragma once

#include "game/quests/EliteQuest.h"

// Client side of the elite skill-point quests (game/quests/EliteQuest.h): mirrors the server's progress and drives the
// NPC dialogs; every step is a request the server decides.
void EliteQuestRestore( const Priston::EliteQuest::Progress &saved , DWORD elementaryLog );
void EliteQuestStore( Priston::EliteQuest::Progress *record );
// The dialog of a quest NPC (class key *gyegeup); false when this NPC has nothing to say.
bool EliteQuestAtNpc( int npcClass );
void EliteQuestHelpClosed();
void EliteQuestConfirmed( int messageKind );
// Right-click on an inventory item: true when it is the running quest's item to use here.
bool EliteQuestUseItem( DWORD code );
void EliteQuestReceive( const void *packet , int size );
// Adds the running and the completed quests to the quest log. Rows start at ELITE_QUEST_BOARD_ROW of mgQuestName.
void EliteQuestBoard();
constexpr int ELITE_QUEST_BOARD_ROW = 40;
