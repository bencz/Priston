#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Forest3.h"

namespace Priston::Game::World::Fields {
void ConfigureForest3(int& cnt)
{
	cnt = 0;

	//Forest 3
	sField[cnt].SetName( "forest\\fore-3.ase" , "fore-3" );
	sField[cnt].State			= FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDAY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHT;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;

	sField[cnt].AddStageObject( "forest\\3ani-01.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-02.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-03.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-04.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-05.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-06.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-07.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-08.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-09.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-10.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-11.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-12.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-13.ASE" );
	sField[cnt].AddStageObject( "forest\\3ani-14.ASE" );

	//sField[cnt].SetCenterPos( -10120 , -10640 );
	sField[cnt].SetCenterPos( -16419 , -7054 );
	sField[cnt].AddStartPoint( -10585 ,-11810 );
	sField[cnt].AddStartPoint( -13659 , -9753 );

	sField[cnt].AddWarpGate( -16638 , -6737, 267 , 64 , 32 );					//입구 - 버섯동굴
	sField[cnt].AddWarpOutGate( &sField[24] , 119112 , 26028 , 510 );			//버섯동굴 출구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 55;		//레벨제한 ( 55 )

	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+24];

	sField[cnt].AddGate( &sField[cnt+1] , -8508 , -10576 , 0 );

	sField[cnt].AddAmbientPos(  -13819 , 226, -8950, 100 , 15 );			//효과음 ( 물레방아 )

	//Forest 2
}
}
