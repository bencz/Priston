#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/ForeverFall1.h"

namespace Priston::Game::World::Fields {
void ConfigureForeverFall1(int& cnt, bool destroyed)
{
	cnt = destroyed ? 46 : 20;
	sField[cnt].SetName(destroyed ? "forever-fall\\forever-fall-01.ASE" : "morion-peace\\forever-fall-01.ASE",
		destroyed ? "forever-fall-01" : "morion-forever-fall-01");
	if (!destroyed)
		lstrcpy(sField[cnt].szServerConfig, "morion-peace\\forever-fall-01.ASE");
	sField[cnt].ReservedForFutureUse = destroyed;
	sField[cnt].GuideMapSource = 20;
	sField[cnt].LimitLevel = destroyed ? 130 : 0;
	FieldLimitLevel_Table[cnt] = sField[cnt].LimitLevel;
	sField[cnt].State			= destroyed ? FIELD_STATE_RUIN : FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 2032, 71183 );
	sField[cnt].AddStartPoint( 1875 , 69871 );
	sField[cnt].AddStartPoint( 2637 , 60219 );

	sField[cnt].AddGate( &sField[cnt+1] , -8508 , -10576 , 0 );

	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-01.ase" : "morion-peace\\1ani-01.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-02.ase" : "morion-peace\\1ani-02.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-03.ase" : "morion-peace\\1ani-03.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-04.ase" : "morion-peace\\1ani-04.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-05.ase" : "morion-peace\\1ani-05.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-06.ase" : "morion-peace\\1ani-06.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-07.ase" : "morion-peace\\1ani-07.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-08.ase" : "morion-peace\\1ani-08.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-09.ase" : "morion-peace\\1ani-09.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-10.ase" : "morion-peace\\1ani-10.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-11.ase" : "morion-peace\\1ani-11.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-12.ase" : "morion-peace\\1ani-12.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-13.ase" : "morion-peace\\1ani-13.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-14.ase" : "morion-peace\\1ani-14.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-15.ase" : "morion-peace\\1ani-15.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-16.ase" : "morion-peace\\1ani-16.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-17.ase" : "morion-peace\\1ani-17.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-18.ase" : "morion-peace\\1ani-18.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-19.ase" : "morion-peace\\1ani-19.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-20.ase" : "morion-peace\\1ani-20.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-21.ase" : "morion-peace\\1ani-21.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-22.ase" : "morion-peace\\1ani-22.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-23.ase" : "morion-peace\\1ani-23.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-24.ase" : "morion-peace\\1ani-24.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-25.ase" : "morion-peace\\1ani-25.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-26.ase" : "morion-peace\\1ani-26.ase");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\1ani-27.ase" : "morion-peace\\1ani-27.ase");

	sField[cnt].AddWarpGate( 1962 , 71184, 559 , 64 , 32 );						// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1993, 73134, 449 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 1;	//특수효과 

	sField[cnt].AddAmbientPos( 2849 , 577 , 67330  ,30 , 18 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( 317  , 653 , 64957  ,10 , 19 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( -1166, 779 , 63268  ,40 , 18 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( -181 , 864 , 62576  ,10 , 18 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos(  190 , 686 , 61850  ,10 , 18 );				//효과음 ( 풍차 )
	sField[cnt].AddAmbientPos( -1070 , 671 , 61561  ,10 , 18 );				//효과음 ( 풍차 )

	sField[cnt].AddAmbientPos( 1815 , 562, 65414 , 100 , 8 );				//효과음 ( 큰물 )
	sField[cnt].AddAmbientPos( 1800 , 603, 61149  , 100 , 8 );				//효과음 ( 큰물 )


	for (int warp = 0; warp < sField[cnt].WarpGateCount; ++warp)
		sField[cnt].WarpGate[warp].LimitLevel = sField[cnt].LimitLevel;

}
}
