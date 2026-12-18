#include "core/text/BoundedText.h"
#include <cstdio>
#include "app/sinLinkHeader.h"
#include "game/world/field.h"
#include "game/quests/EliteQuestClient.h"
#include "game/quests/ChangeJob5QuestClient.h"
#include "Server/onserver.h"
#include "presentation/ui/text/TextMessage.h"

#include <cstring>

using namespace Priston::EliteQuest;

namespace
{
constexpr int TIMER_FRAMES_PER_SECOND = 70;
constexpr int CHAIN_FIRST_ID[CHAIN_COUNT] = { 0x100 , 0x106 , 0x10e };

enum Text { TEXT_START , TEXT_PATH , TEXT_END };

// What closing the quest's help box does.
enum OnClose { CLOSE_NOTHING , CLOSE_ASK_ACCEPT , CLOSE_REPORT };

Progress Mirror{};
int PendingClose = CLOSE_NOTHING;
int PendingQuest = 0;
char HelpFile[64];

int BoardRow( int id )
{
	return ELITE_QUEST_BOARD_ROW+QuestIndex( id );
}

char *Title( int id )
{
	return mgQuestName[BoardRow( id )][0];
}

void ShowText( const Quest &quest , int text , int onClose )
{
	static const char *const suffix[] = { "Start" , "Path" , "End" };
	std::snprintf( HelpFile , Priston::Text::Capacity(HelpFile), "image\\Sinimage\\Quest\\%dLVQuest_%d_%s.sin" , CHAIN_LEVEL[quest.Chain] ,
		quest.Id-CHAIN_FIRST_ID[quest.Chain]+1 , suffix[text] );
	if ( cSinHelp.sinShowHelp( SIN_HELP_KIND_ELITEQUEST , QuestMessageBoxPosi2.x , QuestMessageBoxPosi2.y ,
		QuestMessageBoxSize2.x , QuestMessageBoxSize2.y , RGBA_MAKE( 0 , 15 , 128 , 125 ) , HelpFile ) ) {
		PendingClose = onClose;
		PendingQuest = quest.Id;
	}
}

void Send( int action , int questId )
{
	if ( !smWsockDataServer ) return;
	TRANS_ELITE_QUEST request{};
	request.size = sizeof( request );
	request.code = smTRANSCODE_ELITE_QUEST;
	request.Message = action;
	request.Quest = questId;
	smWsockDataServer->Send2( reinterpret_cast<char *>( &request ) , request.size , TRUE );
}

DWORD Log()
{
	return haElementaryQuestLog&QUEST_LOG_MASK;
}

// The time limit icon follows the server's clock.
void SyncTimer()
{
	if ( cSkill.SearchContiueSkill( CHANGE_ELEMENTARY_QUEST ) ) cSkill.CancelContinueSkill( CHANGE_ELEMENTARY_QUEST );
	const Quest *quest = FindQuest( Mirror.Quest );
	if ( !quest || !quest->Seconds || Mirror.State!=STATE_ACTIVE || Mirror.SecondsLeft<=0 ) return;
	sinStartQuestTimer( CHANGE_ELEMENTARY_QUEST , quest->Seconds , ( quest->Seconds-Mirror.SecondsLeft )*TIMER_FRAMES_PER_SECOND );
}

// One quest of this kind at a time, and none while the Fury of Phantom or the tier-5 test runs (the original's rule).
bool OtherQuestRunning()
{
	return chaQuest.sHaQuest100LV.CODE!=0 || ChangeJob5QuestProgress().State!=0;
}

char *ShowProgress( const Quest &quest )
{
	static char text[128];
	int done = Mirror.Kills;
	if ( quest.Kind==OBJECTIVE_CRYSTALS ) {
		done = 0;
		for ( int bit=0;bit<MAX_MONSTERS;bit++ ) done += (Mirror.Flags>>bit)&1;
	}
	std::snprintf( text , Priston::Text::Capacity(text), sinEliteQuestProgress , Title( quest.Id ) , done , quest.Count );
	AddChatBuff( text , 9 );
	return text;
}

void TakeReportItems( const Quest &quest )
{
	for ( const DWORD item : quest.ReportItems )
		if ( item ) DeleteQuestItem( item );
}

void Reported( const Quest &quest , std::int64_t exp )
{
	char text[128];
	TakeReportItems( quest );
	if ( exp>0 ) AddExp( exp );
	if ( quest.ElitePoints || quest.StatePoints ) {
		CheckCharForm();
		if ( quest.ElitePoints ) {
			sinSkill.SkillPoint4 += quest.ElitePoints;
			std::snprintf( text , Priston::Text::Capacity(text), sinEliteQuestElitePoints , quest.ElitePoints );
			cMessageBox.ShowMessageEvent( text );
		}
		if ( quest.StatePoints ) {
			sinChar->StatePoint += quest.StatePoints;
			sinQuest_levelLog |= STATE_POINT_QUEST_BIT;
			std::snprintf( text , Priston::Text::Capacity(text), sinEliteQuestStatePoints , quest.StatePoints );
			cMessageBox.ShowMessageEvent( text );
		}
		ReformCharForm();
	}
	SaveGameData();
}
} // namespace

void EliteQuestRestore( const Progress &saved , DWORD elementaryLog )
{
	Mirror = Restore( saved , elementaryLog&QUEST_LOG_MASK );
	PendingClose = CLOSE_NOTHING;
	SyncTimer();
}

void EliteQuestStore( Progress *record )
{
	*record = Mirror;
}

bool EliteQuestAtNpc( int npcClass )
{
	if ( const Quest *quest = FindQuest( Mirror.Quest ) ) {
		if ( Mirror.State==STATE_DONE && quest->ReporterNpc==npcClass ) {
			ShowText( *quest , TEXT_END , CLOSE_REPORT );
			return true;
		}
		if ( quest->GiverNpc==npcClass || quest->ReporterNpc==npcClass ) {
			ShowText( *quest , TEXT_PATH , CLOSE_NOTHING );
			return true;
		}
		return false;
	}

	for ( int chain=0;chain<CHAIN_COUNT;chain++ ) {
		const Quest *next = NextQuest( chain , Log() );
		if ( !next || next->GiverNpc!=npcClass || !CanAccept( *next , sinChar->Level , Log() , Mirror ) ) continue;
		if ( OtherQuestRunning() ) {
			cMessageBox.ShowMessageEvent( sinEliteQuestOneAtATime );
			return true;
		}
		ShowText( *next , TEXT_START , CLOSE_ASK_ACCEPT );
		return true;
	}
	return false;
}

void EliteQuestHelpClosed()
{
	const int onClose = PendingClose;
	PendingClose = CLOSE_NOTHING;
	switch ( onClose ) {
		case CLOSE_ASK_ACCEPT:
			cMessageBox.ShowMessage3( MESSAGE_ELITE_QUEST , Title( PendingQuest ) );
			break;
		case CLOSE_REPORT:
			Send( ACTION_REPORT , PendingQuest );
			break;
	}
}

void EliteQuestConfirmed( int messageKind )
{
	if ( messageKind==MESSAGE_ELITE_QUEST && PendingQuest ) Send( ACTION_ACCEPT , PendingQuest );
}

bool EliteQuestUseItem( DWORD code )
{
	const Quest *quest = FindQuest( Mirror.Quest );
	if ( !quest || (quest->Kind!=OBJECTIVE_USE && quest->Kind!=OBJECTIVE_USE_AND_KILL) || quest->AcceptItem!=code ||
		Mirror.State!=STATE_ACTIVE || (Mirror.Flags&FLAG_ITEM_USED) )
		return false;
	Send( ACTION_USE_ITEM , quest->Id );
	return true;
}

void EliteQuestReceive( const void *packet , int size )
{
	if ( size<static_cast<int>( sizeof( TRANS_ELITE_QUEST ) ) ) return;
	TRANS_ELITE_QUEST reply;
	memcpy( &reply , packet , sizeof( reply ) );
	Mirror = reply.Current;
	haElementaryQuestLog = (haElementaryQuestLog&~QUEST_LOG_MASK) | (reply.Log&QUEST_LOG_MASK);

	const Quest *quest = FindQuest( reply.Quest );
	switch ( reply.Message ) {
		case EVENT_KILL:
		case EVENT_CRYSTAL:
			if ( quest ) ShowProgress( *quest );
			return;

		case EVENT_OBJECTIVE_DONE:
			if ( quest ) cMessageBox.ShowMessageEvent( ShowProgress( *quest ) );
			break;

		case EVENT_ITEM_USED:
			if ( lpCurPlayer->MotionInfo && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_ATTACK &&
				lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_SKILL )
				lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_EAT );
			break;

		case EVENT_EXPIRED:
			cMessageBox.ShowMessageEvent( sinEliteQuestExpired );
			sinPlaySound( SIN_SOUND_FAILD_MIXITEM );
			break;

		case EVENT_REPORTED:
			if ( quest ) Reported( *quest , reply.Exp );
			break;
	}
	SyncTimer();
	SetQuestBoard();
}

void EliteQuestBoard()
{
	if ( FindQuest( Mirror.Quest ) ) {
		const int row = BoardRow( Mirror.Quest );
		InterfaceParty.quest_Progress_Set( mgQuestName[row][0] , mgQuestName[row][2] );
	}
	for ( int index=0;index<QUEST_COUNT;index++ ) {
		const int id = QuestAt( index ).Id;
		if ( !IsCompleted( Log() , id ) ) continue;
		InterfaceParty.quest_End_Set( mgQuestName[BoardRow( id )][1] , mgQuestName[BoardRow( id )][3] );
	}
}
