#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ruin4.h"

namespace Priston::Game::World::Fields {
void ConfigureRuin4(int& cnt)
{
	cnt = 4;
	sField[cnt].SetName( "Ruin\\ruin-4.ase" , "ruin-4" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN1;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN1;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN1;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 1384, -918 );
	sField[cnt].AddStartPoint( 2578 , -5124 );
	sField[cnt].AddStartPoint( 1873 , 3060 );
	sField[cnt].AddGate( &sField[cnt+1] , 410 , 4902 , 0 );

	//Ruin 3
}
}
