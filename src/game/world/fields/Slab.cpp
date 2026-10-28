#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Slab.h"

namespace Priston::Game::World::Fields {
void ConfigureSlab(int& cnt)
{
	cnt = 46;

	sField[cnt].SetName( "Slab\\Slab.ASE", "Slab" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -11975, -62457 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddWarpGate( -12003, -54164, 374, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[48], 12795, -73112, 458 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[48];
	sField[cnt].AddWarpGate( -11973, -62662, 173, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[11], 29551, 2366, 826 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[11];
}
}
