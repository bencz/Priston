#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ricarten.h"

namespace Priston::Game::World::Fields {
void ConfigureRicarten(int& cnt)
{
	cnt = 3;
	sField[cnt].SetName( "ricarten\\village-2.ase" , "village-2" );
	sField[cnt].State			= FIELD_STATE_VILLAGE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDAY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHT;
	sField[cnt].BackMusicCode	= BGM_CODE_TOWN2;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].HazeReduction	= 0.2f;
	// Ricarten stands in the clouds: a light mist of its own in the mornings.
	sField[cnt].MorningMist		= 0.8f;

	sField[cnt].AddStageObject( "ricarten\\v-ani01.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani02.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani03.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani04.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani05.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani06.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani07.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani08.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani09.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani10.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani11.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani12.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani13.ASE" );
	sField[cnt].AddStageObject( "ricarten\\v-ani14.ASE" );

#ifdef	WORLDCUP_FIELD
	////////////////////////////////////////////////////////////
	sField[cnt].AddStageObject( "ricarten\\world_ani01.ASE" );
	sField[cnt].AddStageObject( "ricarten\\world_ani02.ASE" );
	sField[cnt].AddStageObject( "ricarten\\world_ani03.ASE" );
	sField[cnt].AddStageObject( "ricarten\\world_ani04.ASE" );
	sField[cnt].AddStageObject( "ricarten\\world_ani05.ASE" );
	////////////////////////////////////////////////////////////
#endif

	sField[cnt].SetCenterPos( 2596 , -18738 );
	sField[cnt].AddStartPoint( 2592 , -18566 );
	sField[cnt].AddStartPoint( -1047 , -16973 );
/*
	sField[cnt].AddStartPoint( 2080 , -17550 );
	sField[cnt].AddStartPoint( 2917 , -17439 );
	sField[cnt].AddStartPoint( 2929 , -17439 );
	sField[cnt].AddStartPoint( 2929 , -16500 );
*/

	sField[cnt].AddWarpGate( 734 , -20119 , 312 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 822, -19956, 254 );				// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 
	sField[cnt].AddAmbientPos( -1006, 170,  -17835 , 80 , 27 );				//효과음 ( 상점앞 수레 )
	sField[cnt].AddAmbientPos( 2632, 321,  -17285 , 80 , 27 );				//효과음 ( 기계 풍차 )

	//Ruin 4
}
}
