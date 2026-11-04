#include "game/actors/RemotePlayback.h"

#include <algorithm>

namespace Priston::Game
{
void RemotePlaybackPace::Observe( int waiting )
{
	fewest = windowTicks==0 ? waiting : std::min( fewest , waiting );
	if ( ++windowTicks<kWindowTicks )
		return;
	surplus = std::max( 0 , fewest-Margin() );
	calmWindows = late ? 0 : calmWindows+1;
	if ( calmWindows>=kCalmWindows && widening>0 ) {
		--widening;
		calmWindows = 0;
	}
	late = false;
	windowTicks = 0;
}

void RemotePlaybackPace::Starve()
{
	++starved;
	Observe( 0 );
}

int RemotePlaybackPace::Entries( int waiting )
{
	if ( starved>0 ) {
		if ( starved<=kLateMost ) {
			widening = std::min( widening+starved , kMarginMost-kMarginLeast );
			late = true;
		}
		starved = 0;
	}
	Observe( waiting );
	if ( surplus>0 && waiting>=2 && windowTicks%kCatchUpEvery==0 ) {
		--surplus;
		return 2;
	}
	return 1;
}

int RemotePlaybackPace::Guard( int count , int end )
{
	return std::max( count , end-kMostWaiting );
}
} // namespace Priston::Game
