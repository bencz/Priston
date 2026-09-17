#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Office.h"

namespace Priston::Game::World::Fields {
void ConfigureOffice(int& cnt)
{
	cnt = 16;
	///////////////////////// 알까기 대국장 /////////////////////////
	sField[cnt].SetName( "room\\office.ase" , 0 );
	sField[cnt].State			= FIELD_STATE_ROOM;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( -200000 , 200000 );
	
	
}
}
