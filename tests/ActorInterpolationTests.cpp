#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "core/AngleTables.h"
#include "presentation/actors/ActorInterpolation.h"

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

void TestShare()
{
	Require( TickShare( 100 , 107 , 14 )==0.5f && TickShare( 100 , 114 , 14 )==0.0f && TickShare( 100 , 100 , 14 )==1.0f &&
		TickShare( 100 , 130 , 14 )==0.0f , "a frame's share of the tick" );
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
	TestShare();
	TestBetweenTicks();
	TestSnaps();
	TestDrawingKeepsItsOwnValues();
	std::cout << "Actors and the camera are drawn between ticks without changing the ticks.\n";
	return 0;
}
