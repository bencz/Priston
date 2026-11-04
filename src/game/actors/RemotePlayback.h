#pragma once

namespace Priston::Game
{
// Paces a remote actor's playback: its PlayBuff entries, one tick of motion each, against the packets that fill them.
// The server sends a monster's motion every 64 ticks and runs its ticks in bursts of 100 ms, so packets come early or
// late by several ticks. The actor plays an entry a tick and catches up only down to a margin, so a late packet finds
// entries still waiting: a run of up to kLateMost starved ticks was a late packet and widens the margin by its length,
// kCalmWindows windows without one narrow it by a tick, and when the fewest entries waiting over a window of
// kWindowTicks stayed above the margin the actor plays that surplus off at one extra entry every kCatchUpEvery ticks.
// Zeroed, it is a new actor's.
struct RemotePlaybackPace
{
	static constexpr int kMarginLeast = 10;
	static constexpr int kMarginMost = 48;
	static constexpr int kLateMost = 32;
	static constexpr int kWindowTicks = 128;
	static constexpr int kCalmWindows = 4;
	static constexpr int kCatchUpEvery = 4;
	// The most entries left waiting when a packet lands: the ring holds 256 and a packet adds up to 64.
	static constexpr int kMostWaiting = 160;

	int widening;
	int fewest;
	int windowTicks;
	int calmWindows;
	int starved;
	int surplus;
	bool late;

	// A tick with no entry waiting.
	void Starve();
	// The entries a tick plays (1 or 2), given the entries waiting (at least 1).
	int Entries( int waiting );
	int Margin() const { return kMarginLeast+widening; }
	// The playback count once a packet ends the buffer at end: at most kMostWaiting entries behind it.
	static int Guard( int count , int end );

  private:
	void Observe( int waiting );
};
} // namespace Priston::Game
