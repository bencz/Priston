#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/FallGame.h"

namespace Priston::Game::World::Fields {
void ConfigureFallGame(int& cnt)
{
	cnt = 39;

	sField[cnt].SetName( "Fall_Game\\fall_game.ASE" );
	sField[cnt].State			= FIELD_STATE_ACTION;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 5800, 36747 );
	sField[cnt].AddStartPoint( 5800, 36795 );
	sField[cnt].AddStartPoint( 5830, 36764 );
	sField[cnt].AddStartPoint( 5800, 36736 );
	sField[cnt].ActionCamera.FixPos.y = 213140;
	sField[cnt].ActionCamera.FixPos.z = 36421;
	sField[cnt].ActionCamera.LeftX = 5583;
	sField[cnt].ActionCamera.RightX = 11483;
	// AddStageObject keeps the pointer, so the names are literals.
	static const char* const objects[] = {
		"Fall_Game\\chandelier-ani01.ASE", "Fall_Game\\chandelier-ani03.ASE", "Fall_Game\\chandelier-ani04.ASE",
		"Fall_Game\\chandelier-ani05.ASE", "Fall_Game\\chandelier-ani06.ASE", "Fall_Game\\chandelier-ani07.ASE",
		"Fall_Game\\chandelier-ani08.ASE", "Fall_Game\\chandelier-ani09.ASE", "Fall_Game\\chandelier-ani10.ASE",
		"Fall_Game\\chandelier-ani11.ASE", "Fall_Game\\chandelier-ani12.ASE", "Fall_Game\\chandelier-ani13.ASE",
		"Fall_Game\\chandelier-ani14.ASE", "Fall_Game\\chandelier-ani15.ASE", "Fall_Game\\chandelier-ani16.ASE",
		"Fall_Game\\chandelier-ani17.ASE", "Fall_Game\\chandelier-ani18.ASE", "Fall_Game\\chandelier-ani19.ASE" };
	for( const char* object : objects )
		sField[cnt].AddStageObject( object );
}
}
