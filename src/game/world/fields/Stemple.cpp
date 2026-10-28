#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Stemple.h"

namespace Priston::Game::World::Fields {
void ConfigureStemple(int& cnt)
{
	cnt = 50;

	sField[cnt].SetName( "SeaA\\Stemple.ASE", "Stemple" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -28284, 27144 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddWarpGate( -29805, 16913, 853, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[49], -23811, 7571, 859 );
	sField[cnt].AddWarpOutGate( &sField[49], -22092, 7587, 859 );
}
}
