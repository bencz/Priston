#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "Server/EliteQuestServer.h"
#include "persistence/characters/record.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

int Server_AllocMemory();
int Server_RemoveMemory();
int InitItems();
extern sDEF_ITEMINFO* DefaultItems;
extern int DefaultItemCount;

using namespace Priston::EliteQuest;

namespace
{
void Require( bool ok , const std::string &message )
{
	if ( !ok ) throw std::runtime_error( message );
}

DWORD CompletedUpTo( int lastId )
{
	DWORD log = 0;
	for ( int id=FIRST_QUEST_ID;id<=lastId;id++ ) log |= CompletedBit( id );
	return log;
}

void TestRules()
{
	Require( CompletedBit( 0x100 )==0x800 && CompletedBit( 0x105 )==0x00010000 && CompletedBit( 0x10d )==0x01000000 &&
		CompletedBit( 0x114 )==0x80000000 && !CompletedBit( 0x115 ) && !CompletedBit( 0xff ) ,
		"completed bits follow the v3215 quest log" );
	DWORD all = 0;
	for ( int index=0;index<QUEST_COUNT;index++ ) all |= CompletedBit( QuestAt( index ).Id );
	Require( all==QUEST_LOG_MASK , "the completed bits are the log mask" );

	Require( NextQuest( CHAIN_106 , 0 )->Id==0x100 && NextQuest( CHAIN_110 , 0 )->Id==0x106 &&
		NextQuest( CHAIN_114 , 0 )->Id==0x10e , "every chain starts at its first quest" );
	Require( NextQuest( CHAIN_106 , CompletedUpTo( 0x102 ) )->Id==0x103 && !NextQuest( CHAIN_106 , CompletedUpTo( 0x105 ) ) ,
		"the next quest of a chain" );

	const Quest &first = *FindQuest( 0x100 );
	Require( CanAccept( first , 106 , 0 , Progress{} ) && !CanAccept( first , 105 , 0 , Progress{} ) ,
		"the level gate" );
	Require( !CanAccept( *FindQuest( 0x101 ) , 120 , 0 , Progress{} ) , "a quest before its chain's turn" );
	Require( !CanAccept( *FindQuest( 0x106 ) , 120 , 0 , Progress{ 0x100 , STATE_ACTIVE } ) , "one quest at a time" );

	const Progress active{ 0x100 , STATE_ACTIVE , 0 , 0 , 0 };
	Require( CountsKill( first , active , 98 , FIELD_ICE1 ) && !CountsKill( first , active , 98 , 30 ) &&
		!CountsKill( first , active , 65 , FIELD_ICE1 ) , "Cold Eyes count in Ice 1 only" );
	Require( !CountsKill( first , Progress{ 0x100 , STATE_ACTIVE , 20 } , 98 , FIELD_ICE1 ) , "a finished hunt counts no more" );

	const Quest &crystals = *FindQuest( 0x110 );
	const Progress three{ 0x110 , STATE_ACTIVE , 0 , 0x7 , 0 };
	Require( MissingCrystal( crystals , three , 116 )==3 && MissingCrystal( crystals , three , 112 )==-1 &&
		!ObjectiveMet( crystals , three ) && ObjectiveMet( crystals , Progress{ 0x110 , STATE_ACTIVE , 0 , 0xF } ) ,
		"one crystal per monster" );

	const Quest &bomb = *FindQuest( 0x10d );
	Require( !ObjectiveMet( bomb , Progress{ 0x10d , STATE_ACTIVE , 0 , FLAG_KILLED } ) &&
		ObjectiveMet( bomb , Progress{ 0x10d , STATE_ACTIVE , 0 , FLAG_KILLED|FLAG_ITEM_USED } ) ,
		"the bomb and Draxos are both needed" );
	Require( InsideUseArea( bomb , FIELD_SECRET_LAB , -14400 , -59300 ) && !InsideUseArea( bomb , FIELD_SECRET_LAB , 0 , 0 ) &&
		!InsideUseArea( bomb , FIELD_ANCIENT_WEAPON , -14400 , -59300 ) , "the mechanical room" );

	Require( ElitePoints( 120 , CompletedBit( 0x105 ) )==2 && ElitePoints( 120 , QUEST_LOG_MASK )==8 &&
		ElitePoints( 113 , QUEST_LOG_MASK )==5 && ElitePoints( 105 , QUEST_LOG_MASK )==0 , "elite points of the chains" );

	Require( Restore( Progress{ 0x101 , STATE_ACTIVE , 9 , 0 , 99999 } , CompletedBit( 0x100 ) ).Kills==1 , "kills are clamped" );
	Require( !Restore( Progress{ 0x101 , STATE_ACTIVE , 0 , 0 , 100 } , 0 ).Quest , "a quest out of its chain's turn drops" );
	Require( !Restore( Progress{ 0x100 , STATE_ACTIVE , 0 , 0 , 0 } , CompletedBit( 0x100 ) ).Quest , "a completed quest drops" );
	Require( Restore( Progress{ 0x107 , STATE_ACTIVE , 0 , 0 , 0 } , CompletedBit( 0x106 ) ).State==STATE_DONE ,
		"a delivery is ready to report" );
}

void TestQuestItems()
{
	Require( Server_AllocMemory() , "server memory" );
	struct Free { ~Free() { Server_RemoveMemory(); } } free;
	Require( InitItems() , "server items" );
	for ( int index=0;index<QUEST_COUNT;index++ ) {
		const Quest &quest = QuestAt( index );
		DWORD items[3+MAX_MONSTERS+MAX_TAKEN_ITEMS]{ quest.AcceptItem , quest.ObjectiveItem , quest.RewardItem };
		int count = 3;
		for ( const DWORD crystal : quest.CrystalItems ) items[count++] = crystal;
		for ( const DWORD taken : quest.ReportItems ) items[count++] = taken;
		for ( int cnt=0;cnt<count;cnt++ ) {
			if ( !items[cnt] ) continue;
			sDEF_ITEMINFO *found = nullptr;
			for ( int i=0;i<DefaultItemCount;i++ )
				if ( DefaultItems[i].Item.CODE==items[cnt] && !DefaultItems[i].Item.UniqueItem ) found = &DefaultItems[i];
			Require( found!=nullptr , "quest " + std::to_string( quest.Id ) + " gives an item the server can not create" );
			bool listed = false;
			for ( int i=0;i<MAX_ITEM;i++ ) listed |= sItem[i].CODE==items[cnt];
			Require( listed , "quest " + std::to_string( quest.Id ) + " gives an item missing from the catalogue" );
		}
	}
}

constexpr int AREA_TOWN = 3;

struct World
{
	std::unique_ptr<smWINSOCK> socket = std::make_unique<smWINSOCK>();
	rsPLAYINFO *player = nullptr;
	int npcCount = 0;

	World( int level , DWORD log = 0 , DWORD levelLog = 0 )
	{
		Require( Server_AllocMemory() , "server memory" );
		ZeroMemory( rsPlayInfo , sizeof( rsPLAYINFO )*CONNECTMAX );
		std::memset( static_cast<void *>( socket.get() ) , 0 , sizeof( smWINSOCK ) );
		dwPlayServTime = 100000;
		for ( const int npc : { NPC_FORCE_MASTER , NPC_DERIK , NPC_RAY , NPC_SALON , NPC_NEWTER , NPC_WANDERING_SOUL , NPC_CELINA } )
			Npc( npc );

		player = &rsPlayInfo[5];
		player->lpsmSock = socket.get();
		player->dwObjectSerial = 0x5005;
		std::strcpy( player->szName , "Tester" );
		player->smCharInfo.Level = level;
		rsEliteQuestBegin( player , nullptr , log , levelLog );
		player->spEliteQuest.Log = log&QUEST_LOG_MASK;
	}
	~World()
	{
		rsEliteQuestReset( player );
		Server_RemoveMemory();
	}

	static int NpcX( int npcClass ) { return npcClass*1000; }

	void Npc( int npcClass )
	{
		smCHAR &npc = chrAutoPlayer[npcCount];
		npc.Flag = TRUE;
		npc.smCharInfo.State = smCHAR_STATE_NPC;
		npc.smCharInfo.wPlayClass[0] = static_cast<short>( npcClass );
		npc.pX = NpcX( npcClass )*fONE;
		npc.pZ = 0;
		npc.dwObjectSerial = 0x9000+npcCount++;
	}

	void StandAt( int x , int z = 0 , int area = AREA_TOWN )
	{
		player->Position.x = x*fONE;
		player->Position.z = z*fONE;
		player->Position.Area = area;
	}
	void AtNpc( int npcClass ) { StandAt( NpcX( npcClass ) ); }

	void Request( int action , int quest )
	{
		TRANS_ELITE_QUEST request{};
		request.size = sizeof( request );
		request.code = smTRANSCODE_ELITE_QUEST;
		request.Message = action;
		request.Quest = quest;
		rsEliteQuestRequest( player , &request , request.size );
	}

	const Progress &Quest() const { return player->spEliteQuest.Quest; }
	DWORD Log() const { return player->spEliteQuest.Log; }

	void Kill( int monsterCode , int count , int area )
	{
		const int saved = player->Position.Area;
		player->Position.Area = area;
		smCHAR monster{};
		monster.smMonsterInfo.ClassCode = monsterCode;
		for ( int i=0;i<count;i++ ) rsEliteQuestMonsterKilled( player , &monster );
		player->Position.Area = saved;
	}

	void GiveItem( DWORD code )
	{
		for ( auto &item : player->InvenItemInfo )
			if ( !item.dwCode ) { item = { code , 1 , 2 }; return; }
	}

	int Items( DWORD code ) const
	{
		int count = 0;
		for ( const auto &item : player->InvenItemInfo ) count += item.dwCode==code;
		return count;
	}

	void Accept( int quest )
	{
		AtNpc( FindQuest( quest )->GiverNpc );
		Request( ACTION_ACCEPT , quest );
	}

	void Report( int quest )
	{
		AtNpc( FindQuest( quest )->ReporterNpc );
		Request( ACTION_REPORT , quest );
	}
};

void TestChain106()
{
	World world( 106 );
	world.StandAt( 5 );
	world.Request( ACTION_ACCEPT , 0x100 );
	Require( !world.Quest().Quest , "accepted away from the Force Master" );
	world.Accept( 0x101 );
	Require( !world.Quest().Quest , "accepted a quest out of its turn" );

	world.Accept( 0x100 );
	Require( world.Quest().Quest==0x100 && world.Quest().State==STATE_ACTIVE , "the first quest" );
	world.Kill( 98 , 25 , 30 );
	Require( world.Quest().Kills==0 , "Cold Eyes outside Ice 1 counted" );
	world.Kill( 98 , 19 , FIELD_ICE1 );
	world.Report( 0x100 );
	Require( world.Quest().Quest==0x100 && !IsCompleted( world.Log() , 0x100 ) , "an unfinished hunt was reported" );
	world.Kill( 98 , 5 , FIELD_ICE1 );
	Require( world.Quest().Kills==20 && world.Quest().State==STATE_DONE , "the hunt was not finished" );
	const std::int64_t before = world.player->spEXP_Out;
	world.Report( 0x100 );
	Require( IsCompleted( world.Log() , 0x100 ) && !world.Quest().Quest && world.player->spEXP_Out-before==static_cast<std::int64_t>( GetLevelExperience( 106 )/100 ) ,
		"the report gives its experience" );

	world.Accept( 0x101 );
	world.player->spEliteQuest.Deadline = dwPlayServTime+1000;
	dwPlayServTime += 2000;
	world.Kill( 65 , 1 , FIELD_ICE1 );
	Require( world.Quest().Kills==0 , "a kill after the time limit counted" );
	rsEliteQuestUpdate();
	Require( !world.Quest().Quest && !IsCompleted( world.Log() , 0x101 ) , "the expired quest was not dropped" );
	world.Accept( 0x101 );
	world.Kill( 65 , 1 , 7 );
	Require( world.Quest().State==STATE_DONE , "Chaos Cara anywhere within the time" );
	world.Report( 0x101 );

	world.Accept( 0x102 );
	Require( world.Quest().State==STATE_DONE , "a delivery is ready at once" );
	world.AtNpc( NPC_FORCE_MASTER );
	world.Request( ACTION_REPORT , 0x102 );
	Require( world.Quest().Quest==0x102 , "a delivery reported to its giver" );
	world.GiveItem( CURSED_RING );
	world.Report( 0x102 );
	Require( IsCompleted( world.Log() , 0x102 ) && !world.Items( CURSED_RING ) , "Ray takes the cursed ring" );

	world.Accept( 0x103 );
	world.Kill( 99 , 3000 , 44 );
	Require( world.Quest().State==STATE_DONE && world.Quest().Kills==1 , "the Mine Golem crystal never dropped" );
	world.Report( 0x103 );
	world.Accept( 0x104 );
	world.Report( 0x104 );
	world.Accept( 0x105 );
	world.Kill( 101 , 1 , FIELD_ICE1 );
	world.Report( 0x105 );
	Require( IsCompleted( world.Log() , 0x105 ) && ElitePoints( 106 , world.Log() )==2 , "the chain's elite points" );
}

void TestUseItem()
{
	World world( 110 , CompletedUpTo( 0x10c ) );
	world.Accept( 0x10d );
	Require( world.Quest().Quest==0x10d && world.Quest().State==STATE_ACTIVE , "the last 110 quest" );
	world.StandAt( -14400 , -59300 , FIELD_SECRET_LAB );
	world.Request( ACTION_USE_ITEM , 0x10d );
	Require( !(world.Quest().Flags&FLAG_ITEM_USED) , "the bomb was used without the bomb" );
	world.GiveItem( DESTRUCTION_BOMB );
	world.StandAt( 0 , 0 , FIELD_SECRET_LAB );
	world.Request( ACTION_USE_ITEM , 0x10d );
	Require( !(world.Quest().Flags&FLAG_ITEM_USED) , "the bomb was used outside the mechanical room" );
	world.StandAt( -14400 , -59300 , FIELD_SECRET_LAB );
	world.Request( ACTION_USE_ITEM , 0x10d );
	Require( (world.Quest().Flags&FLAG_ITEM_USED) && world.Quest().State==STATE_ACTIVE , "the bomb alone ended the quest" );
	world.Kill( 105 , 1 , FIELD_SECRET_LAB );
	Require( world.Quest().State==STATE_DONE , "the bomb and Draxos" );
	world.Report( 0x10d );
	Require( IsCompleted( world.Log() , 0x10d ) && !world.Items( DESTRUCTION_BOMB ) , "Derik takes the bomb" );
}

void TestCrystalsAndSave()
{
	World world( 114 , CompletedUpTo( 0x10f )&~CompletedUpTo( 0x10d ) );
	world.Accept( 0x110 );
	for ( const int code : { 112 , 113 , 115 , 116 } ) world.Kill( code , 3000 , FIELD_ANCIENT_WEAPON );
	Require( (world.Quest().Flags&FLAG_CRYSTALS)==FLAG_CRYSTALS && world.Quest().State==STATE_DONE , "the four crystals" );
	world.Report( 0x110 );

	world.Accept( 0x111 );
	world.GiveItem( DEMON_SOUL );
	world.StandAt( 12500 , -57000 , FIELD_ANCIENT_WEAPON );
	world.Request( ACTION_USE_ITEM , 0x111 );
	Require( world.Quest().State==STATE_DONE , "the soul aggregation at the weapon's centre" );
	world.Report( 0x111 );
	Require( world.player->spEliteQuest.StatePointBonus , "the state point quest" );

	world.Accept( 0x112 );
	Progress record{};
	DWORD elementaryLog = 0xFFFFFFFF & ~QUEST_LOG_MASK;
	DWORD levelLog = STATE_POINT_QUEST_BIT|1;
	rsEliteQuestSave( world.player , &record , &elementaryLog , &levelLog );
	Require( record.Quest==0x112 && (elementaryLog&QUEST_LOG_MASK)==world.Log() && (elementaryLog&~QUEST_LOG_MASK)==~QUEST_LOG_MASK &&
		levelLog==(STATE_POINT_QUEST_BIT|1) , "the save carries the server's progress and logs" );

	elementaryLog = QUEST_LOG_MASK;
	world.player->spEliteQuest.StatePointBonus = false;
	levelLog = STATE_POINT_QUEST_BIT;
	rsEliteQuestSave( world.player , &record , &elementaryLog , &levelLog );
	Require( (elementaryLog&QUEST_LOG_MASK)==world.Log() && !levelLog , "a client's own bits were kept" );

	const DWORD log = world.Log();
	rsEliteQuestBegin( world.player , &record , elementaryLog , 0 );
	Require( world.Quest().Quest==0x112 && world.Log()==log && !world.player->spEliteQuest.StatePointBonus , "the loaded record" );

	rsEliteQuestDisconnect( world.player );
	Require( !world.player->spEliteQuest.Loaded , "a closed connection kept the quest" );
}
} // namespace

int RunEliteQuestTests()
{
	TestRules();
	TestQuestItems();
	TestChain106();
	TestUseItem();
	TestCrystalsAndSave();
	std::cout << "Elite quests: chains, kills, drops, crystals, item use, rewards and saves checked on the server.\n";
	return 0;
}
