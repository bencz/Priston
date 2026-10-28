#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/AncientW.h"

namespace Priston::Game::World::Fields {
void ConfigureAncientW(int& cnt)
{
	cnt = 48;

	sField[cnt].SetName( "ancientW\\ancientW.ASE", "AncientW" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	// AddStageObject keeps the pointer, so the names are literals.
	static const char* const objects[] = {
		"ancientW\\RotObj01.ASE", "ancientW\\RotObj02.ASE", "ancientW\\RotObj03.ASE",
		"ancientW\\RotObj04.ASE", "ancientW\\RotObj05.ASE", "ancientW\\RotObj06.ASE",
		"ancientW\\RotObj07.ASE", "ancientW\\RotObj08.ASE", "ancientW\\RotObj09.ASE",
		"ancientW\\RotObj10.ASE" };
	for( const char* object : objects )
		sField[cnt].AddStageObject( object );
	sField[cnt].SetCenterPos( 12795, -73112 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddWarpGate( 12796, -74250, 458, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[46], -11998, -55120, 393 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[46];
	const int nurwnGates[][3] = { { 12567, -53797, -87663 }, { 12695, -53794, -87664 },
		{ 12858, -53796, -87663 }, { 12982, -53801, -87664 } };
	for( const auto& gate : nurwnGates )
	{
		sField[cnt].AddWarpGate( gate[0], gate[1], 794, 64, 32 );
		sField[cnt].AddWarpOutGate( &sField[53], -11702, gate[2], 1411 );
		sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[53];
	}
}
}
