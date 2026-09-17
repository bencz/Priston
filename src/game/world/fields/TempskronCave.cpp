#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/TempskronCave.h"

namespace Priston::Game::World::Fields {
void ConfigureTempskronCave(int& cnt)
{
	cnt = 24;
	sField[cnt].SetName( "cave\\Tcave.ase" , "Tcave" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;

	sField[cnt].SetCenterPos( 120126 , 26064 );

	sField[cnt].AddStartPoint( 119319 , 26034 );
	sField[cnt].AddStartPoint( 125606 , 24541 );

	sField[cnt].AddWarpGate( 125581 , 25086, 480 , 80 , 32 );					//입구
	sField[cnt].AddWarpOutGate( &sField[cnt+2] , 158627, 20504 , 240 );			//어둠신전 출구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 65;		//레벨제한 ( 65 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+2];

	sField[cnt].AddWarpGate( 118869 , 26017, 538 , 80 , 32 );					//입구 - 숲
	sField[cnt].AddWarpOutGate( &sField[0] , -16490 , -6930 , 298 );			//숲 출구

	sField[cnt].AddStageObject( "cave\\Tcave_ani01.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani02.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani03.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani04.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani05.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani06.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani07.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani08.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani09.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani10.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani11.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani12.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani13.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani14.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani15.ase" );
	sField[cnt].AddStageObject( "cave\\Tcave_ani16.ase" );


}
}
