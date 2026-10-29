#pragma once

#include "game/quests/ChangeJob5Quest.h"

// Client side of the tier-5 job change quest: mirrors the progress the server sends and drives the dialogs of the
// skill master and Elder Hosean. Every step is a request; the server's reply decides it.

// Record load and save (the server overwrites the saved copy with its own).
void ChangeJob5QuestRestore( const Priston::ChangeJob5Quest::Progress &saved );
void ChangeJob5QuestStore( Priston::ChangeJob5Quest::Progress *record );
const Priston::ChangeJob5Quest::Progress &ChangeJob5QuestProgress();

// The skill window offers the test (its rank-up button) to a level-80 tier-4 character with every skill learned.
bool ChangeJob5QuestCanOffer();
// The rank-up button was pressed: the master explains the test and asks to start it.
void ChangeJob5QuestOffer();
// The skill master was opened: returns true when the quest's step replaces the skill window.
bool ChangeJob5QuestAtSkillMaster();
// Elder Hosean was clicked (NPC class HOSEAN_NPC_CLASS).
void ChangeJob5QuestAtHosean();
// A help box of kind SIN_HELP_KIND_CHANGEJOB5 was closed.
void ChangeJob5QuestHelpClosed();
// Yes in the MESSAGE_CHANGE_JOB5 (start) or MESSAGE_CHANGE_JOB5_2 (rank up) box.
void ChangeJob5QuestConfirmed( int messageKind );
// The player died. Returns true when the death ends the Hestian fight, which costs no experience.
bool ChangeJob5QuestDiedInArena();
// smTRANSCODE_CHANGEJOB5_QUEST_STATE.
void ChangeJob5QuestReceive( const void *packet , int size );
// Adds the quest to the quest log (SetQuestBoard). Its rows in mgQuestName start at CHANGEJOB5_BOARD_ROW (hunts 1-3,
// Hosean, the fight, the gem); [1] and [3] of the first row are the finished entry.
constexpr int CHANGEJOB5_BOARD_ROW = 34;
void ChangeJob5QuestBoard();
