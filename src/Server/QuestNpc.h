#pragma once

#include "platform/Types.h"

class rsPLAYINFO;
class smCHAR;

// Server checks shared by the server-owned quests.
bool rsQuestIsWithinTalkDistance( const smCHAR &npc , const rsPLAYINFO *lpPlayInfo );
// The player stands at a placed NPC whose class key (*gyegeup, wPlayClass[0]) is npcClass.
bool rsQuestIsNearNpcClass( const rsPLAYINFO *lpPlayInfo , int npcClass );
// The player stands at a skill master.
bool rsQuestIsAtSkillMaster( const rsPLAYINFO *lpPlayInfo );
bool rsQuestHasInventoryItem( const rsPLAYINFO *lpPlayInfo , DWORD code );
// The progress proves each step; the tokens follow it. The client deletes the same items when it receives the reply,
// and a copy it keeps fails the logout item check.
void rsQuestTakeInventoryItems( rsPLAYINFO *lpPlayInfo , DWORD code );
