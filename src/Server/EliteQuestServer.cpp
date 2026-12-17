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
#include "game/actors/progression/Experience.h"
#include "game/world/playsub.h"

#include "Server/onserver.h"
#include "Server/EliteQuestServer.h"
#include "Server/NextDeadline.h"
#include "Server/QuestNpc.h"

#include <cstdint>
#include <cstring>

using namespace Priston::EliteQuest;

namespace
{
// The earliest time limit of a running quest; rsEliteQuestUpdate scans the players only once it is due.
Priston::NextDeadline NextExpiry;

void SetDeadline( Session &session , DWORD deadline )
{
	session.Deadline = deadline;
	NextExpiry.Add( deadline );
}

int SecondsUntil( DWORD deadline )
{
	const std::int32_t left = static_cast<std::int32_t>( deadline-dwPlayServTime );
	return left>0 ? (left+999)/1000 : 0;
}

bool IsTimed( const Session &session )
{
	const Quest *quest = FindQuest( session.Quest.Quest );
	return quest && quest->Seconds && session.Quest.State==STATE_ACTIVE;
}

Progress CurrentProgress( const Session &session )
{
	Progress progress = session.Quest;
	progress.SecondsLeft = IsTimed( session ) ? SecondsUntil( session.Deadline ) : 0;
	return progress;
}

void Reply( rsPLAYINFO *lpPlayInfo , int event , int questId , std::int64_t exp = 0 )
{
	if ( !lpPlayInfo->lpsmSock ) return;

	const Session &session = lpPlayInfo->spEliteQuest;
	TRANS_ELITE_QUEST reply{};
	reply.size = sizeof( reply );
	reply.code = smTRANSCODE_ELITE_QUEST_STATE;
	reply.Message = event;
	reply.Quest = questId;
	reply.Current = CurrentProgress( session );
	reply.Log = session.Log;
	reply.Exp = exp;
	lpPlayInfo->lpsmSock->Send2( reinterpret_cast<char *>( &reply ) , reply.size , TRUE );
}

void TakeReportItems( rsPLAYINFO *lpPlayInfo , const Quest &quest )
{
	for ( const DWORD item : quest.ReportItems )
		if ( item ) rsQuestTakeInventoryItems( lpPlayInfo , item );
}

void ObjectiveProgressed( rsPLAYINFO *lpPlayInfo , const Quest &quest , int event )
{
	Session &session = lpPlayInfo->spEliteQuest;
	if ( ObjectiveMet( quest , session.Quest ) ) {
		session.Quest.State = STATE_DONE;
		session.Deadline = 0;
		if ( quest.ObjectiveItem ) rsPutItem( lpPlayInfo , quest.ObjectiveItem );
		event = EVENT_OBJECTIVE_DONE;
	}
	Reply( lpPlayInfo , event , quest.Id );
}

int Accept( rsPLAYINFO *lpPlayInfo , int questId )
{
	Session &session = lpPlayInfo->spEliteQuest;
	const Quest *quest = FindQuest( questId );
	if ( !quest || !CanAccept( *quest , lpPlayInfo->smCharInfo.Level , session.Log , session.Quest ) ||
		!rsQuestIsNearNpcClass( lpPlayInfo , quest->GiverNpc ) )
		return EVENT_REFUSED;

	session.Quest = Progress{};
	session.Quest.Quest = quest->Id;
	session.Quest.State = quest->Kind==OBJECTIVE_DELIVER ? STATE_DONE : STATE_ACTIVE;
	SetDeadline( session , quest->Seconds ? dwPlayServTime+quest->Seconds*1000 : 0 );
	if ( quest->AcceptItem ) rsPutItem( lpPlayInfo , quest->AcceptItem );
	return EVENT_ACCEPTED;
}

int Report( rsPLAYINFO *lpPlayInfo , int questId , std::int64_t *exp )
{
	Session &session = lpPlayInfo->spEliteQuest;
	const Quest *quest = FindQuest( questId );
	if ( !quest || session.Quest.Quest!=questId || session.Quest.State!=STATE_DONE ||
		!rsQuestIsNearNpcClass( lpPlayInfo , quest->ReporterNpc ) )
		return EVENT_REFUSED;

	TakeReportItems( lpPlayInfo , *quest );
	if ( quest->RewardItem ) rsPutItem( lpPlayInfo , quest->RewardItem );
	if ( quest->StatePoints ) session.StatePointBonus = true;
	const auto experience = static_cast<std::int64_t>(
		Priston::Experience::Percent( GetLevelExperience( CHAIN_LEVEL[quest->Chain] ) , quest->ExpPercent ) );
	if ( experience ) {
		lpPlayInfo->spEXP_Out += experience;
		*exp = experience;
	}
	session.Log |= CompletedBit( questId );
	session.Quest = Progress{};
	session.Deadline = 0;
	Utils_Log( LOG_DEBUG , "Elite quest: %s (%s) completed quest 0x%x" , lpPlayInfo->szName , lpPlayInfo->szID , questId );
	return EVENT_REPORTED;
}

int UseItem( rsPLAYINFO *lpPlayInfo , int questId )
{
	Session &session = lpPlayInfo->spEliteQuest;
	const Quest *quest = FindQuest( questId );
	if ( !quest || session.Quest.Quest!=questId || session.Quest.State!=STATE_ACTIVE ||
		(quest->Kind!=OBJECTIVE_USE && quest->Kind!=OBJECTIVE_USE_AND_KILL) || (session.Quest.Flags&FLAG_ITEM_USED) ||
		!rsQuestHasInventoryItem( lpPlayInfo , quest->AcceptItem ) ||
		!InsideUseArea( *quest , lpPlayInfo->Position.Area , lpPlayInfo->Position.x>>FLOATNS , lpPlayInfo->Position.z>>FLOATNS ) )
		return EVENT_REFUSED;

	session.Quest.Flags |= FLAG_ITEM_USED;
	return EVENT_ITEM_USED;
}

} // namespace

void rsEliteQuestReset( rsPLAYINFO *lpPlayInfo )
{
	lpPlayInfo->spEliteQuest = Session{};
}

void rsEliteQuestBegin( rsPLAYINFO *lpPlayInfo , const Progress *saved , DWORD elementaryLog , DWORD levelLog )
{
	rsEliteQuestReset( lpPlayInfo );
	Session &session = lpPlayInfo->spEliteQuest;
	session.Loaded = true;
	session.Log = elementaryLog&QUEST_LOG_MASK;
	session.StatePointBonus = (levelLog&STATE_POINT_QUEST_BIT)!=0;
	if ( !saved ) return;

	session.Quest = Restore( *saved , session.Log );
	if ( IsTimed( session ) ) SetDeadline( session , dwPlayServTime+session.Quest.SecondsLeft*1000 );
	session.Quest.SecondsLeft = 0;
}

void rsEliteQuestSave( const rsPLAYINFO *lpPlayInfo , Progress *record , DWORD *elementaryLog , DWORD *levelLog )
{
	const Session &session = lpPlayInfo->spEliteQuest;
	if ( !session.Loaded ) {
		*record = Progress{};
		*elementaryLog &= ~QUEST_LOG_MASK;
		*levelLog &= ~STATE_POINT_QUEST_BIT;
		return;
	}
	*record = CurrentProgress( session );
	*elementaryLog = (*elementaryLog&~QUEST_LOG_MASK) | session.Log;
	*levelLog = (*levelLog&~STATE_POINT_QUEST_BIT) | (session.StatePointBonus ? STATE_POINT_QUEST_BIT : 0);
}

void rsEliteQuestRequest( rsPLAYINFO *lpPlayInfo , const void *packet , int size )
{
	if ( size<static_cast<int>( sizeof( TRANS_ELITE_QUEST ) ) ) return;
	if ( !lpPlayInfo->spEliteQuest.Loaded || !lpPlayInfo->lpsmSock ) return;

	TRANS_ELITE_QUEST request;
	memcpy( &request , packet , sizeof( request ) );

	std::int64_t exp = 0;
	int event = EVENT_REFUSED;
	switch ( request.Message ) {
		case ACTION_ACCEPT:		event = Accept( lpPlayInfo , request.Quest ); break;
		case ACTION_REPORT:		event = Report( lpPlayInfo , request.Quest , &exp ); break;
		case ACTION_USE_ITEM:	event = UseItem( lpPlayInfo , request.Quest ); break;
	}
	const Quest *quest = FindQuest( request.Quest );
	if ( event==EVENT_ITEM_USED && quest ) ObjectiveProgressed( lpPlayInfo , *quest , EVENT_ITEM_USED );
	else Reply( lpPlayInfo , event , request.Quest , exp );
}

void rsEliteQuestMonsterKilled( rsPLAYINFO *lpPlayInfo , const smCHAR *lpMonster )
{
	Session &session = lpPlayInfo->spEliteQuest;
	const Quest *quest = FindQuest( session.Quest.Quest );
	const int monsterCode = lpMonster->smMonsterInfo.ClassCode;
	if ( !session.Loaded || !quest || !CountsKill( *quest , session.Quest , monsterCode , lpPlayInfo->Position.Area ) ) return;
	if ( IsTimed( session ) && !SecondsUntil( session.Deadline ) ) return;

	int event = EVENT_KILL;
	switch ( quest->Kind ) {
		case OBJECTIVE_KILL:
			session.Quest.Kills++;
			break;
		case OBJECTIVE_DROP:
			if ( rand()%1000>=DROP_PER_MILLE ) return;
			session.Quest.Kills++;
			break;
		case OBJECTIVE_CRYSTALS: {
			if ( rand()%1000>=DROP_PER_MILLE ) return;
			const int crystal = MissingCrystal( *quest , session.Quest , monsterCode );
			session.Quest.Flags |= 1<<crystal;
			rsPutItem( lpPlayInfo , quest->CrystalItems[crystal] );
			event = EVENT_CRYSTAL;
			break;
		}
		case OBJECTIVE_USE_AND_KILL:
			session.Quest.Flags |= FLAG_KILLED;
			break;
	}
	ObjectiveProgressed( lpPlayInfo , *quest , event );
}

void rsEliteQuestUpdate()
{
	if ( !NextExpiry.Due( dwPlayServTime ) ) return;
	NextExpiry.Reset();
	for( int cnt=rsPlayerSlots->Next(0);cnt<CONNECTMAX;cnt=rsPlayerSlots->Next(cnt+1) ) {
		rsPLAYINFO *lpPlayInfo = &rsPlayInfo[cnt];
		Session &session = lpPlayInfo->spEliteQuest;
		if ( !lpPlayInfo->lpsmSock || !session.Loaded || !IsTimed( session ) ) continue;
		if ( SecondsUntil( session.Deadline ) ) {
			NextExpiry.Add( session.Deadline );
			continue;
		}
		const int questId = session.Quest.Quest;
		session.Quest = Progress{};
		session.Deadline = 0;
		Reply( lpPlayInfo , EVENT_EXPIRED , questId );
	}
}

void rsEliteQuestDisconnect( rsPLAYINFO *lpPlayInfo )
{
	rsEliteQuestReset( lpPlayInfo );
}
