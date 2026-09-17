#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Forest1.h"

namespace Priston::Game::World::Fields {
void ConfigureForest1(int& cnt)
{
	cnt = 2;
	sField[cnt].SetName( "forest\\fore-1.ase" , "fore-1" );
	sField[cnt].State			= FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDAY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHT;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	//sField[cnt].AddStageObject( "ani\\ani.ase" );		//Å×½ºÆ®
	sField[cnt].SetCenterPos( 4184 , -11016 );
	sField[cnt].AddStartPoint( 1350 , -13672 );
	sField[cnt].AddStartPoint( 1761 , -10815 );
	sField[cnt].AddStartPoint( 4777 , -10916 );

	sField[cnt].AddGate( &sField[cnt+2] , 4844 , -6835 , 0 );
	sField[cnt].AddGate( &sField[cnt+1] , 2275 , -14828 , 0 );

	//Ricarten
}
}
