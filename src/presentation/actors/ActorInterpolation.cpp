#include "presentation/actors/ActorInterpolation.h"

#include "core/AngleTables.h"
#include "core/GameUnits.h"
#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "app/playmain.h"

#include <algorithm>
#include <cstdint>

namespace Priston::Presentation
{
namespace
{
// An actor that moved farther than this in a tick (world units) warped or was placed: it is shown at its tick.
constexpr std::int64_t kLargestTickMove = 64 * fONE;
// An animation that advanced more than this in a tick (frame units, 160 a keyframe) changed or restarted.
constexpr DWORD kLargestFrameStep = 4 * 320;

struct TickSample
{
	smCHAR *actor;
	DWORD serial;
	int x, y, z;
	int angleY;
	DWORD frame;
	const smMOTIONINFO *motion;
};

struct Shown
{
	smCHAR *actor;
	int x, y, z;
	int angleY;
	DWORD frame;
	int shownX, shownY, shownZ;
	int shownAngleY;
	DWORD shownFrame;
};

constexpr int kActors = OTHER_PLAYER_MAX + 1;
TickSample Samples[kActors];
int SampleCount = 0;
Shown Restore[kActors];
int RestoreCount = 0;

template<class Visit>
void ForEachActor( Visit visit )
{
	if ( lpCurPlayer && lpCurPlayer->Flag )
		visit( *lpCurPlayer );
	for ( int slot=Priston::Actors::ActorSlots::Next( 0 );slot<OTHER_PLAYER_MAX;slot=Priston::Actors::ActorSlots::Next( slot+1 ) )
		if ( chrOtherPlayer[slot].Flag && &chrOtherPlayer[slot]!=lpCurPlayer )
			visit( chrOtherPlayer[slot] );
}

int Between( int from , int to , float share )
{
	return from+static_cast<int>( static_cast<float>( to-from )*share );
}

// The turn from one angle to another the short way round.
int Turn( int from , int to )
{
	return ( ( to-from+ANGLE_180 )&ANGCLIP )-ANGLE_180;
}

CameraPose CameraTurn{};
} // namespace

void CaptureActorTick()
{
	SampleCount = 0;
	ForEachActor( []( smCHAR &actor ) {
		Samples[SampleCount++] = { &actor , actor.dwObjectSerial , actor.pX , actor.pY , actor.pZ , actor.Angle.y ,
			actor.frame , actor.MotionInfo };
	} );
}

int TickSchedule::Due( Clock::time_point now )
{
	if ( !started_ || now-deadline_>kLongestStall ) {
		started_ = true;
		deadline_ = now;
		return 0;
	}
	int due = 0;
	while ( deadline_<now ) {
		deadline_ += kStep;
		++due;
	}
	return due;
}

float TickSchedule::Share( Clock::time_point now ) const
{
	const float early = std::chrono::duration<float>( deadline_-now ).count()/std::chrono::duration<float>( kStep ).count();
	return std::clamp( 1.0f-early , 0.0f , 1.0f );
}

void CaptureCameraTick( const CameraPose &before , const CameraPose &after )
{
	CameraTurn = { Turn( before.yaw , after.yaw ) , Turn( before.pitch , after.pitch ) ,
		Turn( before.viewPitch , after.viewPitch ) , after.distance-before.distance , after.viewDistance-before.viewDistance };
}

CameraPose ShownCamera( const CameraPose &current , float share )
{
	const float remaining = 1.0f-std::clamp( share , 0.0f , 1.0f );
	const auto back = [remaining]( int value , int change ) {
		return value-static_cast<int>( static_cast<float>( change )*remaining );
	};
	return { back( current.yaw , CameraTurn.yaw )&ANGCLIP , back( current.pitch , CameraTurn.pitch )&ANGCLIP ,
		back( current.viewPitch , CameraTurn.viewPitch )&ANGCLIP , back( current.distance , CameraTurn.distance ) ,
		back( current.viewDistance , CameraTurn.viewDistance ) };
}

InterpolatedActors::InterpolatedActors( float share )
{
	RestoreCount = 0;
	for ( int i=0;i<SampleCount;i++ ) {
		const TickSample &sample = Samples[i];
		smCHAR &actor = *sample.actor;
		if ( !actor.Flag || actor.dwObjectSerial!=sample.serial ) continue;
		const std::int64_t dx = actor.pX-sample.x , dy = actor.pY-sample.y , dz = actor.pZ-sample.z;
		if ( dx*dx+dy*dy+dz*dz>kLargestTickMove*kLargestTickMove ) continue;

		Shown &shown = Restore[RestoreCount++];
		shown = { &actor , actor.pX , actor.pY , actor.pZ , actor.Angle.y , actor.frame , 0 , 0 , 0 , 0 , 0 };
		actor.pX = Between( sample.x , actor.pX , share );
		actor.pY = Between( sample.y , actor.pY , share );
		actor.pZ = Between( sample.z , actor.pZ , share );
		actor.Angle.y = ( sample.angleY+static_cast<int>( static_cast<float>( Turn( sample.angleY , actor.Angle.y ) )*share ) )&ANGCLIP;
		if ( actor.MotionInfo==sample.motion && actor.frame>=sample.frame && actor.frame-sample.frame<=kLargestFrameStep )
			actor.frame = sample.frame+static_cast<DWORD>( static_cast<float>( actor.frame-sample.frame )*share );
		shown.shownX = actor.pX;
		shown.shownY = actor.pY;
		shown.shownZ = actor.pZ;
		shown.shownAngleY = actor.Angle.y;
		shown.shownFrame = actor.frame;
	}
}

InterpolatedActors::~InterpolatedActors()
{
	// A value the drawing set itself (a debug camera turning the player) stays.
	for ( int i=0;i<RestoreCount;i++ ) {
		const Shown &shown = Restore[i];
		smCHAR &actor = *shown.actor;
		if ( actor.pX==shown.shownX ) actor.pX = shown.x;
		if ( actor.pY==shown.shownY ) actor.pY = shown.y;
		if ( actor.pZ==shown.shownZ ) actor.pZ = shown.z;
		if ( actor.Angle.y==shown.shownAngleY ) actor.Angle.y = shown.angleY;
		if ( actor.frame==shown.shownFrame ) actor.frame = shown.frame;
	}
	RestoreCount = 0;
}
} // namespace Priston::Presentation
