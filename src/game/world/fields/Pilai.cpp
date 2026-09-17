#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Pilai.h"

namespace Priston::Game::World::Fields {
void ConfigurePilai(int& cnt)
{
	cnt = 21;
	sField[cnt].SetName( "forever-fall\\pilai.ASE" , "pilai" );
	sField[cnt].State			= FIELD_STATE_VILLAGE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FILAI;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	//sField[cnt].SetCenterPos( 2301 , 75093 );
	sField[cnt].SetCenterPos( 2981 , 75486 );

	sField[cnt].AddStartPoint( 2287 , 74131 );
	sField[cnt].AddStartPoint( 3547 , 75500 );

	sField[cnt].AddStageObject( "forever-fall\\piani-01.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-02.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-03.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-04.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-05.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-06.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-07.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-08.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-09.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-10.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-11.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-12.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-13.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-14.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-15.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-16.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-17.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-18.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-19.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-20.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-21.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-22.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-23.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-24.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-25.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-26.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-27.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-28.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-29.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-30.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-31.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-32.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-33.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-34.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-35.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-36.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-37.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-38.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-39.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-40.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-41.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-42.ase" );
	sField[cnt].AddStageObject( "forever-fall\\piani-43.ase" );


#ifdef	WORLDCUP_FIELD
	////////////////////////////////////////////////////////////
	sField[cnt].AddStageObject( "forever-fall\\ani_world01.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\ani_world02.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\ani_world03.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\ani_world04.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\ani_world05.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\ani_world06.ASE" );
	////////////////////////////////////////////////////////////
#endif


	sField[cnt].AddWarpGate( 2000 , 72907 , 474 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , 1958, 70922, 536 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 1;	//특수효과

	sField[cnt].AddAmbientPos( 3557, 613,  75494 , 20 , 9 );				//효과음 ( 종 )
	sField[cnt].AddAmbientPos( 2256, 745,  78247 , 50 , 6 );				//효과음 ( 텔레포트 )
	sField[cnt].AddAmbientPos( 2066, 463,  73782 , 0 , 5 );					//효과음 ( 깃털수정 )
	sField[cnt].AddAmbientPos( 3032, 554,  73674 , 10 , 4 );				//효과음 ( 물 )
	sField[cnt].AddAmbientPos( 2246, 554,  76696 , 0 , 14 );				//효과음 ( 작은 굴러가는 소리 )

	sField[cnt].AddAmbientPos( 2531, 544,  74955, 30 , 12 );				//효과음 ( 큰 바람개비 )
	sField[cnt].AddAmbientPos( 2034, 544,  74921, 30 , 12 );				//효과음 ( 큰 바람개비 )

	sField[cnt].AddAmbientPos( 934 ,  542 , 73886  ,0 , 17 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( 3851 , 492 , 74639  ,0 , 17 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( 3326 , 666 , 76387  ,0 , 17 );				//효과음 ( 풍차 )

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 2245 , 78259 , 745 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 2252, 78041, 754 );				// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 


}
}
