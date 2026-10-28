#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Swamp.h"

namespace Priston::Game::World::Fields {
void ConfigureSwamp(int& cnt)
{
	cnt = 47;

	sField[cnt].SetName( "swamp\\swamp.ASE" );
	sField[cnt].State			= FIELD_STATE_ACTION;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 4550, 42820 );
	sField[cnt].ActionCamera.FixPos.y = 44800;
	sField[cnt].ActionCamera.FixPos.z = 42440;
	sField[cnt].ActionCamera.LeftX = 4350;
	sField[cnt].ActionCamera.RightX = 8550;
}
}
