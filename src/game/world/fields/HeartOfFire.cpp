#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/HeartOfFire.h"

namespace Priston::Game::World::Fields {
void ConfigureHeartOfFire(int& cnt)
{
	cnt = 51;

	sField[cnt].SetName( "HeartOfFire\\HeartOfFire.ASE", "HeartOfFire" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 28700, -74000 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddWarpGate( 27894, -75602, 1695, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[36], 32953, 50125, 1500 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[36];
}
}
