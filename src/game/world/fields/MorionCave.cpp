#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/MorionCave.h"

namespace Priston::Game::World::Fields {
void ConfigureMorionCave(int& cnt)
{
	cnt = 25;
	sField[cnt].SetName( "cave\\Mcave.ase" , "Mcave" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;

	sField[cnt].SetCenterPos( 119966 , 35466 );

	sField[cnt].AddStartPoint( 119320 , 35680 );
	sField[cnt].AddStartPoint( 124380 , 33260 );

	sField[cnt].AddWarpGate( 124391 , 32913, 37 , 80 , 32 );					//입구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 158543, 19557 , 290 );			//어둠신전 출구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 65;		//레벨제한 ( 65 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+1];

	//sField[cnt].AddWarpOutGate( &sField[cnt-1] , 125566, 24825 ,480 );			//버섯동굴 출구

	sField[cnt].AddWarpGate( 118808 , 35686, 520 , 80 , 32 );					//입구 - 가을숲
	sField[cnt].AddWarpOutGate( &sField[18] , -6056 , 43245 , 787 );			//가을숲 출구

	sField[cnt].AddStageObject( "cave\\Mcave_ani01.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani02.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani03.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani04.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani05.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani06.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani07.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani08.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani09.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani10.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani11.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani12.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani13.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani14.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani15.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani16.ASE" );
	sField[cnt].AddStageObject( "cave\\Mcave_ani17.ASE" );

	
}
}
