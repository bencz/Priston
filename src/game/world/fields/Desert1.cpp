#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Desert1.h"

namespace Priston::Game::World::Fields {
void ConfigureDesert1(int& cnt)
{
	cnt = 8;
	sField[cnt].SetName( "desert\\De-1.ase" , "De-1" );
	sField[cnt].State			= FIELD_STATE_DESERT;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DESERT;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDESERT;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 15005 , -1421 );
	sField[cnt].AddStartPoint( 13306 , 2000 );
	sField[cnt].AddStartPoint( 13083 , -2249 );
	sField[cnt].AddGate( &sField[cnt+2] , 13466 , -5953 , 0 );
	sField[cnt].AddGate( &sField[cnt+1] , 20041 , -892 , 0 );
	

	//Navisko
}
}
