#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ruin3.h"

namespace Priston::Game::World::Fields {
void ConfigureRuin3(int& cnt)
{
	cnt = 5;
	sField[cnt].SetName( "Ruin\\ruin-3.ase" , "ruin-3" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN1;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN1;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN1;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 4953 , 10922 );
	sField[cnt].AddStartPoint( 875 , 7910 );
	sField[cnt].AddStartPoint( 1576 , 14307 );
	sField[cnt].AddGate( &sField[cnt+1] , 3051 , 16124 , 0 );


	//Ruin 2
}
}
