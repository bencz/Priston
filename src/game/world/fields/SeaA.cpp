#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/SeaA.h"

namespace Priston::Game::World::Fields {
void ConfigureSeaA(int& cnt)
{
	cnt = 49;

	sField[cnt].SetName( "SeaA\\SeaA.ASE", "SeaA" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -19925, -3858 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];
	// AddStageObject keeps the pointer, so the names are literals.
	static const char* const objects[] = {
		"SeaA\\sea_ani01.ASE", "SeaA\\sea_ani02.ASE", "SeaA\\sea_ani03.ASE",
		"SeaA\\sea_ani04.ASE", "SeaA\\sea_ani05.ASE", "SeaA\\sea_ani06.ASE",
		"SeaA\\sea_ani07.ASE", "SeaA\\sea_ani08.ASE", "SeaA\\sea_ani09.ASE",
		"SeaA\\sea_ani10.ASE" };
	for( const char* object : objects )
		sField[cnt].AddStageObject( object );

	sField[cnt].AddWarpGate( -21970, -5959, 157, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[37], -14250, -1548, 196 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[37];
	const int stempleGates[][2] = { { -23511, 7571 }, { -22392, 7587 } };
	for( const auto& gate : stempleGates )
	{
		sField[cnt].AddWarpGate( gate[0], gate[1], 859, 64, 32 );
		sField[cnt].AddWarpOutGate( &sField[50], -29930, 17161, 828 );
		sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[50];
	}
}
}
