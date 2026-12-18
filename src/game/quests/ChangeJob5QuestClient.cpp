#include "core/text/BoundedText.h"
#include <cstdio>
#include "app/sinLinkHeader.h"
#include "game/world/field.h"
#include "game/quests/ChangeJob5QuestClient.h"
#include "Server/onserver.h"
#include "presentation/ui/text/TextMessage.h"

#include <cstring>

using namespace Priston::ChangeJob5Quest;

namespace
{
constexpr int TIMER_FRAMES_PER_SECOND = 70;

enum HelpFile
{
	HELP_1_START, HELP_1_PASS, HELP_2_START, HELP_2_PASS, HELP_3_START, HELP_3_PASS, HELP_3_END,
	HELP_4_START, HELP_4_CHEER, HELP_5_START, HELP_5_END,
};

char *const HelpFiles[] = {
	"image\\Sinimage\\Quest\\ChangeJob5_1Start.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_1Pass.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_2Start.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_2Pass.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_3Start.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_3Pass.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_3End.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_4Start.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_4Cheer.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_5Start.sin",
	"image\\Sinimage\\Quest\\ChangeJob5_5End.sin",
};

// What closing the quest's help box does.
enum OnClose
{
	CLOSE_NOTHING, CLOSE_ASK_START, CLOSE_NEXT_STEP, CLOSE_ENTER_ARENA, CLOSE_SUMMON_HESTIAN, CLOSE_TAKE_GEM, CLOSE_ASK_RANK_UP,
};

Progress Mirror{};
int PendingClose = CLOSE_NOTHING;

void ShowHelp( int file , int onClose )
{
	if ( cSinHelp.sinShowHelp( SIN_HELP_KIND_CHANGEJOB5 , QuestMessageBoxPosi2.x , QuestMessageBoxPosi2.y ,
		QuestMessageBoxSize2.x , QuestMessageBoxSize2.y , RGBA_MAKE( 0 , 15 , 128 , 125 ) , HelpFiles[file] ) )
		PendingClose = onClose;
}

void Send( int action )
{
	if ( !smWsockDataServer ) return;
	TRANS_CHANGEJOB5_QUEST request{};
	request.size = sizeof( request );
	request.code = smTRANSCODE_CHANGEJOB5_QUEST;
	request.Message = action;
	smWsockDataServer->Send2( reinterpret_cast<char *>( &request ) , request.size , TRUE );
}

bool InArena()
{
	return lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->FieldCode==QUEST_ARENA_FIELD;
}

void WarpHome()
{
	WarpField2( IsMorionJob( sinChar->JOB_CODE ) ? START_FIELD_MORYON : START_FIELD_NUM );
}

char *HuntMonsterName()
{
	return sinGetMonsterName( Mirror.MonsterCode );
}

// The time limit icon follows the server's clock: hunts and the fight show their time left.
void SyncTimer()
{
	if ( cSkill.SearchContiueSkill( CHANGE_JOB5_QUEST ) ) cSkill.CancelContinueSkill( CHANGE_JOB5_QUEST );
	const int total = IsHunting( Mirror.State ) ? HUNT_SECONDS : Mirror.State==STATE_FIGHTING ? FIGHT_SECONDS : 0;
	if ( !total || Mirror.SecondsLeft<=0 ) return;
	sinStartQuestTimer( CHANGE_JOB5_QUEST , total , ( total-Mirror.SecondsLeft )*TIMER_FRAMES_PER_SECOND );
}

void AnnounceHunt( int count , char *name )
{
	char text[128];
	std::snprintf( text , Priston::Text::Capacity(text), sinLevelQusetDoc2 , count , name );
	cMessageBox.ShowMessageEvent( text );
}

// The master's box once the progress reached a finished hunt.
void ShowFinishedHunt()
{
	switch ( Mirror.State ) {
		case STATE_HUNT1_DONE:	ShowHelp( HELP_2_START , CLOSE_NEXT_STEP ); break;
		case STATE_HUNT2_DONE:	ShowHelp( HELP_3_START , CLOSE_NEXT_STEP ); break;
		case STATE_HUNT3_DONE:	ShowHelp( HELP_3_END , CLOSE_NEXT_STEP ); break;
	}
}

void RankUp()
{
	sinChar->ChangeJob = CHANGE_JOB_MAX;
	cSkill.OpenFlag = 1;
	cInterFace.CheckAllBox( SIN_SKILL );
	SkillMasterFlag = 1;
	sinJobList = GetJobDataCode( sinChar->JOB_CODE , sinChar->ChangeJob );
	Priston::Text::Copy( cInvenTory.JobName , sinJobList->szName2 );
	sinChar->wVersion[1] = 0;
	DeleteQuestItem( GEM_OF_HESTIAN );
	EndQuest_Code( SIN_QUEST_CODE_CHANGEJOB5 );
	cInvenTory.ReFormInvenItem();
	sinSkillPontInitButtonFlag = 1;
	SaveGameData();
	ChangeJobFace();
}
} // namespace

void ChangeJob5QuestRestore( const Progress &saved )
{
	Mirror = Restore( saved );
	PendingClose = CLOSE_NOTHING;
	SyncTimer();
}

void ChangeJob5QuestStore( Progress *record )
{
	*record = Mirror;
}

const Progress &ChangeJob5QuestProgress()
{
	return Mirror;
}

bool ChangeJob5QuestCanOffer()
{
	std::uint8_t points[SKILL_SLOT_COUNT]{};
	for ( int slot=1;slot<=SKILL_SLOT_COUNT;slot++ )
		points[slot-1] = static_cast<std::uint8_t>( sinSkill.UseSkill[slot].Point );
	return Mirror.State==STATE_NONE && CanStart( sinChar->Level , sinChar->ChangeJob , points );
}

void ChangeJob5QuestOffer()
{
	ShowHelp( HELP_1_START , CLOSE_ASK_START );
}

bool ChangeJob5QuestAtSkillMaster()
{
	switch ( Mirror.State ) {
		case STATE_HUNT1:
		case STATE_HUNT2:
		case STATE_HUNT3:
			if ( HuntComplete( Mirror ) ) Send( ACTION_REPORT_HUNT );
			else ShowHelp( HELP_1_PASS+2*HuntIndex( Mirror.State ) , CLOSE_NOTHING );
			return true;
		case STATE_HUNT1_DONE:
		case STATE_HUNT2_DONE:
		case STATE_HUNT3_DONE:
			ShowFinishedHunt();
			return true;
		case STATE_GEM:
			ShowHelp( HELP_5_END , CLOSE_ASK_RANK_UP );
			return true;
	}
	return false;
}

void ChangeJob5QuestAtHosean()
{
	switch ( Mirror.State ) {
		case STATE_SEEK_HOSEAN:	ShowHelp( HELP_4_START , CLOSE_ENTER_ARENA ); break;
		case STATE_FIGHTING:	ShowHelp( HELP_4_CHEER , CLOSE_SUMMON_HESTIAN ); break;
		case STATE_WON:			ShowHelp( HELP_5_START , CLOSE_TAKE_GEM ); break;
	}
}

void ChangeJob5QuestHelpClosed()
{
	const int onClose = PendingClose;
	PendingClose = CLOSE_NOTHING;
	switch ( onClose ) {
		case CLOSE_ASK_START:
			cMessageBox.ShowMessage3( MESSAGE_CHANGE_JOB5 , "" );
			break;
		case CLOSE_NEXT_STEP:
			Send( ACTION_NEXT_STEP );
			break;
		case CLOSE_ENTER_ARENA:
			// The player is moved at once, so an item held on the cursor stays out of the arena (as in tier 4).
			if ( !MouseItem.Flag ) Send( ACTION_ENTER_ARENA );
			break;
		case CLOSE_SUMMON_HESTIAN:
			Send( ACTION_SUMMON_HESTIAN );
			break;
		case CLOSE_TAKE_GEM:
			Send( ACTION_TAKE_GEM );
			break;
		case CLOSE_ASK_RANK_UP:
			sinJobList = GetJobDataCode( sinChar->JOB_CODE , CHANGE_JOB_MAX );
			cMessageBox.ShowMessage3( MESSAGE_CHANGE_JOB5_2 , sinJobList->szName2 );
			break;
	}
}

void ChangeJob5QuestConfirmed( int messageKind )
{
	if ( messageKind==MESSAGE_CHANGE_JOB5 ) Send( ACTION_START );
	else if ( messageKind==MESSAGE_CHANGE_JOB5_2 ) Send( ACTION_RANK_UP );
}

bool ChangeJob5QuestDiedInArena()
{
	if ( Mirror.State!=STATE_FIGHTING || !InArena() ) return false;
	Send( ACTION_RETREAT );
	return true;
}

void ChangeJob5QuestReceive( const void *packet , int size )
{
	if ( size<static_cast<int>( sizeof( TRANS_CHANGEJOB5_QUEST ) ) ) return;
	TRANS_CHANGEJOB5_QUEST reply;
	memcpy( &reply , packet , sizeof( reply ) );
	const int before = Mirror.State;
	Mirror = reply.Quest;

	char text[128];
	switch ( reply.Message ) {
		case EVENT_REFUSED:
			SyncTimer();
			break;

		case EVENT_HUNT_STARTED:
			SyncTimer();
			StartQuest_Code( SIN_QUEST_CODE_CHANGEJOB5 );
			AnnounceHunt( HUNT_KILLS , HuntMonsterName() );
			break;

		case EVENT_KILL:
		case EVENT_HUNT_COMPLETE:
			std::snprintf( text , Priston::Text::Capacity(text), sinLevelQusetDoc , HuntMonsterName() , Mirror.Kills );
			AddChatBuff( text , 9 );
			if ( reply.Message==EVENT_HUNT_COMPLETE ) {
				std::snprintf( text , Priston::Text::Capacity(text), sinLevelQusetDoc4 , HUNT_KILLS , HuntMonsterName() );
				cMessageBox.ShowMessageEvent( text );
			}
			return;

		case EVENT_HUNT_EXPIRED:
			SyncTimer();
			cMessageBox.ShowMessage( MESSAGE_CHANGEJOB4_FAIL );
			sinPlaySound( SIN_SOUND_FAILD_MIXITEM );
			break;

		case EVENT_STONE_GIVEN:
			SyncTimer();
			ShowFinishedHunt();
			break;

		case EVENT_ARENA_BUSY:
			cMessageBox.ShowMessageEvent( sinChangeJob5ArenaBusy );
			break;

		case EVENT_ARENA_ENTERED:
			SyncTimer();
			WarpField2( QUEST_ARENA_FIELD );
			AnnounceHunt( 1 , sinGetMonsterName( HESTIAN_MONSTER_CODE ) );
			break;

		case EVENT_WON:
			SyncTimer();
			CancelAttack();
			cMessageBox.ShowMessageEvent( sinChangeJob5Won );
			WarpHome();
			break;

		case EVENT_LOST:
		case EVENT_FIGHT_EXPIRED:
			SyncTimer();
			cMessageBox.ShowMessageEvent( sinChangeJob5Lost );
			if ( reply.Message==EVENT_FIGHT_EXPIRED ) cMessageBox.ShowMessage( MESSAGE_CHANGEJOB4_FAIL );
			// A dead fighter goes home through the restart choice.
			if ( InArena() && sinGetLife()>0 ) WarpHome();
			break;

		case EVENT_GEM_GIVEN:
			DeleteQuestItem( MOON_STONE );
			break;

		case EVENT_RANKED_UP:
			RankUp();
			break;
	}
	if ( before!=Mirror.State || reply.Message==EVENT_REFUSED ) SetQuestBoard();
}

void ChangeJob5QuestBoard()
{
	static const int stateRow[] = { 0 , 0 , 0 , 1 , 1 , 2 , 2 , 3 , 4 , 5 , 5 };
	if ( Mirror.State<=STATE_NONE || Mirror.State>STATE_GEM ) return;
	const int row = CHANGEJOB5_BOARD_ROW+stateRow[Mirror.State];
	InterfaceParty.quest_Progress_Set( mgQuestName[row][0] , mgQuestName[row][2] );
}
