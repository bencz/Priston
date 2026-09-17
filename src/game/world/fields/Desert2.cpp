#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Desert2.h"

namespace Priston::Game::World::Fields {
void ConfigureDesert2(int& cnt)
{
	cnt = 10;
	sField[cnt].SetName( "desert\\De-2.ase" , "De-2" );
	sField[cnt].State			= FIELD_STATE_DESERT;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DESERT;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDESERT;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 15887 , -11161 );
	sField[cnt].AddStartPoint( 11859 , -11257 );
	sField[cnt].AddStartPoint( 16169 , -12768 );
	
	//Desert 3
}
}
