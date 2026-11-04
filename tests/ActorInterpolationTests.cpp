#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "core/AngleTables.h"
#include "presentation/actors/ActorInterpolation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace Priston::Presentation;

namespace
{
void Require( bool condition , const std::string &message )
{
	if ( !condition ) throw std::runtime_error( message );
}

struct Stage
{
	smCHAR *previous = lpCurPlayer;
	smCHAR player{};
	smMOTIONINFO walk{} , attack{};
	smCHAR &actor = chrOtherPlayer[5];

	Stage()
	{
		lpCurPlayer = &player;
		actor = smCHAR{};
		actor.Flag = TRUE;
		actor.dwObjectSerial = 77;
		actor.Angle.y = ANGLE_360-6;
		actor.frame = 1000;
		actor.MotionInfo = &walk;
		CaptureActorTick();
		// The tick: ten units east and twenty north, a turn of 12 across north, an animation step of 80.
		actor.pX = 10*fONE;
		actor.pZ = -20*fONE;
		actor.Angle.y = 6;
		actor.frame = 1080;
	}
	~Stage()
	{
		actor = smCHAR{};
		lpCurPlayer = previous;
	}
};

// The first frame starts the schedule; later frames run the ticks whose deadlines passed, and a stall of more than five
// seconds starts it over instead of running them all.
void TestSchedule()
{
	using namespace std::chrono;
	TickSchedule schedule;
	const TickSchedule::Clock::time_point start{ seconds( 100 ) };
	Require( schedule.Due( start )==0 && schedule.Share( start )==1.0f , "the first frame ran ticks" );
	Require( schedule.Due( start+milliseconds( 1 ) )==1 && schedule.Due( start+milliseconds( 14 ) )==0 &&
		schedule.Due( start+milliseconds( 43 ) )==3 , "the ticks do not follow their 14 ms deadlines" );
	Require( std::fabs( schedule.Share( start+microseconds( 49000 ) )-0.5f )<1e-4f , "a frame's share of the tick" );
	Require( schedule.Due( start+seconds( 6 ) )==0 && schedule.Due( start+seconds( 6 )+milliseconds( 1 ) )==1 ,
		"a stall's ticks were all run" );
}

// An actor walking a unit a tick, drawn at 60 Hz: each frame moves it 70/60 units, never a frame still and the next
// doubled as when the ticks followed a clock of 15.6 ms steps.
void TestSmoothWalk()
{
	using namespace std::chrono;
	smCHAR *previous = lpCurPlayer;
	smCHAR walker{};
	walker.Flag = TRUE;
	lpCurPlayer = &walker;
	TickSchedule schedule;
	const TickSchedule::Clock::time_point start{ seconds( 50 ) };
	schedule.Due( start );
	const float expected = static_cast<float>( fONE )*( 1000.0f/14.0f )/60.0f;
	float smallest = 1e9f , largest = 0.0f , last = 0.0f;
	for ( int frame = 1; frame<=600; frame++ ) {
		const auto now = start+duration_cast<TickSchedule::Clock::duration>( duration<double>( frame/60.0 ) );
		for ( int due = schedule.Due( now ); due>0; due-- ) {
			CaptureActorTick();
			walker.pX += fONE;
		}
		float shown;
		{
			const InterpolatedActors interpolated( schedule.Share( now ) );
			shown = static_cast<float>( walker.pX );
		}
		if ( frame>1 ) {
			smallest = std::min( smallest , shown-last );
			largest = std::max( largest , shown-last );
		}
		last = shown;
	}
	lpCurPlayer = previous;
	std::cout << "A 60 Hz walk moves " << smallest/fONE << " to " << largest/fONE << " units a frame\n";
	Require( smallest>expected*0.97f && largest<expected*1.03f , "the walk is not even from frame to frame" );
}

// The camera is drawn the same share of its last tick's turn, the short way round, and the frame's own changes stay.
void TestCamera()
{
	CaptureCameraTick( { ANGLE_360-8 , 100 , 90 , 300 , 280 } , { 8 , 116 , 98 , 312 , 292 } );
	const CameraPose half = ShownCamera( { 8 , 116 , 98 , 312 , 292 } , 0.5f );
	Require( half.yaw==0 && half.pitch==108 && half.viewPitch==94 && half.distance==306 && half.viewDistance==286 ,
		"the camera is not halfway through its tick" );
	const CameraPose done = ShownCamera( { 40 , 116 , 98 , 312 , 292 } , 1.0f );
	Require( done.yaw==40 && done.distance==312 , "the camera at the tick's end is not the current one" );
	CaptureCameraTick( { 8 , 116 , 98 , 312 , 292 } , { 8 , 116 , 98 , 312 , 292 } );
	Require( ShownCamera( { 20 , 116 , 98 , 312 , 292 } , 0.0f ).yaw==20 , "a still tick moved the camera" );
}

void TestBetweenTicks()
{
	Stage stage;
	{
		const InterpolatedActors shown( 0.5f );
		Require( stage.actor.pX==5*fONE && stage.actor.pZ==-10*fONE && stage.actor.Angle.y==0 && stage.actor.frame==1040 ,
			"the actor is not drawn halfway between its ticks" );
		stage.player.pX = 3;
	}
	Require( stage.actor.pX==10*fONE && stage.actor.pZ==-20*fONE && stage.actor.Angle.y==6 && stage.actor.frame==1080 ,
		"the tick's values did not come back after the frame" );
	Require( stage.player.pX==3 , "an actor without a captured tick was moved" );
}

void TestSnaps()
{
	{
		Stage stage;
		stage.actor.pX = 1000*fONE;
		const InterpolatedActors shown( 0.5f );
		Require( stage.actor.pX==1000*fONE && stage.actor.Angle.y==6 , "a warp was drawn on its way" );
	}
	{
		Stage stage;
		stage.actor.MotionInfo = &stage.attack;
		const InterpolatedActors shown( 0.5f );
		Require( stage.actor.pX==5*fONE && stage.actor.frame==1080 , "a new motion was blended with the old one" );
	}
	{
		Stage stage;
		stage.actor.dwObjectSerial = 78;
		const InterpolatedActors shown( 0.5f );
		Require( stage.actor.pX==10*fONE , "another actor in the slot took the old one's place" );
	}
}

void TestDrawingKeepsItsOwnValues()
{
	Stage stage;
	{
		const InterpolatedActors shown( 0.5f );
		stage.actor.Angle.y = 1234;
	}
	Require( stage.actor.Angle.y==1234 && stage.actor.pX==10*fONE , "a value the drawing set was overwritten" );
}
} // namespace

int RunActorInterpolationTests()
{
	TestSchedule();
	TestSmoothWalk();
	TestCamera();
	TestBetweenTicks();
	TestSnaps();
	TestDrawingKeepsItsOwnValues();
	std::cout << "Actors and the camera are drawn between ticks without changing the ticks.\n";
	return 0;
}
