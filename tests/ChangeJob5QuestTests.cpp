#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "Server/ChangeJob5QuestServer.h"
#include "persistence/characters/record.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

extern CRITICAL_SECTION cSendingSection;
int InitPacketSendQue();
int ClosePacketSendQue();
int Server_AllocMemory();
int Server_RemoveMemory();
int InitItems();
extern sDEF_ITEMINFO* DefaultItems;
extern int DefaultItemCount;

using namespace Priston::ChangeJob5Quest;

namespace
{
void Require( bool ok , const std::string &message )
{
	if ( !ok ) throw std::runtime_error( message );
}

constexpr int MASTER_X = 1000;
constexpr int HOSEAN_X = 50000;
constexpr int FAR_X = 9000;

void TestRules()
{
	Require( HuntIndex( STATE_HUNT1 )==0 && HuntIndex( STATE_HUNT2_DONE )==1 && HuntIndex( STATE_HUNT3 )==2 &&
		HuntIndex( STATE_NONE )==-1 && HuntIndex( STATE_SEEK_HOSEAN )==-1 , "hunt index of the states" );
	Require( NextHuntState( STATE_NONE )==STATE_HUNT1 && NextHuntState( STATE_HUNT1_DONE )==STATE_HUNT2 &&
		NextHuntState( STATE_HUNT2_DONE )==STATE_HUNT3 && NextHuntState( STATE_HUNT3_DONE )==0 , "hunt order" );
	Require( IsHuntMonster( 0 , 24 ) && IsHuntMonster( 1 , 85 ) && IsHuntMonster( 2 , 10 ) && !IsHuntMonster( 0 , 10 ) &&
		!IsHuntMonster( 3 , 24 ) , "hunt monster tables" );

	Progress hunt{ STATE_HUNT2 , 88 , HUNT_KILLS-1 , 10 };
	Require( CountsKill( hunt , 88 ) && !CountsKill( hunt , 24 ) , "only the drawn monster counts" );
	hunt.Kills = HUNT_KILLS;
	Require( !CountsKill( hunt , 88 ) && HuntComplete( hunt ) , "a finished hunt counts no more kills" );

	std::uint8_t points[SKILL_SLOT_COUNT]{};
	for ( int slot=0;slot<16;slot++ ) points[slot] = 1;
	Require( CanStart( 80 , 3 , points ) , "a level-80 tier-4 character with every skill can start" );
	Require( !CanStart( 79 , 3 , points ) && !CanStart( 80 , 2 , points ) && !CanStart( 80 , 4 , points ) ,
		"level and tier gate the start" );
	points[13] = 0;
	Require( !CanStart( 80 , 3 , points ) , "an unlearned tier-4 skill blocks the start" );

	Require( Restore( { STATE_FIGHTING , 0 , 0 , 100 } ).State==STATE_SEEK_HOSEAN , "a fight is lost by leaving the game" );
	Require( Restore( { 42 , 0 , 0 , 0 } ).State==STATE_NONE , "an unknown state drops the quest" );
	const Progress kept = Restore( { STATE_HUNT3 , 36 , 55 , 99999 } );
	Require( kept.State==STATE_HUNT3 && kept.MonsterCode==36 && kept.Kills==HUNT_KILLS && kept.SecondsLeft==HUNT_SECONDS ,
		"a saved hunt is clamped" );
	Require( Restore( { STATE_HUNT2 , 24 , 3 , 50 } ).State==STATE_HUNT1_DONE , "a hunt of another monster table restarts" );
	Require( Restore( { STATE_HUNT1 , 24 , 3 , 0 } ).State==STATE_NONE , "a hunt without time left failed" );
	const Progress gem = Restore( { STATE_GEM , 77 , 5 , 9 } );
	Require( gem.State==STATE_GEM && !gem.MonsterCode && !gem.Kills && !gem.SecondsLeft , "only hunts keep their fields" );
}

// The server hands the tokens out from GameServer/OpenItem: both need their item catalog row.
void TestQuestItems()
{
	Require( Server_AllocMemory() , "server memory" );
	struct Free { ~Free() { Server_RemoveMemory(); } } free;
	Require( InitItems() , "server items" );
	for ( const std::uint32_t code : { MOON_STONE , GEM_OF_HESTIAN } ) {
		sDEF_ITEMINFO *found = nullptr;
		for ( int i=0;i<DefaultItemCount;i++ )
			if ( DefaultItems[i].Item.CODE==code ) found = &DefaultItems[i];
		Require( found!=nullptr , "a quest token is missing from the server items" );
		sITEMINFO item{};
		Require( CreateDefItem( &item , found , 0 ) && item.CODE==code && CheckItemForm( &item ) , "a quest token can not be created" );
	}
}

struct World
{
	std::unique_ptr<smWINSOCK> socket = std::make_unique<smWINSOCK>();
	rsPLAYINFO *player = nullptr;

	World()
	{
		Require( Server_AllocMemory() , "server memory" );
		ZeroMemory( rsPlayInfo , sizeof( rsPLAYINFO )*CONNECTMAX );
		std::memset( static_cast<void *>( socket.get() ) , 0 , sizeof( smWINSOCK ) );
		dwPlayServTime = 100000;

		Npc( 0 , MASTER_X ).smMonsterInfo.SkillMaster = TRUE;
		Npc( 1 , HOSEAN_X ).smCharInfo.wPlayClass[0] = HOSEAN_NPC_CLASS;

		player = &rsPlayInfo[5];
		player->lpsmSock = socket.get();
		player->dwObjectSerial = 0x5005;
		std::strcpy( player->szName , "Tester" );
		player->smCharInfo.Level = 80;
		player->smCharInfo.ChangeJob = 3;
		for ( int slot=0;slot<16;slot++ ) player->bSkillPoint[slot] = 1;
		rsChangeJob5QuestBegin( player , nullptr );
		StandAt( MASTER_X );
	}
	~World()
	{
		rsChangeJob5QuestReset( player );
		Server_RemoveMemory();
	}

	smCHAR &Npc( int index , int x )
	{
		smCHAR &npc = chrAutoPlayer[index];
		npc.Flag = TRUE;
		npc.smCharInfo.State = smCHAR_STATE_NPC;
		npc.pX = x*fONE;
		npc.pZ = 0;
		npc.dwObjectSerial = 0x9000+index;
		return npc;
	}

	void StandAt( int x , int area = 3 )
	{
		player->Position.x = x*fONE;
		player->Position.z = 0;
		player->Position.Area = area;
	}

	void Request( int action )
	{
		TRANS_CHANGEJOB5_QUEST request{};
		request.size = sizeof( request );
		request.code = smTRANSCODE_CHANGEJOB5_QUEST;
		request.Message = action;
		rsChangeJob5QuestRequest( player , &request , request.size );
	}

	const Progress &Quest() const { return player->spChangeJob5Quest.Quest; }

	void Kill( int monsterCode , int count )
	{
		smCHAR monster{};
		monster.smMonsterInfo.ClassCode = monsterCode;
		for ( int i=0;i<count;i++ ) rsChangeJob5QuestMonsterKilled( player , &monster );
	}

	void GiveItem( DWORD code , DWORD head )
	{
		for ( auto &item : player->InvenItemInfo )
			if ( !item.dwCode ) { item = { code , head , head^0x55 }; return; }
	}

	int Items( DWORD code ) const
	{
		int count = 0;
		for ( const auto &item : player->InvenItemInfo ) count += item.dwCode==code;
		return count;
	}

	void Advance( DWORD milliseconds )
	{
		dwPlayServTime += milliseconds;
		rsChangeJob5QuestUpdate();
	}

	void CompleteHunt()
	{
		Kill( Quest().MonsterCode , HUNT_KILLS );
		Request( ACTION_REPORT_HUNT );
	}
};

void TestHunts()
{
	World world;
	world.StandAt( FAR_X );
	world.Request( ACTION_START );
	Require( world.Quest().State==STATE_NONE , "the test started away from the skill master" );
	world.StandAt( MASTER_X );
	world.player->bSkillPoint[15] = 0;
	world.Request( ACTION_START );
	Require( world.Quest().State==STATE_NONE , "the test started with an unlearned skill" );
	world.player->bSkillPoint[15] = 1;
	world.Request( ACTION_START );
	Require( world.Quest().State==STATE_HUNT1 && IsHuntMonster( 0 , world.Quest().MonsterCode ) , "the first hunt" );

	world.Kill( world.Quest().MonsterCode==24 ? 35 : 24 , 5 );
	Require( world.Quest().Kills==0 , "another monster counted" );
	world.Kill( world.Quest().MonsterCode , HUNT_KILLS-1 );
	world.Request( ACTION_REPORT_HUNT );
	Require( world.Quest().State==STATE_HUNT1 , "an unfinished hunt was reported" );
	world.Kill( world.Quest().MonsterCode , 10 );
	Require( world.Quest().Kills==HUNT_KILLS , "kills past the target counted" );
	world.StandAt( FAR_X );
	world.Request( ACTION_REPORT_HUNT );
	Require( world.Quest().State==STATE_HUNT1 , "a hunt was reported away from the skill master" );
	world.StandAt( MASTER_X );
	world.Request( ACTION_REPORT_HUNT );
	Require( world.Quest().State==STATE_HUNT1_DONE && !world.Quest().MonsterCode , "the first Moon Stone" );

	world.Request( ACTION_REPORT_HUNT );
	Require( world.Quest().State==STATE_HUNT1_DONE , "a stone was given twice" );
	world.Request( ACTION_NEXT_STEP );
	Require( world.Quest().State==STATE_HUNT2 && IsHuntMonster( 1 , world.Quest().MonsterCode ) , "the second hunt" );

	// The hunt runs out: the step is lost and given again by the master.
	world.Kill( world.Quest().MonsterCode , HUNT_KILLS );
	world.Advance( HUNT_SECONDS*1000-1000 );
	Require( world.Quest().State==STATE_HUNT2 , "the hunt ended early" );
	world.Advance( 1000 );
	Require( world.Quest().State==STATE_HUNT1_DONE && !world.Quest().Kills , "an expired hunt kept its progress" );
	world.Request( ACTION_REPORT_HUNT );
	Require( world.Quest().State==STATE_HUNT1_DONE , "an expired hunt gave a stone" );

	world.Request( ACTION_NEXT_STEP );
	world.CompleteHunt();
	world.Request( ACTION_NEXT_STEP );
	Require( world.Quest().State==STATE_HUNT3 && IsHuntMonster( 2 , world.Quest().MonsterCode ) , "the third hunt" );
	world.CompleteHunt();
	Require( world.Quest().State==STATE_HUNT3_DONE , "the third Moon Stone" );
	world.Request( ACTION_NEXT_STEP );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "sent to Hosean" );
	world.Request( ACTION_NEXT_STEP );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "a step past Hosean" );
}

void TestSaveAndRestore()
{
	World world;
	world.Request( ACTION_START );
	world.Kill( world.Quest().MonsterCode , 12 );
	world.Advance( 300*1000 );

	Progress saved{};
	rsChangeJob5QuestSave( world.player , &saved );
	Require( saved.State==STATE_HUNT1 && saved.Kills==12 && saved.SecondsLeft==HUNT_SECONDS-300 , "the save carries the hunt" );

	rsChangeJob5QuestBegin( world.player , &saved );
	world.Advance( 1000 );
	Progress again{};
	rsChangeJob5QuestSave( world.player , &again );
	Require( again.State==STATE_HUNT1 && again.Kills==12 && again.SecondsLeft==HUNT_SECONDS-301 ,
		"the hunt time only runs while the character is in the game" );

	rsChangeJob5QuestReset( world.player );
	Progress forged{ STATE_GEM , 0 , 0 , 0 };
	rsChangeJob5QuestSave( world.player , &forged );
	Require( forged.State==STATE_NONE , "a connection without the record saved the client's progress" );
	world.Request( ACTION_START );
	Require( world.Quest().State==STATE_NONE , "a connection without the record ran the quest" );
}

void TestArenaRefusalsAndGem()
{
	World world;
	world.player->spChangeJob5Quest.Quest.State = STATE_SEEK_HOSEAN;
	world.StandAt( HOSEAN_X , 27 );
	world.GiveItem( MOON_STONE , 1 );
	world.GiveItem( MOON_STONE , 2 );
	world.Request( ACTION_SUMMON_HESTIAN );
	world.Request( ACTION_TAKE_GEM );
	world.Request( ACTION_RANK_UP );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "a later step skipped the fight" );

	world.GiveItem( MOON_STONE , 3 );
	world.player->spChangeJob5Quest.Quest.State = STATE_WON;
	world.StandAt( FAR_X , 27 );
	world.Request( ACTION_TAKE_GEM );
	Require( world.Quest().State==STATE_WON , "the gem was given away from Hosean" );
	world.StandAt( HOSEAN_X , 27 );
	world.Request( ACTION_TAKE_GEM );
	Require( world.Quest().State==STATE_GEM && !world.Items( MOON_STONE ) , "the stones became the gem" );

	world.Request( ACTION_RANK_UP );
	Require( world.player->smCharInfo.ChangeJob==3 , "ranked up away from the skill master" );
	world.StandAt( MASTER_X );
	world.player->smCharInfo.Level = 79;
	world.Request( ACTION_RANK_UP );
	Require( world.player->smCharInfo.ChangeJob==3 , "ranked up below level 80" );
	world.player->smCharInfo.Level = 80;
	world.GiveItem( GEM_OF_HESTIAN , 4 );
	world.Request( ACTION_RANK_UP );
	Require( world.player->smCharInfo.ChangeJob==CHANGE_JOB_MAX && world.player->spChangeJob_Granted==CHANGE_JOB_MAX &&
		world.Quest().State==STATE_NONE && !world.Items( GEM_OF_HESTIAN ) , "the rank-up" );
	Require( IsSavedChangeJobAllowed( CHANGE_JOB_MAX , world.player->spChangeJob_Granted ) , "the fifth tier save" );
	world.Request( ACTION_START );
	Require( world.Quest().State==STATE_NONE , "a fifth-tier character started the test again" );
}

void TestFightEnds()
{
	World world;
	auto fight = [&world]( DWORD hestian ) {
		Session &quest = world.player->spChangeJob5Quest;
		quest.Quest.State = STATE_FIGHTING;
		quest.Deadline = dwPlayServTime+FIGHT_SECONDS*1000;
		quest.HestianSerial = hestian;
		quest.ArenaReached = false;
	};

	smCHAR hestian{};
	hestian.dwObjectSerial = 0x7777;
	hestian.lpLinkPlayInfo = world.player;
	hestian.dwLinkObjectCode = world.player->dwObjectSerial;
	fight( 0x7777 );
	hestian.dwObjectSerial = 0x7778;
	rsChangeJob5QuestHestianDefeated( &hestian );
	Require( world.Quest().State==STATE_FIGHTING , "another Hestian won the fight" );
	hestian.dwObjectSerial = 0x7777;
	rsChangeJob5QuestHestianDefeated( &hestian );
	Require( world.Quest().State==STATE_WON , "the win" );
	rsChangeJob5QuestHestianDefeated( &hestian );
	Require( world.Quest().State==STATE_WON , "a dead Hestian won twice" );

	fight( 0x7777 );
	world.StandAt( 0 , 27 );
	world.Advance( 60*1000 );
	Require( world.Quest().State==STATE_FIGHTING , "the fight was lost before the warp reached the arena" );
	world.StandAt( 0 , QUEST_ARENA_FIELD );
	world.Advance( 1000 );
	world.StandAt( 0 , 3 );
	world.Advance( 1000 );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "leaving the arena did not lose the fight" );

	fight( 0x7777 );
	world.StandAt( 0 , QUEST_ARENA_FIELD );
	world.Advance( FIGHT_SECONDS*1000 );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "the fight outlived its time" );

	fight( 0x7777 );
	world.Request( ACTION_RETREAT );
	Require( world.Quest().State==STATE_SEEK_HOSEAN , "a retreat" );

	fight( 0x7777 );
	rsChangeJob5QuestDisconnect( world.player );
	Require( !world.player->spChangeJob5Quest.Loaded , "a closed connection kept the quest" );
}
// Every player, a game master too, opens a skill master at its own rank-up value: a master of value 4 offers the
// tier-5 test to a tier-4 character.
void TestSkillMasterMenu()
{
	World world;
	smCHAR &master = world.Npc( 0 , MASTER_X );
	master.smMonsterInfo.SkillChangeJob = 4;
	world.player->AdminMode = 2;
	InitializeCriticalSection( &cSendingSection );
	InitPacketSendQue();
	smTransThreadMode = 0;
	smWINSOCK &socket = *world.socket;
	socket.sock = 1;
	socket.smSendState.Sucess = TRUE;
	const bool sent = SendSkillMenu( &socket , &master ) && socket.smSendState.NewData;
	BYTE decoded[smSOCKBUFF_SIZE]{};
	DecodePacket2( reinterpret_cast<BYTE *>( socket.smSendState.Buff ) , decoded , socket.bEncXor );
	smTRANS_COMMAND menu{};
	std::memcpy( &menu , decoded , sizeof( menu ) );
	ClearPacketSendQue( &socket );
	ClosePacketSendQue();
	DeleteCriticalSection( &cSendingSection );
	socket.sock = 0;
	Require( sent , "the skill menu was not sent" );
	Require( menu.code==smTRANSCODE_SKILL_MENU && menu.WParam==4 , "a game master's skill menu lost the master's rank-up value" );
}
} // namespace

int RunChangeJob5QuestTests()
{
	TestRules();
	TestQuestItems();
	TestHunts();
	TestSaveAndRestore();
	TestArenaRefusalsAndGem();
	TestFightEnds();
	TestSkillMasterMenu();
	std::cout << "Tier-5 quest: hunts, stones, gem, rank-up, fight endings, saves and the skill master's offer checked on "
		"the server.\n";
	return 0;
}
