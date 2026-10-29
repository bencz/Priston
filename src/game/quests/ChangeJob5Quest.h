#pragma once

#include "game/items/ItemConstants.h"

#include <cstdint>

// Tier-5 job change quest ("4th Rank-Up Test", SIN_QUEST_CODE_CHANGEJOB5). The server owns the progress and
// decides every step; the client mirrors the progress the server sends and only drives the dialogs.
namespace Priston::ChangeJob5Quest
{
enum State : int
{
	STATE_NONE = 0,
	STATE_HUNT1 = 1,
	STATE_HUNT1_DONE = 2,
	STATE_HUNT2 = 3,
	STATE_HUNT2_DONE = 4,
	STATE_HUNT3 = 5,
	STATE_HUNT3_DONE = 6,
	STATE_SEEK_HOSEAN = 7,
	STATE_FIGHTING = 8,
	STATE_WON = 9,
	STATE_GEM = 10,
};

// Client requests.
enum Action : int
{
	ACTION_START = 1,			// at the skill master: accept the test, the first hunt starts
	ACTION_REPORT_HUNT,			// at the skill master: the hunt is done, a Moon Stone is given
	ACTION_NEXT_STEP,			// at the skill master: the next hunt starts, or the player is sent to Hosean
	ACTION_ENTER_ARENA,			// at Hosean: the player is moved to the arena
	ACTION_SUMMON_HESTIAN,		// at Hosean in the arena
	ACTION_RETREAT,				// the player died in the arena or left the fight
	ACTION_TAKE_GEM,			// at Hosean after the win: the Moon Stones become the Gem of Hestian
	ACTION_RANK_UP,				// at the skill master with the Gem: ChangeJob 3 -> 4
};

// Server replies; every reply carries the whole progress.
enum Event : int
{
	EVENT_REFUSED = 0,			// the request did not fit the progress; the progress is the server's
	EVENT_HUNT_STARTED,
	EVENT_KILL,
	EVENT_HUNT_COMPLETE,
	EVENT_HUNT_EXPIRED,
	EVENT_STONE_GIVEN,
	EVENT_SENT_TO_HOSEAN,
	EVENT_ARENA_BUSY,
	EVENT_ARENA_ENTERED,
	EVENT_HESTIAN_SUMMONED,
	EVENT_WON,
	EVENT_LOST,
	EVENT_FIGHT_EXPIRED,		// lost because the fight time ran out
	EVENT_GEM_GIVEN,
	EVENT_RANKED_UP,
};

// Saved in sGAME_SAVE_INFO (the server writes it on every save) and sent in every reply.
struct Progress
{
	int State;
	int MonsterCode;			// ClassCode of the monster hunted in STATE_HUNT1/2/3
	int Kills;
	int SecondsLeft;			// time left of the hunt, or of the fight in STATE_FIGHTING
};
static_assert(sizeof(Progress) == 16, "Progress is stored in the save record reserve");

// The server's copy of a character's quest (rsPLAYINFO::spChangeJob5Quest).
struct Session
{
	Progress Quest;
	std::uint32_t Deadline;			// dwPlayServTime at which the running hunt or fight ends
	std::uint32_t ArenaNpcSerial;	// Hosean in the arena
	std::uint32_t HestianSerial;
	bool Loaded;					// this connection loaded the record its saves write the progress to
	bool ArenaReached;				// the fighter has been seen in the arena field
};

// smTRANSCODE_CHANGEJOB5_QUEST (client: Message is an Action) and _STATE (server: Message is an Event).
struct TRANS_CHANGEJOB5_QUEST
{
	int size;
	int code;
	int Message;
	Progress Quest;
};

constexpr int REQUIRED_LEVEL = 80;
constexpr int REQUIRED_CHANGE_JOB = 3;
constexpr int HUNT_COUNT = 3;
constexpr int HUNT_CHOICES = 3;
constexpr int HUNT_KILLS = 40;
constexpr int HUNT_SECONDS = 6300;
constexpr int FIGHT_SECONDS = 420;
constexpr int HOSEAN_NPC_CLASS = 2100;
constexpr int HESTIAN_LEVEL = 100;
constexpr int HESTIAN_MONSTER_CODE = 87;	// ClassCode, also her quest monster name
constexpr int HESTIAN_XETAN_LEVEL = 117;	// the Xetans she opens
constexpr std::uint32_t MOON_STONE = sinQT1 | sin25;
constexpr std::uint32_t GEM_OF_HESTIAN = sinQT1 | sin26;

// One of the three monsters of each hunt is drawn when the hunt starts (monster ClassCode).
constexpr int HUNT_MONSTERS[HUNT_COUNT][HUNT_CHOICES] = {
	{24, 35, 60},	// Iron Guard, Chain Golem, Spidertrooper
	{84, 88, 85},	// Dead Zone, Hyper Machine, Goblin Shaman
	{11, 36, 10},	// Grotesque, Dark Specter, Ratoo
};

// 0..2 for the hunt the state belongs to (running or done), -1 outside the hunts.
int HuntIndex( int state );
bool IsHunting( int state );
bool IsHuntMonster( int hunt , int monsterCode );
// The state a hunt starts in after ACTION_START (STATE_NONE) or ACTION_NEXT_STEP (a finished hunt); 0 otherwise.
int NextHuntState( int state );
bool CountsKill( const Progress &progress , int monsterCode );
bool HuntComplete( const Progress &progress );
// Accepts the test: ChangeJob 3, level 80 and every slot of tiers 1-4 learned (points of slots 1..16).
bool CanStart( int level , int changeJob , const std::uint8_t *skillPoints );
// A saved progress made consistent: unknown states drop the quest, a fight is lost by leaving the game.
Progress Restore( const Progress &saved );
} // namespace Priston::ChangeJob5Quest
