#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/actors/RemotePlayback.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using Priston::Game::RemotePlaybackPace;

namespace
{
void Require( bool condition , const std::string &message )
{
	if ( !condition ) throw std::runtime_error( message );
}

constexpr int kWalk = 1;
constexpr int kAttack = 2;
// A monster's step (four ticks) carries it 8 units; its walk cycle starts over every ten steps.
constexpr int kStepUnits = 8*fONE;
constexpr int kCycleSteps = 10;
constexpr DWORD kWalkFrame = 1600;
constexpr DWORD kAttackFrame = 8000;

smMODELINFO Model{};

// A monster walking east, recorded a step at a time as the server records it, sent sixteen steps a packet; from
// attackFrom on it attacks where it stands.
struct Walker
{
	smMOTIONINFO walking{};
	smCHAR monster{};
	int steps = 0;
	int attackFrom = -1;

	Walker()
	{
		walking.State = CHRMOTION_STATE_WALK;
		monster.MotionInfo = &walking;
		monster.OnStageField = -1;
		monster.smCharInfo.State = smCHAR_STATE_ENEMY;
		monster.smCharInfo.Life[0] = monster.smCharInfo.Life[1] = 100;
	}

	char *Packet()
	{
		for ( int i=0;i<16;i++,steps++ ) {
			smPLAYBUFF &entry = monster.PlayBuff[steps&PLAYBUFF_MASK];
			entry = {};
			const bool attacking = attackFrom>=0 && steps>=attackFrom;
			entry.x = ( attacking ? attackFrom : steps )*kStepUnits;
			entry.frame = attacking ? kAttackFrame+static_cast<DWORD>( steps-attackFrom )*320 :
				kWalkFrame+static_cast<DWORD>( steps%kCycleSteps )*320;
			entry.angle[1] = ANGLE_90;
			entry.angle[3] = static_cast<short>( attacking ? kAttack : kWalk );
			for ( short &item : entry.wStickItems ) item = -1;
		}
		monster.PlayBuffCnt = steps;
		monster.MakeTransPlayData( monster.srTransBuff , 0x10 , 4 );
		return monster.srTransBuff;
	}
};

void SetUpModel()
{
	Model.MotionInfo[kWalk].State = CHRMOTION_STATE_WALK;
	Model.MotionInfo[kWalk].StartFrame = kWalkFrame/160;
	Model.MotionInfo[kWalk].EndFrame = kWalkFrame/160+kCycleSteps*2;
	Model.MotionInfo[kWalk].Repeat = TRUE;
	Model.MotionInfo[kAttack].State = CHRMOTION_STATE_ATTACK;
	Model.MotionInfo[kAttack].StartFrame = kAttackFrame/160;
	Model.MotionInfo[kAttack].EndFrame = kAttackFrame/160+200;
}

// The monster as a client sees it, receiving its packets with a current player of its own.
struct Seen
{
	smCHAR self{};
	smCHAR actor{};

	explicit Seen( Walker &walker )
	{
		self.OnStageField = -1;
		actor.smMotionInfo = &Model;
		actor.MotionInfo = &walker.walking;
		actor.smCharInfo.State = smCHAR_STATE_ENEMY;
		actor.OnStageField = -1;
	}

	void Receive( char *packet )
	{
		smCHAR *const previous = lpCurPlayer;
		lpCurPlayer = &self;
		actor.RecvPlayData2( packet );
		lpCurPlayer = previous;
	}
};

// A monster's packets rebuild its walk one entry a tick: sixty-four entries for its sixty-four ticks, the same distance
// each, across its walk cycle's restarts and from one packet to the next.
void TestSeamlessWalk()
{
	static Walker walker;
	static Seen seen( walker );
	constexpr int kPackets = 3;
	for ( int packet=0;packet<kPackets;packet++ )
		seen.Receive( walker.Packet() );
	const smCHAR &actor = seen.actor;
	const int entries = actor.PlayBuffPosi_End;
	std::cout << "Remote playback: " << kPackets << " packets made " << entries << " entries\n";
	Require( entries==64*kPackets-4 , "the packets do not make an entry a tick" );
	for ( int i=1;i<entries;i++ ) {
		const int moved = actor.PlayBuff[i&PLAYBUFF_MASK].x-actor.PlayBuff[(i-1)&PLAYBUFF_MASK].x;
		Require( moved==kStepUnits/4 , "entry " + std::to_string( i ) + " moved " + std::to_string( moved ) +
			" units instead of a tick's " + std::to_string( kStepUnits/4 ) );
	}
	seen.actor.ReleaseHeldPlayKey();
	Require( actor.PlayBuffPosi_End==entries+1 && actor.PlayBuff[entries&PLAYBUFF_MASK].x==( 16*kPackets-1 )*kStepUnits ,
		"a stream that stops does not end on its last key" );
}

// The ticks before a change of motion step the old motion: no entry of the walk carries a frame of the attack, which
// starts on its own key.
void TestMotionChange()
{
	static Walker walker;
	static Seen seen( walker );
	walker.attackFrom = 20;
	for ( int packet=0;packet<2;packet++ )
		seen.Receive( walker.Packet() );
	const smCHAR &actor = seen.actor;
	int attackStart = -1;
	for ( int i=0;i<actor.PlayBuffPosi_End && attackStart<0;i++ ) {
		const smPLAYBUFF &entry = actor.PlayBuff[i&PLAYBUFF_MASK];
		if ( entry.angle[3]==kAttack ) attackStart = i;
		else Require( entry.frame>=smPLAYBUFF_FRAME_NONE || entry.frame<kAttackFrame ,
			"walk entry " + std::to_string( i ) + " carries the attack's frame" );
	}
	Require( attackStart==20*4 && actor.PlayBuff[attackStart&PLAYBUFF_MASK].frame==kAttackFrame &&
		actor.PlayBuff[(attackStart-1)&PLAYBUFF_MASK].frame==( smPLAYBUFF_FRAME_NONE|80 ) ,
		"the attack does not start on its own tick" );
}

// Packets nobody plays leave at most RemotePlaybackPace::kMostWaiting entries waiting.
void TestBacklogGuard()
{
	static Walker walker;
	static Seen seen( walker );
	for ( int packet=0;packet<5;packet++ )
		seen.Receive( walker.Packet() );
	Require( seen.actor.PlayBuffPosi_End-seen.actor.PlayBuffCnt==RemotePlaybackPace::kMostWaiting ,
		"a backlog past the ring's margin is kept" );
}

// The actor plays its entries a tick at a time, two at a time while it plays off a surplus, and once the stream stops
// it ends on the stream's last key.
void TestPlayedTicks()
{
	static Walker walker;
	static Seen seen( walker );
	smLib3d::Asset skeleton;
	skeleton.nodes.resize( 1 );
	skeleton.nodes[0].name = "Bip01";
	auto model = std::make_shared<Priston::Assets::CharacterModel>();
	model->model = std::make_shared<const smLib3d::Model>( std::move( skeleton ) );
	smCHAR &actor = seen.actor;
	actor.SetModels( model );
	actor.Flag = TRUE;
	actor.ActionPattern = 99;
	actor.MotionInfo = &Model.MotionInfo[kWalk];
	actor.frame = kWalkFrame;
	for ( int packet=0;packet<2;packet++ )
		seen.Receive( walker.Packet() );
	int doubled = 0;
	for ( int tick=0;tick<260;tick++ ) {
		if ( tick==64 ) seen.Receive( walker.Packet() );
		smCHAR *const previous = lpCurPlayer;
		lpCurPlayer = &seen.self;
		const int before = actor.PlayBuffCnt;
		actor.Main();
		lpCurPlayer = previous;
		doubled += actor.PlayBuffCnt-before==2 ? 1 : 0;
		if ( tick==9 )
			Require( actor.PlayBuffCnt==10 && actor.pX==actor.PlayBuff[9].x , "the actor does not play an entry a tick" );
	}
	std::cout << "Remote playback: " << doubled << " ticks played two entries\n";
	Require( doubled>0 , "the actor never plays off its surplus" );
	Require( actor.PlayBuffCnt==actor.PlayBuffPosi_End && actor.pX==( 16*3-1 )*kStepUnits ,
		"the stopped stream does not end on its last key" );
}

// Plays a stream of packets of 64 entries, one every 64 ticks, landing late by up to lateness ticks, and counts the ticks
// the actor stood without an entry after the first ten seconds, the entries it played twice and the most left waiting.
struct Played
{
	int starved = 0;
	int doubled = 0;
	int mostWaiting = 0;
	int latestWaiting = 0;
};

Played Play( int lateness , int ticks , int burstAt = -1 )
{
	RemotePlaybackPace pace{};
	std::uint32_t seed = 12345;
	const auto random = [&seed]( int range ) {
		seed = seed*1664525u+1013904223u;
		return static_cast<int>( ( seed>>8 )%static_cast<std::uint32_t>( range+1 ) );
	};
	std::vector<int> arrivals;
	for ( int packet=0;packet*64<ticks+64;packet++ )
		arrivals.push_back( packet*64+random( lateness ) );
	if ( burstAt>=0 )
		for ( int &arrival : arrivals )
			if ( arrival>=burstAt && arrival<burstAt+64*2 ) arrival = burstAt+64*2;
	Played played;
	int waiting = 0 , next = 0;
	for ( int tick=0;tick<ticks;tick++ ) {
		while ( next<static_cast<int>( arrivals.size() ) && arrivals[next]<=tick ) {
			waiting += 64;
			++next;
		}
		const bool counted = tick>=700;
		if ( waiting==0 ) {
			pace.Starve();
			played.starved += counted ? 1 : 0;
			continue;
		}
		const int entries = pace.Entries( waiting );
		played.doubled += counted && entries==2 ? 1 : 0;
		waiting -= entries;
		if ( counted ) played.mostWaiting = std::max( played.mostWaiting , waiting );
		played.latestWaiting = waiting;
	}
	return played;
}

// Packets late by up to 110 ms (the server's 100 ms bursts): after the first seconds the actor never stands for want
// of an entry, catches up a tick at a time, and keeps no more than a packet and its margin in hand.
void TestJitter()
{
	const Played played = Play( 8 , 70*600 );
	std::cout << "Remote playback: " << played.starved << " starved ticks, " << played.doubled << " doubled, at most " <<
		played.mostWaiting << " waiting\n";
	Require( played.starved==0 , "packets late by the server's bursts starve the actor" );
	Require( played.doubled<70*600/100 , "the actor plays too many entries twice" );
	Require( played.mostWaiting<=64+RemotePlaybackPace::kMarginMost , "the actor falls behind its packets" );
}

// Two packets held up and landing with the third: the actor plays the backlog off a tick at a time instead of dropping it,
// and is back within a packet and its margin of the stream a minute later.
void TestBacklog()
{
	const Played played = Play( 8 , 70*90 , 70*20 );
	std::cout << "Remote playback: after a backlog " << played.latestWaiting << " waiting\n";
	Require( played.latestWaiting<=64+RemotePlaybackPace::kMarginMost , "a backlog is not played off" );
	Require( RemotePlaybackPace::Guard( 10 , 10+RemotePlaybackPace::kMostWaiting+30 )==10+30 &&
		RemotePlaybackPace::Guard( 10 , 100 )==10 , "the backlog guard" );
}

// A late packet widens the margin by its lateness; calm windows narrow it a tick at a time; a long silence is a stream
// that stopped, not a late packet.
void TestMargin()
{
	RemotePlaybackPace pace{};
	for ( int i=0;i<5;i++ ) pace.Starve();
	pace.Entries( 64 );
	Require( pace.Margin()==RemotePlaybackPace::kMarginLeast+5 , "a late packet does not widen the margin" );
	for ( int tick=0;tick<RemotePlaybackPace::kWindowTicks*( RemotePlaybackPace::kCalmWindows+1 );tick++ ) pace.Entries( 100 );
	Require( pace.Margin()==RemotePlaybackPace::kMarginLeast+4 , "calm windows do not narrow the margin" );
	for ( int i=0;i<RemotePlaybackPace::kLateMost+1;i++ ) pace.Starve();
	pace.Entries( 64 );
	Require( pace.Margin()==RemotePlaybackPace::kMarginLeast+4 , "a stopped stream widened the margin" );
}
} // namespace

int RunRemotePlaybackTests()
{
	SetUpModel();
	TestSeamlessWalk();
	TestMotionChange();
	TestBacklogGuard();
	TestPlayedTicks();
	TestJitter();
	TestBacklog();
	TestMargin();
	std::cout << "Remote actors play their packets without seams, stops or skips.\n";
	return 0;
}
