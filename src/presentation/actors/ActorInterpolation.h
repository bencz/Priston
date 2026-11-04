#pragma once

#include "platform/Types.h"

#include <chrono>

namespace Priston::Presentation
{
// Drawing between the 14 ms logic ticks. The simulation advances the actors by whole ticks, while the display shows
// frames at its own rate, so a frame drew one tick's motion or two (at 60 Hz one frame in five jumped two ticks) and
// walking juddered. Before each tick CaptureActorTick keeps every actor's position, facing and animation frame; while
// a frame is drawn an InterpolatedActors scope shows each actor between that capture and its current tick, then
// restores the tick's values, so the simulation, the server's data and the gameplay queries (attack points, sockets)
// see only whole ticks.
void CaptureActorTick();

// The 14 ms logic ticks on a precise clock. GetTickCount moves in steps of 15 or 16 ms on Windows, so frames ran no
// tick or two by turns and the share of the tick they drew jumped with the clock.
class TickSchedule
{
  public:
	using Clock = std::chrono::steady_clock;
	static constexpr Clock::duration kStep = std::chrono::milliseconds( 14 );
	static constexpr Clock::duration kLongestStall = std::chrono::seconds( 5 );

	// The ticks due by now, each moving the deadline a step. The first frame, and a frame over kLongestStall behind,
	// run none and start the schedule over at now.
	int Due( Clock::time_point now );
	// The share of the last tick a frame drawn at now shows: 0 its start, 1 its end.
	float Share( Clock::time_point now ) const;

  private:
	Clock::time_point deadline_{};
	bool started_ = false;
};

// The camera's yaw, pitch and distance as the player sets them, and the pitch and distance the view follows them with.
struct CameraPose
{
	int yaw , pitch , viewPitch;
	int distance , viewDistance;
};

// The camera before and after a tick; the last tick's change is what a frame draws a share of.
void CaptureCameraTick( const CameraPose &before , const CameraPose &after );
// The pose a frame drawn at share shows: the current one less the part of the last tick's change still to come.
CameraPose ShownCamera( const CameraPose &current , float share );

class InterpolatedActors
{
  public:
	explicit InterpolatedActors( float share );
	~InterpolatedActors();
	InterpolatedActors( const InterpolatedActors & ) = delete;
	InterpolatedActors &operator=( const InterpolatedActors & ) = delete;
};
} // namespace Priston::Presentation
