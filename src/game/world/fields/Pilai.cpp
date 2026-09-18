#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Pilai.h"

namespace Priston::Game::World::Fields {
void ConfigurePilai(int& cnt, bool destroyed)
{
	cnt = destroyed ? 47 : 21;
	sField[cnt].SetName(destroyed ? "forever-fall\\pilai.ASE" : "morion-peace\\pilai.ASE",
		destroyed ? "pilai" : "morion-pilai");
	if (!destroyed)
		lstrcpy(sField[cnt].szServerConfig, "morion-peace\\pilai.ASE");
	sField[cnt].ReservedForFutureUse = destroyed;
	sField[cnt].GuideMapSource = 21;
	sField[cnt].LimitLevel = destroyed ? 130 : 0;
	FieldLimitLevel_Table[cnt] = sField[cnt].LimitLevel;
	sField[cnt].State			= destroyed ? FIELD_STATE_RUIN : FIELD_STATE_VILLAGE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FILAI;
	sField[cnt].ServerCode		= destroyed ? PLAY_SERVER_CODE_EXTEND : PLAY_SERVER_CODE_MAIN;
	//sField[cnt].SetCenterPos( 2301 , 75093 );
	sField[cnt].SetCenterPos( 2981 , 75486 );

	sField[cnt].AddStartPoint( 2287 , 74131 );
	sField[cnt].AddStartPoint( 3547 , 75500 );

	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-01.ase" : "morion-peace\\piani-01.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-02.ase" : "morion-peace\\piani-02.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-03.ase" : "morion-peace\\piani-03.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-04.ase" : "morion-peace\\piani-04.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-05.ase" : "morion-peace\\piani-05.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-06.ase" : "morion-peace\\piani-06.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-07.ase" : "morion-peace\\piani-07.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-08.ase" : "morion-peace\\piani-08.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-09.ase" : "morion-peace\\piani-09.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-10.ase" : "morion-peace\\piani-10.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-11.ase" : "morion-peace\\piani-11.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-12.ase" : "morion-peace\\piani-12.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-13.ase" : "morion-peace\\piani-13.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-14.ase" : "morion-peace\\piani-14.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-15.ase" : "morion-peace\\piani-15.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-16.ase" : "morion-peace\\piani-16.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-17.ase" : "morion-peace\\piani-17.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-18.ase" : "morion-peace\\piani-18.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-19.ase" : "morion-peace\\piani-19.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-20.ase" : "morion-peace\\piani-20.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-21.ase" : "morion-peace\\piani-21.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-22.ase" : "morion-peace\\piani-22.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-23.ase" : "morion-peace\\piani-23.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-24.ase" : "morion-peace\\piani-24.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-25.ase" : "morion-peace\\piani-25.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-26.ase" : "morion-peace\\piani-26.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-27.ase" : "morion-peace\\piani-27.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-28.ase" : "morion-peace\\piani-28.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-29.ase" : "morion-peace\\piani-29.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-30.ase" : "morion-peace\\piani-30.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-31.ase" : "morion-peace\\piani-31.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-32.ase" : "morion-peace\\piani-32.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-33.ase" : "morion-peace\\piani-33.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-34.ase" : "morion-peace\\piani-34.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-35.ase" : "morion-peace\\piani-35.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-36.ase" : "morion-peace\\piani-36.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-37.ase" : "morion-peace\\piani-37.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-38.ase" : "morion-peace\\piani-38.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-39.ase" : "morion-peace\\piani-39.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-40.ase" : "morion-peace\\piani-40.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-41.ase" : "morion-peace\\piani-41.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-42.ase" : "morion-peace\\piani-42.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\piani-43.ase" : "morion-peace\\piani-43.ase");


#ifdef	WORLDCUP_FIELD
	////////////////////////////////////////////////////////////
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world01.ASE" : "morion-peace\\ani_world01.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world02.ASE" : "morion-peace\\ani_world02.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world03.ASE" : "morion-peace\\ani_world03.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world04.ASE" : "morion-peace\\ani_world04.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world05.ASE" : "morion-peace\\ani_world05.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\ani_world06.ASE" : "morion-peace\\ani_world06.ASE");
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
	if (!destroyed)
	{
		sField[cnt].AddWarpGate( 2245 , 78259 , 745 , 64 , 32 );					// 입구
		sField[cnt].AddWarpOutGate( &sField[cnt] , 2252, 78041, 754 );				// 출구
		sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과
	}


	for (int warp = 0; warp < sField[cnt].WarpGateCount; ++warp)
		sField[cnt].WarpGate[warp].LimitLevel = sField[cnt].LimitLevel;

}
}
