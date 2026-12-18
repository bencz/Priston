#pragma once

#include "game/items/ItemConstants.h"
#include "platform/Types.h"

#include <cstdint>

// The level 106, 110 and 114 quest chains that grant elite skill points (v3215 client and server). The server owns the
// progress and every reward; the client mirrors the progress the server sends and drives the dialogs.
namespace Priston::EliteQuest
{
enum Objective : int
{
	OBJECTIVE_DELIVER,			// done once accepted: talk to the reporter
	OBJECTIVE_KILL,				// Count kills of the listed monsters
	OBJECTIVE_DROP,				// Count kills of the listed monsters that each roll DROP_PER_MILLE
	OBJECTIVE_CRYSTALS,			// one crystal per listed monster, each kill rolling DROP_PER_MILLE
	OBJECTIVE_USE,				// use AcceptItem inside the area
	OBJECTIVE_USE_AND_KILL,		// both of the above
};

enum Chain : int
{
	CHAIN_106,
	CHAIN_110,
	CHAIN_114,
	CHAIN_COUNT,
};

enum State : int
{
	STATE_NONE = 0,
	STATE_ACTIVE = 1,			// the objective runs
	STATE_DONE = 2,				// the objective is met: report it
};

// Progress Flags.
constexpr int FLAG_ITEM_USED = 1 << 4;
constexpr int FLAG_KILLED = 1 << 5;
constexpr int FLAG_CRYSTALS = 0xF;	// bit n: the crystal of Monsters[n]

constexpr int MAX_MONSTERS = 4;
constexpr int MAX_TAKEN_ITEMS = 4;

struct Area
{
	int Field;
	int MinX, MaxX, MinZ, MaxZ;	// world units >> FLOATNS
};

struct Quest
{
	int Id;						// the original quest id, 0x100..0x114
	int Chain;
	int GiverNpc;				// NPC class key (*gyegeup, wPlayClass[0]) that offers it
	int ReporterNpc;			// and the one it is reported to
	int Kind;					// Objective
	int Monsters[MAX_MONSTERS];	// ClassCode, 0 ends the list
	int Count;
	int Field;					// kills count only in this field; -1 anywhere
	int Seconds;				// time limit, 0 for none
	DWORD AcceptItem;			// given on accepting
	DWORD ObjectiveItem;		// given when the kills are done (OBJECTIVE_KILL, OBJECTIVE_DROP)
	DWORD CrystalItems[MAX_MONSTERS];	// OBJECTIVE_CRYSTALS: the crystal of each monster
	Area UseArea;				// OBJECTIVE_USE, OBJECTIVE_USE_AND_KILL
	int ExpPercent;				// the report's experience: this percent of the cost of the chain's level
	int ElitePoints;
	int StatePoints;			// sets STATE_POINT_QUEST_BIT in dwLevelQuestLog
	DWORD RewardItem;
	DWORD ReportItems[MAX_TAKEN_ITEMS];	// taken back by the report
};

constexpr int QUEST_COUNT = 21;
constexpr int FIRST_QUEST_ID = 0x100;
constexpr int DROP_PER_MILLE = 51;		// rand()%1000 <= 50
constexpr int CHAIN_LEVEL[CHAIN_COUNT] = { 106 , 110 , 114 };
constexpr DWORD QUEST_LOG_MASK = 0xFFFFF800;		// the completed bits in dwElementaryQuestLog
constexpr DWORD STATE_POINT_QUEST_BIT = 0x10000000;	// dwLevelQuestLog: +10 state points from level 114
constexpr int STATE_POINT_QUEST_LEVEL = 114;
constexpr int STATE_POINT_QUEST_POINTS = 10;

constexpr int NPC_FORCE_MASTER = 1006;
constexpr int NPC_DERIK = 1012;
constexpr int NPC_RAY = 1013;
constexpr int NPC_SALON = 2200;
constexpr int NPC_NEWTER = 2201;
constexpr int NPC_WANDERING_SOUL = 2300;
constexpr int NPC_CELINA = 2301;

constexpr int FIELD_ICE1 = 31;
constexpr int FIELD_SECRET_LAB = 46;
constexpr int FIELD_ANCIENT_WEAPON = 48;

// Quest items (QT127..QT143) and the Dragon Crystal reward.
constexpr DWORD CURSED_RING = sinQT1 | sin27;
constexpr DWORD MAGIC_CRYSTAL = sinQT1 | sin28;
constexpr DWORD ENGAGEMENT_RING = sinQT1 | sin29;
constexpr DWORD QUESTIONABLE_DOCUMENT = sinQT1 | sin30;
constexpr DWORD SALON_REPORT = sinQT1 | sin31;
constexpr DWORD UNSTABLE_CRYSTAL = sinQT1 | sin32;
constexpr DWORD DESTRUCTION_BOMB = sinQT1 | sin33;
constexpr DWORD CONCENTRATED_SOUL = sinQT1 | sin36;
constexpr DWORD DEMON_CRYSTAL_TSOLDIER = sinQT1 | sin37;
constexpr DWORD DEMON_CRYSTAL_TELITE = sinQT1 | sin38;
constexpr DWORD DEMON_CRYSTAL_ACERO = sinQT1 | sin39;
constexpr DWORD DEMON_CRYSTAL_CHALYBS = sinQT1 | sin40;
constexpr DWORD DEMON_SOUL = sinQT1 | sin41;
constexpr DWORD MAGIC_JAIL = sinQT1 | sin42;
constexpr DWORD SECRET_DOCUMENT = sinQT1 | sin43;
constexpr DWORD DRAGON_CRYSTAL = sinGP1 | sin41;

enum Action : int
{
	ACTION_ACCEPT = 1,			// at the giver
	ACTION_REPORT,				// at the reporter
	ACTION_USE_ITEM,			// the quest item used inside its area
};

enum Event : int
{
	EVENT_REFUSED = 0,			// the request did not fit; the progress and log are the server's
	EVENT_ACCEPTED,
	EVENT_KILL,
	EVENT_CRYSTAL,
	EVENT_OBJECTIVE_DONE,
	EVENT_ITEM_USED,
	EVENT_EXPIRED,
	EVENT_REPORTED,
};

// Saved in sGAME_SAVE_INFO (the server writes it on every save) and sent in every reply.
struct Progress
{
	int Quest;					// quest id, 0 for none
	int State;
	int Kills;
	int Flags;
	int SecondsLeft;
};
static_assert(sizeof(Progress) == 20, "Progress is stored in the save record reserve");

// The server's copy (rsPLAYINFO::spEliteQuest).
struct Session
{
	Progress Quest;
	DWORD Log;					// completed bits (QUEST_LOG_MASK)
	bool StatePointBonus;		// STATE_POINT_QUEST_BIT
	std::uint32_t Deadline;		// dwPlayServTime at which a timed objective ends
	bool Loaded;				// this connection loaded the record its saves write to
};

// smTRANSCODE_ELITE_QUEST (client: Message is an Action, Quest the quest id) and _STATE (server: Message is an Event).
struct TRANS_ELITE_QUEST
{
	int size;
	int code;
	int Message;
	int Quest;
	Progress Current;
	DWORD Log;
	std::int64_t Exp;			// EVENT_REPORTED: experience added
};

const Quest *FindQuest( int id );
const Quest &QuestAt( int index );
int QuestIndex( int id );
DWORD CompletedBit( int id );
bool IsCompleted( DWORD log , int id );
// The next quest of the chain the log has not completed; nullptr when the chain is done.
const Quest *NextQuest( int chain , DWORD log );
// Whether the character may accept this quest now.
bool CanAccept( const Quest &quest , int level , DWORD log , const Progress &progress );
// Whether a kill of this monster in this field moves the objective.
bool CountsKill( const Quest &quest , const Progress &progress , int monsterCode , int field );
// OBJECTIVE_CRYSTALS: the index of the monster's crystal still missing, -1 otherwise.
int MissingCrystal( const Quest &quest , const Progress &progress , int monsterCode );
bool ObjectiveMet( const Quest &quest , const Progress &progress );
bool InsideUseArea( const Quest &quest , int field , int x , int z );
// Elite skill points of the completed chains reached at this level (record.cpp's elite pool).
int ElitePoints( int level , DWORD log );
// A saved progress made consistent with the log: unknown or completed quests drop.
Progress Restore( const Progress &saved , DWORD log );
} // namespace Priston::EliteQuest
