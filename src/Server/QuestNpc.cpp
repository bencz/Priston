#include <windows.h>
#include <stdio.h>

#include "platform/Types.h"
#include "network/transport/smwsock.h"
#include "platform/Platform.h"
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/world/StageObjects.h"
#include "core/GameMath.h"
#include "game/actors/character.h"
#include "app/config/fileread.h"
#include "app/playmain.h"
#include "game/world/field.h"
#include "app/sinLinkHeader.h"

#include "Server/onserver.h"
#include "Server/QuestNpc.h"

#include <cstdint>

namespace
{
// How close the player stands to the NPC a step happens at (world units).
constexpr int NPC_TALK_DISTANCE = 300;

template<class Match>
bool IsNearNpc( const rsPLAYINFO *lpPlayInfo , Match match )
{
	for( int cnt=rsMonsterSlots->Next(0);cnt<AUTOPLAYER_MAX;cnt=rsMonsterSlots->Next(cnt+1) ) {
		const smCHAR &npc = chrAutoPlayer[cnt];
		if ( !npc.Flag || npc.smCharInfo.State!=smCHAR_STATE_NPC || !match( npc ) ) continue;
		if ( rsQuestIsWithinTalkDistance( npc , lpPlayInfo ) ) return true;
	}
	return false;
}
} // namespace

bool rsQuestIsWithinTalkDistance( const smCHAR &npc , const rsPLAYINFO *lpPlayInfo )
{
	const std::int64_t x = (npc.pX-lpPlayInfo->Position.x)>>FLOATNS;
	const std::int64_t z = (npc.pZ-lpPlayInfo->Position.z)>>FLOATNS;
	return x*x+z*z<=static_cast<std::int64_t>( NPC_TALK_DISTANCE )*NPC_TALK_DISTANCE;
}

bool rsQuestIsNearNpcClass( const rsPLAYINFO *lpPlayInfo , int npcClass )
{
	return IsNearNpc( lpPlayInfo , [npcClass]( const smCHAR &npc ) { return npc.smCharInfo.wPlayClass[0]==npcClass; } );
}

bool rsQuestIsAtSkillMaster( const rsPLAYINFO *lpPlayInfo )
{
	return IsNearNpc( lpPlayInfo , []( const smCHAR &npc ) { return npc.smMonsterInfo.SkillMaster!=0; } );
}

bool rsQuestHasInventoryItem( const rsPLAYINFO *lpPlayInfo , DWORD code )
{
	for ( int cnt=0;cnt<INVEN_ITEM_INFO_MAX;cnt++ )
		if ( lpPlayInfo->InvenItemInfo[cnt].dwCode==code ) return true;
	return false;
}

void rsQuestTakeInventoryItems( rsPLAYINFO *lpPlayInfo , DWORD code )
{
	for ( int cnt=0;cnt<INVEN_ITEM_INFO_MAX;cnt++ )
		if ( lpPlayInfo->InvenItemInfo[cnt].dwCode==code ) lpPlayInfo->InvenItemInfo[cnt].dwCode = 0;
}
