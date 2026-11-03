#pragma once

#include "platform/Types.h"

namespace Priston::Presentation
{
// Drawing between the 14 ms logic ticks. The simulation advances the actors by whole ticks, while the display shows
// frames at its own rate, so a frame drew one tick's motion or two (at 60 Hz one frame in five jumped two ticks) and
// walking juddered. Before each tick CaptureActorTick keeps every actor's position, facing and animation frame; while
// a frame is drawn an InterpolatedActors scope shows each actor between that capture and its current tick, then
// restores the tick's values, so the simulation, the server's data and the gameplay queries (attack points, sockets)
// see only whole ticks.
void CaptureActorTick();

// The share of the last tick a frame drawn at now shows: 0 its start, 1 its end, where nextDeadline is the time the
// next tick is due and step the tick's length (milliseconds).
float TickShare( DWORD now , DWORD nextDeadline , DWORD step );

class InterpolatedActors
{
  public:
	explicit InterpolatedActors( float share );
	~InterpolatedActors();
	InterpolatedActors( const InterpolatedActors & ) = delete;
	InterpolatedActors &operator=( const InterpolatedActors & ) = delete;
};
} // namespace Priston::Presentation
