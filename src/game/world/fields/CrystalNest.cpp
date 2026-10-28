#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/CrystalNest.h"

namespace Priston::Game::World::Fields {
void ConfigureCrystalNest(int& cnt)
{
	cnt = 52;

	sField[cnt].SetName( "CrystalNest\\CrystalNest.ASE", "CrystalNest" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 35235, -93821 );
	sField[cnt].AddStartPoint( 35235, -93821 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];
}
}
