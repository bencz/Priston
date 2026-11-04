#include "game/quests/EliteQuest.h"

namespace Priston::EliteQuest
{
namespace
{
constexpr Area NO_AREA{ -1 , 0 , 0 , 0 , 0 };
// The mechanical room of the Secret Lab and the centre of the Ancient Weapon (v3215 client).
constexpr Area MECHANICAL_ROOM{ FIELD_SECRET_LAB , -14671 , -14105 , -59541 , -59059 };
constexpr Area WEAPON_CENTRE{ FIELD_ANCIENT_WEAPON , 12314 , 13215 , -57529 , -56699 };

// Percent of the cost of the chain's level, as the v3215 amounts were of its table.
constexpr int EXP_106 = 1;
constexpr int EXP_110 = 1;
constexpr int EXP_114 = 2;

// Monster ClassCodes (v3215 server data).
constexpr int COLD_EYE = 98, CHAOS_CARA = 65, MINE_GOLEM = 99, VALENTO = 101;
constexpr int LAB_ENGINEER = 102, I_TECHNICIAN = 103, I_SOLDIER = 94, I_BOMBER = 96, I_ELITE = 95, TULLA = 104, DRAXOS = 105;
constexpr int NIHIL = 114, T_SOLDIER = 112, T_ELITE = 113, ACERO = 115, CHALYBS = 116, GREEDY = 117;

constexpr Quest QUESTS[QUEST_COUNT] = {
	// Id, chain, giver, reporter, objective, monsters, count, field, seconds, accept item, objective item, crystals,
	// area, exp, elite points, state points, reward item, items the report takes (what the v3215 client deletes)
	{ 0x100 , CHAIN_106 , NPC_FORCE_MASTER , NPC_FORCE_MASTER , OBJECTIVE_KILL , { COLD_EYE } , 20 , FIELD_ICE1 , 0 ,
		0 , 0 , {} , NO_AREA , EXP_106 , 0 , 0 , 0 , {} },
	{ 0x101 , CHAIN_106 , NPC_FORCE_MASTER , NPC_FORCE_MASTER , OBJECTIVE_KILL , { CHAOS_CARA } , 1 , -1 , 1800 ,
		0 , CURSED_RING , {} , NO_AREA , EXP_106 , 0 , 0 , 0 , {} },
	{ 0x102 , CHAIN_106 , NPC_FORCE_MASTER , NPC_RAY , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		0 , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { CURSED_RING } },
	{ 0x103 , CHAIN_106 , NPC_RAY , NPC_RAY , OBJECTIVE_DROP , { MINE_GOLEM } , 1 , -1 , 0 ,
		0 , MAGIC_CRYSTAL , {} , NO_AREA , EXP_106 , 0 , 0 , 0 , { MAGIC_CRYSTAL } },
	{ 0x104 , CHAIN_106 , NPC_RAY , NPC_FORCE_MASTER , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		ENGAGEMENT_RING , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { ENGAGEMENT_RING } },
	{ 0x105 , CHAIN_106 , NPC_FORCE_MASTER , NPC_FORCE_MASTER , OBJECTIVE_KILL , { VALENTO } , 1 , -1 , 0 ,
		ENGAGEMENT_RING , 0 , {} , NO_AREA , 0 , 2 , 0 , 0 , { ENGAGEMENT_RING } },

	{ 0x106 , CHAIN_110 , NPC_DERIK , NPC_DERIK , OBJECTIVE_DROP , { LAB_ENGINEER } , 1 , -1 , 0 ,
		0 , QUESTIONABLE_DOCUMENT , {} , NO_AREA , EXP_110 , 0 , 0 , 0 , { QUESTIONABLE_DOCUMENT } },
	{ 0x107 , CHAIN_110 , NPC_DERIK , NPC_SALON , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		QUESTIONABLE_DOCUMENT , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { QUESTIONABLE_DOCUMENT } },
	{ 0x108 , CHAIN_110 , NPC_SALON , NPC_DERIK , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		SALON_REPORT , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { SALON_REPORT } },
	{ 0x109 , CHAIN_110 , NPC_DERIK , NPC_DERIK , OBJECTIVE_KILL , { I_TECHNICIAN , I_SOLDIER , I_BOMBER , I_ELITE } , 60 , -1 , 0 ,
		0 , 0 , {} , NO_AREA , EXP_110 , 0 , 0 , 0 , {} },
	{ 0x10a , CHAIN_110 , NPC_DERIK , NPC_NEWTER , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		0 , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , {} },
	{ 0x10b , CHAIN_110 , NPC_NEWTER , NPC_NEWTER , OBJECTIVE_KILL , { TULLA } , 1 , -1 , 0 ,
		0 , UNSTABLE_CRYSTAL , {} , NO_AREA , EXP_110 , 0 , 0 , 0 , { UNSTABLE_CRYSTAL } },
	{ 0x10c , CHAIN_110 , NPC_NEWTER , NPC_DERIK , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		DESTRUCTION_BOMB , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { DESTRUCTION_BOMB } },
	{ 0x10d , CHAIN_110 , NPC_DERIK , NPC_DERIK , OBJECTIVE_USE_AND_KILL , { DRAXOS } , 1 , -1 , 0 ,
		DESTRUCTION_BOMB , 0 , {} , MECHANICAL_ROOM , 0 , 3 , 0 , 0 , { DESTRUCTION_BOMB } },

	{ 0x10e , CHAIN_114 , NPC_WANDERING_SOUL , NPC_WANDERING_SOUL , OBJECTIVE_KILL , { NIHIL } , 50 , FIELD_ANCIENT_WEAPON , 0 ,
		0 , 0 , {} , NO_AREA , EXP_114 , 0 , 0 , 0 , {} },
	{ 0x10f , CHAIN_114 , NPC_WANDERING_SOUL , NPC_CELINA , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		CONCENTRATED_SOUL , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , { CONCENTRATED_SOUL } },
	{ 0x110 , CHAIN_114 , NPC_CELINA , NPC_CELINA , OBJECTIVE_CRYSTALS , { T_SOLDIER , T_ELITE , ACERO , CHALYBS } , 4 , -1 , 0 ,
		0 , 0 , { DEMON_CRYSTAL_TSOLDIER , DEMON_CRYSTAL_TELITE , DEMON_CRYSTAL_ACERO , DEMON_CRYSTAL_CHALYBS } ,
		NO_AREA , 0 , 0 , 0 , DRAGON_CRYSTAL , { DEMON_CRYSTAL_TSOLDIER , DEMON_CRYSTAL_TELITE , DEMON_CRYSTAL_ACERO , DEMON_CRYSTAL_CHALYBS } },
	{ 0x111 , CHAIN_114 , NPC_CELINA , NPC_WANDERING_SOUL , OBJECTIVE_USE , {} , 0 , -1 , 0 ,
		DEMON_SOUL , 0 , {} , WEAPON_CENTRE , 0 , 0 , STATE_POINT_QUEST_POINTS , 0 , { DEMON_SOUL } },
	{ 0x112 , CHAIN_114 , NPC_WANDERING_SOUL , NPC_CELINA , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		0 , 0 , {} , NO_AREA , 0 , 0 , 0 , 0 , {} },
	{ 0x113 , CHAIN_114 , NPC_CELINA , NPC_CELINA , OBJECTIVE_KILL , { GREEDY } , 1 , -1 , 0 ,
		MAGIC_JAIL , 0 , {} , NO_AREA , EXP_114 , 0 , 0 , 0 , { MAGIC_JAIL } },
	{ 0x114 , CHAIN_114 , NPC_CELINA , NPC_DERIK , OBJECTIVE_DELIVER , {} , 0 , -1 , 0 ,
		SECRET_DOCUMENT , 0 , {} , NO_AREA , 0 , 3 , 0 , 0 , { SECRET_DOCUMENT } },
};

bool IsMonster( const Quest &quest , int monsterCode , int *index = nullptr )
{
	for ( int cnt=0;cnt<MAX_MONSTERS && quest.Monsters[cnt];cnt++ ) {
		if ( quest.Monsters[cnt]!=monsterCode ) continue;
		if ( index ) *index = cnt;
		return true;
	}
	return false;
}

int CrystalCount( int flags )
{
	int count = 0;
	for ( int bit=0;bit<MAX_MONSTERS;bit++ ) count += (flags>>bit)&1;
	return count;
}
} // namespace

const Quest *FindQuest( int id )
{
	const int index = QuestIndex( id );
	return index>=0 ? &QUESTS[index] : nullptr;
}

const Quest &QuestAt( int index )
{
	return QUESTS[index];
}

int QuestIndex( int id )
{
	const int index = id-FIRST_QUEST_ID;
	return index>=0 && index<QUEST_COUNT ? index : -1;
}

DWORD CompletedBit( int id )
{
	const int index = QuestIndex( id );
	return index>=0 ? DWORD{0x800} << index : 0;
}

bool IsCompleted( DWORD log , int id )
{
	const DWORD bit = CompletedBit( id );
	return bit && (log&bit)==bit;
}

const Quest *NextQuest( int chain , DWORD log )
{
	for ( const Quest &quest : QUESTS )
		if ( quest.Chain==chain && !IsCompleted( log , quest.Id ) ) return &quest;
	return nullptr;
}

bool CanAccept( const Quest &quest , int level , DWORD log , const Progress &progress )
{
	return progress.Quest==0 && level>=CHAIN_LEVEL[quest.Chain] && NextQuest( quest.Chain , log )==&quest;
}

bool CountsKill( const Quest &quest , const Progress &progress , int monsterCode , int field )
{
	if ( progress.Quest!=quest.Id || progress.State!=STATE_ACTIVE || !IsMonster( quest , monsterCode ) ) return false;
	if ( quest.Field>=0 && quest.Field!=field ) return false;
	switch ( quest.Kind ) {
		case OBJECTIVE_KILL:
		case OBJECTIVE_DROP:			return progress.Kills<quest.Count;
		case OBJECTIVE_CRYSTALS:		return MissingCrystal( quest , progress , monsterCode )>=0;
		case OBJECTIVE_USE_AND_KILL:	return !(progress.Flags&FLAG_KILLED);
	}
	return false;
}

int MissingCrystal( const Quest &quest , const Progress &progress , int monsterCode )
{
	int index;
	if ( quest.Kind!=OBJECTIVE_CRYSTALS || !IsMonster( quest , monsterCode , &index ) ) return -1;
	return (progress.Flags>>index)&1 ? -1 : index;
}

bool ObjectiveMet( const Quest &quest , const Progress &progress )
{
	switch ( quest.Kind ) {
		case OBJECTIVE_DELIVER:			return true;
		case OBJECTIVE_KILL:
		case OBJECTIVE_DROP:			return progress.Kills>=quest.Count;
		case OBJECTIVE_CRYSTALS:		return CrystalCount( progress.Flags&FLAG_CRYSTALS )>=quest.Count;
		case OBJECTIVE_USE:				return (progress.Flags&FLAG_ITEM_USED)!=0;
		case OBJECTIVE_USE_AND_KILL:	return (progress.Flags&(FLAG_ITEM_USED|FLAG_KILLED))==(FLAG_ITEM_USED|FLAG_KILLED);
	}
	return false;
}

bool InsideUseArea( const Quest &quest , int field , int x , int z )
{
	const Area &area = quest.UseArea;
	return area.Field>=0 && field==area.Field && x>=area.MinX && x<=area.MaxX && z>=area.MinZ && z<=area.MaxZ;
}

int ElitePoints( int level , DWORD log )
{
	int points = 0;
	for ( const Quest &quest : QUESTS )
		if ( quest.ElitePoints && IsCompleted( log , quest.Id ) && level>=CHAIN_LEVEL[quest.Chain] ) points += quest.ElitePoints;
	return points;
}

Progress Restore( const Progress &saved , DWORD log )
{
	const Quest *quest = FindQuest( saved.Quest );
	if ( !quest || IsCompleted( log , saved.Quest ) || NextQuest( quest->Chain , log )!=quest ||
		(saved.State!=STATE_ACTIVE && saved.State!=STATE_DONE) )
		return Progress{};
	Progress progress = saved;
	if ( progress.Kills<0 ) progress.Kills = 0;
	if ( progress.Kills>quest->Count ) progress.Kills = quest->Count;
	progress.Flags &= FLAG_CRYSTALS|FLAG_ITEM_USED|FLAG_KILLED;
	if ( !quest->Seconds ) progress.SecondsLeft = 0;
	else if ( progress.SecondsLeft<0 || progress.SecondsLeft>quest->Seconds ) progress.SecondsLeft = 0;
	progress.State = ObjectiveMet( *quest , progress ) ? STATE_DONE : STATE_ACTIVE;
	return progress;
}
} // namespace Priston::EliteQuest
