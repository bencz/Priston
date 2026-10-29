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
#include "core/diagnostics/GameLog.h"
#include "persistence/characters/record.h"

#include "Server/onserver.h"
#include "Server/ChangeJob5QuestServer.h"

#include <cstdint>
#include <cstring>

using namespace Priston::ChangeJob5Quest;

namespace
{
// How close the player stands to the NPC a step happens at (world units).
constexpr int NPC_TALK_DISTANCE = 300;
constexpr DWORD HUNT_MILLISECONDS = HUNT_SECONDS*1000;
constexpr DWORD FIGHT_MILLISECONDS = FIGHT_SECONDS*1000;

// One fighter in the arena at a time (the original server's rule).
rsPLAYINFO *ArenaFighter = nullptr;
DWORD ArenaFighterSerial = 0;

int SecondsUntil( DWORD deadline )
{
	const std::int32_t left = static_cast<std::int32_t>( deadline-dwPlayServTime );
	return left>0 ? (left+999)/1000 : 0;
}

Progress CurrentProgress( const Session &quest )
{
	Progress progress = quest.Quest;
	progress.SecondsLeft = IsHunting( progress.State ) || progress.State==STATE_FIGHTING ? SecondsUntil( quest.Deadline ) : 0;
	return progress;
}

void Reply( rsPLAYINFO *lpPlayInfo , int event )
{
	if ( !lpPlayInfo->lpsmSock ) return;

	TRANS_CHANGEJOB5_QUEST reply{};
	reply.size = sizeof( reply );
	reply.code = smTRANSCODE_CHANGEJOB5_QUEST_STATE;
	reply.Message = event;
	reply.Quest = CurrentProgress( lpPlayInfo->spChangeJob5Quest );
	lpPlayInfo->lpsmSock->Send2( reinterpret_cast<char *>( &reply ) , reply.size , TRUE );
}

bool IsWithinTalkDistance( const smCHAR &npc , const rsPLAYINFO *lpPlayInfo )
{
	const std::int64_t x = (npc.pX-lpPlayInfo->Position.x)>>FLOATNS;
	const std::int64_t z = (npc.pZ-lpPlayInfo->Position.z)>>FLOATNS;
	return x*x+z*z<=static_cast<std::int64_t>( NPC_TALK_DISTANCE )*NPC_TALK_DISTANCE;
}

template<class Match>
bool IsNearNpc( const rsPLAYINFO *lpPlayInfo , Match match )
{
	for ( int cnt=0;cnt<AUTOPLAYER_MAX;cnt++ ) {
		const smCHAR &npc = chrAutoPlayer[cnt];
		if ( !npc.Flag || npc.smCharInfo.State!=smCHAR_STATE_NPC || !match( npc ) ) continue;
		if ( IsWithinTalkDistance( npc , lpPlayInfo ) ) return true;
	}
	return false;
}

bool IsAtSkillMaster( const rsPLAYINFO *lpPlayInfo )
{
	return IsNearNpc( lpPlayInfo , []( const smCHAR &npc ) { return npc.smMonsterInfo.SkillMaster!=0; } );
}

bool IsAtHosean( const rsPLAYINFO *lpPlayInfo )
{
	return IsNearNpc( lpPlayInfo , []( const smCHAR &npc ) { return npc.smCharInfo.wPlayClass[0]==HOSEAN_NPC_CLASS; } );
}

// The progress proves each step; the tokens follow it. The client deletes the same items when it receives the reply,
// and a copy it keeps fails the logout item check.
void TakeInventoryItems( rsPLAYINFO *lpPlayInfo , DWORD code )
{
	for ( int cnt=0;cnt<INVEN_ITEM_INFO_MAX;cnt++ )
		if ( lpPlayInfo->InvenItemInfo[cnt].dwCode==code ) lpPlayInfo->InvenItemInfo[cnt].dwCode = 0;
}

bool IsArenaFighter( const rsPLAYINFO *lpPlayInfo )
{
	return ArenaFighter==lpPlayInfo && ArenaFighterSerial==lpPlayInfo->dwObjectSerial;
}

bool IsArenaBusy()
{
	if ( !ArenaFighter ) return false;
	if ( ArenaFighter->lpsmSock && ArenaFighter->dwObjectSerial==ArenaFighterSerial &&
		ArenaFighter->spChangeJob5Quest.Quest.State==STATE_FIGHTING ) return true;
	ArenaFighter = nullptr;
	ArenaFighterSerial = 0;
	return false;
}

void StartHunt( rsPLAYINFO *lpPlayInfo , int state )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	quest.Quest.State = state;
	quest.Quest.MonsterCode = HUNT_MONSTERS[HuntIndex( state )][rand()%HUNT_CHOICES];
	quest.Quest.Kills = 0;
	quest.Deadline = dwPlayServTime+HUNT_MILLISECONDS;
}

void ClearHunt( Session &quest )
{
	quest.Quest.MonsterCode = 0;
	quest.Quest.Kills = 0;
	quest.Deadline = 0;
}

// Hosean waits in the arena, seen only by the fighter (the arena shows each player only their linked characters).
bool OpenArenaHosean( rsPLAYINFO *lpPlayInfo )
{
	smTRNAS_PLAYERINFO npcInfo{};
	lstrcpy( npcInfo.smCharInfo.szModelName , "char\\npc\\hosean\\hosean.ini" );
	lstrcpy( npcInfo.smCharInfo.szModelName2 , "GameServer\\npc\\Hosean.npc" );
	npcInfo.x = QUEST_ARENA_NPC_POS_X;
	npcInfo.z = QUEST_ARENA_NPC_POS_Z;
	if ( !StageArea[QUEST_ARENA_FIELD].OpenNpc( &npcInfo ) ) return false;

	smCHAR *lpNpc = srFindCharFromSerial( npcInfo.dwObjectSerial );
	if ( !lpNpc ) return false;
	lpNpc->SetPosi( QUEST_ARENA_NPC_POS_X , 0 , QUEST_ARENA_NPC_POS_Z , 0 , 0 , 0 );
	lpNpc->lpLinkPlayInfo = lpPlayInfo;
	lpNpc->dwLinkObjectCode = lpPlayInfo->dwObjectSerial;
	lpPlayInfo->spChangeJob5Quest.ArenaNpcSerial = npcInfo.dwObjectSerial;
	return true;
}

// A won fight keeps Hestian: the win is reported from her own Main (smCHAR::Main), where closing her is not safe; she
// leaves through the normal death of a monster.
void EndFight( rsPLAYINFO *lpPlayInfo , int state )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	rsCloseQuestArenaMonsters( lpPlayInfo , state==STATE_WON ? quest.HestianSerial : 0 );
	quest.Quest.State = state;
	quest.Deadline = 0;
	quest.ArenaNpcSerial = 0;
	quest.HestianSerial = 0;
	quest.ArenaReached = false;
	if ( IsArenaFighter( lpPlayInfo ) ) {
		ArenaFighter = nullptr;
		ArenaFighterSerial = 0;
	}
}

void LoseFight( rsPLAYINFO *lpPlayInfo , int event )
{
	EndFight( lpPlayInfo , STATE_SEEK_HOSEAN );
	Reply( lpPlayInfo , event );
}

int Start( rsPLAYINFO *lpPlayInfo )
{
	if ( lpPlayInfo->spChangeJob5Quest.Quest.State!=STATE_NONE || !IsAtSkillMaster( lpPlayInfo ) ||
		!CanStart( lpPlayInfo->smCharInfo.Level , lpPlayInfo->smCharInfo.ChangeJob , lpPlayInfo->bSkillPoint ) )
		return EVENT_REFUSED;
	StartHunt( lpPlayInfo , STATE_HUNT1 );
	return EVENT_HUNT_STARTED;
}

int ReportHunt( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( !HuntComplete( quest.Quest ) || !SecondsUntil( quest.Deadline ) || !IsAtSkillMaster( lpPlayInfo ) )
		return EVENT_REFUSED;
	rsPutItem( lpPlayInfo , MOON_STONE );
	quest.Quest.State++;
	ClearHunt( quest );
	return EVENT_STONE_GIVEN;
}

int NextStep( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( !IsAtSkillMaster( lpPlayInfo ) ) return EVENT_REFUSED;
	if ( quest.Quest.State==STATE_HUNT3_DONE ) {
		quest.Quest.State = STATE_SEEK_HOSEAN;
		return EVENT_SENT_TO_HOSEAN;
	}
	if ( quest.Quest.State!=STATE_HUNT1_DONE && quest.Quest.State!=STATE_HUNT2_DONE ) return EVENT_REFUSED;
	StartHunt( lpPlayInfo , NextHuntState( quest.Quest.State ) );
	return EVENT_HUNT_STARTED;
}

int EnterArena( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( quest.Quest.State!=STATE_SEEK_HOSEAN || lpPlayInfo->smCharInfo.ChangeJob!=REQUIRED_CHANGE_JOB || !IsAtHosean( lpPlayInfo ) )
		return EVENT_REFUSED;
	if ( IsArenaBusy() ) return EVENT_ARENA_BUSY;

	rsCloseQuestArenaMonsters( lpPlayInfo );
	if ( !OpenArenaHosean( lpPlayInfo ) ) {
		Utils_Log( LOG_ERROR , "Tier-5 quest: Hosean could not be placed in the arena for %s" , lpPlayInfo->szName );
		return EVENT_REFUSED;
	}
	quest.Quest.State = STATE_FIGHTING;
	quest.Deadline = dwPlayServTime+FIGHT_MILLISECONDS;
	quest.HestianSerial = 0;
	quest.ArenaReached = false;
	ArenaFighter = lpPlayInfo;
	ArenaFighterSerial = lpPlayInfo->dwObjectSerial;
	return EVENT_ARENA_ENTERED;
}

int SummonHestian( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( quest.Quest.State!=STATE_FIGHTING || quest.HestianSerial || lpPlayInfo->Position.Area!=QUEST_ARENA_FIELD )
		return EVENT_REFUSED;
	const smCHAR *lpHosean = srFindCharFromSerial( quest.ArenaNpcSerial );
	if ( !lpHosean ) return EVENT_REFUSED;
	if ( !IsWithinTalkDistance( *lpHosean , lpPlayInfo ) ) return EVENT_REFUSED;

	// Opening the quest monster also removes the arena Hosean (both are linked to the fighter).
	smCHAR *lpHestian = OpenMonster_QuestArena( lpPlayInfo , SIN_QUEST_CODE_CHANGEJOB5 );
	if ( !lpHestian ) {
		Utils_Log( LOG_ERROR , "Tier-5 quest: Hestian (level %d) is missing from the monster list" , HESTIAN_LEVEL );
		EndFight( lpPlayInfo , STATE_SEEK_HOSEAN );
		return EVENT_LOST;
	}
	quest.ArenaNpcSerial = 0;
	quest.HestianSerial = lpHestian->dwObjectSerial;
	return EVENT_HESTIAN_SUMMONED;
}

int Retreat( rsPLAYINFO *lpPlayInfo )
{
	if ( lpPlayInfo->spChangeJob5Quest.Quest.State!=STATE_FIGHTING ) return EVENT_REFUSED;
	EndFight( lpPlayInfo , STATE_SEEK_HOSEAN );
	return EVENT_LOST;
}

int TakeGem( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( quest.Quest.State!=STATE_WON || !IsAtHosean( lpPlayInfo ) ) return EVENT_REFUSED;
	TakeInventoryItems( lpPlayInfo , MOON_STONE );
	rsPutItem( lpPlayInfo , GEM_OF_HESTIAN );
	quest.Quest.State = STATE_GEM;
	return EVENT_GEM_GIVEN;
}

int RankUp( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( quest.Quest.State!=STATE_GEM || lpPlayInfo->smCharInfo.ChangeJob!=REQUIRED_CHANGE_JOB ||
		lpPlayInfo->smCharInfo.Level<REQUIRED_LEVEL || !IsAtSkillMaster( lpPlayInfo ) )
		return EVENT_REFUSED;
	TakeInventoryItems( lpPlayInfo , GEM_OF_HESTIAN );
	quest.Quest = Progress{};
	lpPlayInfo->smCharInfo.ChangeJob = CHANGE_JOB_MAX;
	lpPlayInfo->spChangeJob_Granted = CHANGE_JOB_MAX;
	Utils_Log( LOG_DEBUG , "Tier-5 quest: %s (%s) reached the fifth job tier" , lpPlayInfo->szName , lpPlayInfo->szID );
	return EVENT_RANKED_UP;
}

void UpdatePlayer( rsPLAYINFO *lpPlayInfo )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( IsHunting( quest.Quest.State ) && !SecondsUntil( quest.Deadline ) ) {
		quest.Quest.State--;
		ClearHunt( quest );
		Reply( lpPlayInfo , EVENT_HUNT_EXPIRED );
		return;
	}
	if ( quest.Quest.State!=STATE_FIGHTING ) return;

	if ( lpPlayInfo->Position.Area==QUEST_ARENA_FIELD ) quest.ArenaReached = true;
	if ( !SecondsUntil( quest.Deadline ) ) LoseFight( lpPlayInfo , EVENT_FIGHT_EXPIRED );
	else if ( quest.ArenaReached && lpPlayInfo->Position.Area!=QUEST_ARENA_FIELD ) LoseFight( lpPlayInfo , EVENT_LOST );
}
} // namespace

void rsChangeJob5QuestReset( rsPLAYINFO *lpPlayInfo )
{
	if ( IsArenaFighter( lpPlayInfo ) ) {
		ArenaFighter = nullptr;
		ArenaFighterSerial = 0;
	}
	lpPlayInfo->spChangeJob5Quest = Session{};
}

void rsChangeJob5QuestBegin( rsPLAYINFO *lpPlayInfo , const Progress *saved )
{
	rsChangeJob5QuestReset( lpPlayInfo );
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	quest.Loaded = true;
	if ( !saved ) return;

	quest.Quest = Restore( *saved );
	if ( IsHunting( quest.Quest.State ) ) quest.Deadline = dwPlayServTime+quest.Quest.SecondsLeft*1000;
	quest.Quest.SecondsLeft = 0;
}

void rsChangeJob5QuestSave( rsPLAYINFO *lpPlayInfo , Progress *record )
{
	const Session &quest = lpPlayInfo->spChangeJob5Quest;
	*record = quest.Loaded ? CurrentProgress( quest ) : Progress{};
}

void rsChangeJob5QuestRequest( rsPLAYINFO *lpPlayInfo , const void *packet , int size )
{
	if ( size<static_cast<int>( sizeof( TRANS_CHANGEJOB5_QUEST ) ) ) return;
	if ( !lpPlayInfo->spChangeJob5Quest.Loaded || !lpPlayInfo->lpsmSock ) return;

	TRANS_CHANGEJOB5_QUEST request;
	memcpy( &request , packet , sizeof( request ) );

	int event = EVENT_REFUSED;
	switch ( request.Message ) {
		case ACTION_START:				event = Start( lpPlayInfo ); break;
		case ACTION_REPORT_HUNT:		event = ReportHunt( lpPlayInfo ); break;
		case ACTION_NEXT_STEP:			event = NextStep( lpPlayInfo ); break;
		case ACTION_ENTER_ARENA:		event = EnterArena( lpPlayInfo ); break;
		case ACTION_SUMMON_HESTIAN:		event = SummonHestian( lpPlayInfo ); break;
		case ACTION_RETREAT:			event = Retreat( lpPlayInfo ); break;
		case ACTION_TAKE_GEM:			event = TakeGem( lpPlayInfo ); break;
		case ACTION_RANK_UP:			event = RankUp( lpPlayInfo ); break;
	}
	Reply( lpPlayInfo , event );
}

void rsChangeJob5QuestMonsterKilled( rsPLAYINFO *lpPlayInfo , const smCHAR *lpMonster )
{
	Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( !quest.Loaded || !SecondsUntil( quest.Deadline ) || !CountsKill( quest.Quest , lpMonster->smMonsterInfo.ClassCode ) ) return;
	quest.Quest.Kills++;
	Reply( lpPlayInfo , HuntComplete( quest.Quest ) ? EVENT_HUNT_COMPLETE : EVENT_KILL );
}

void rsChangeJob5QuestHestianDefeated( smCHAR *lpHestian )
{
	rsPLAYINFO *lpPlayInfo = lpHestian->lpLinkPlayInfo;
	if ( !lpPlayInfo || lpPlayInfo->dwObjectSerial!=lpHestian->dwLinkObjectCode || !lpPlayInfo->lpsmSock ) return;
	const Session &quest = lpPlayInfo->spChangeJob5Quest;
	if ( quest.Quest.State!=STATE_FIGHTING || quest.HestianSerial!=lpHestian->dwObjectSerial ) return;

	EndFight( lpPlayInfo , STATE_WON );
	Reply( lpPlayInfo , EVENT_WON );
}

void rsChangeJob5QuestUpdate()
{
	for ( int cnt=0;cnt<CONNECTMAX;cnt++ ) {
		rsPLAYINFO *lpPlayInfo = &rsPlayInfo[cnt];
		if ( lpPlayInfo->lpsmSock && lpPlayInfo->spChangeJob5Quest.Loaded ) UpdatePlayer( lpPlayInfo );
	}
}

void rsChangeJob5QuestDisconnect( rsPLAYINFO *lpPlayInfo )
{
	if ( lpPlayInfo->spChangeJob5Quest.Quest.State==STATE_FIGHTING ) EndFight( lpPlayInfo , STATE_SEEK_HOSEAN );
	rsChangeJob5QuestReset( lpPlayInfo );
}
