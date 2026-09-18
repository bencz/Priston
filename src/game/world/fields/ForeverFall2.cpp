#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/ForeverFall2.h"

namespace Priston::Game::World::Fields {
void ConfigureForeverFall2(int& cnt, bool destroyed)
{
	cnt = destroyed ? 45 : 19;
	sField[cnt].SetName(destroyed ? "forever-fall\\forever-fall-02.ASE" : "morion-peace\\forever-fall-02.ASE",
		destroyed ? "forever-fall-02" : "morion-forever-fall-02");
	if (!destroyed)
		lstrcpy(sField[cnt].szServerConfig, "morion-peace\\forever-fall-02.ASE");
	sField[cnt].ReservedForFutureUse = destroyed;
	sField[cnt].GuideMapSource = 19;
	sField[cnt].LimitLevel = destroyed ? 130 : 0;
	FieldLimitLevel_Table[cnt] = sField[cnt].LimitLevel;
	sField[cnt].State			= destroyed ? FIELD_STATE_RUIN : FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 1691,	52599 );
	sField[cnt].AddStartPoint( -1024 , 45437 );
	sField[cnt].AddStartPoint( -1543 , 52333 );
	sField[cnt].AddStartPoint( -1310 , 54945 );

	sField[cnt].AddStageObject(destroyed ? "forever-fall\\2ani-01.ASE" : "morion-peace\\2ani-01.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\2ani-02.ASE" : "morion-peace\\2ani-02.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\2ani-03.ASE" : "morion-peace\\2ani-03.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\2ani-04.ASE" : "morion-peace\\2ani-04.ASE");
	sField[cnt].AddStageObject(destroyed ? "forever-fall\\2ani-05.ASE" : "morion-peace\\2ani-05.ASE");

	sField[cnt].AddGate( &sField[cnt+1] , 667 , 59371 , 0 );

	sField[cnt].AddAmbientPos(  -266, 862,57971, 100 , 13 );				//효과음 ( 폭포 )
	sField[cnt].AddAmbientPos( -5014, 629,56702, 100 , 13 );				//효과음 ( 폭포 )
	sField[cnt].AddAmbientPos(  2153, 772,53576, 80 , 13 );				//효과음 ( 폭포 )
	sField[cnt].AddAmbientPos(  -395, 542,56521, 80 , 13 );				//효과음 ( 폭포 )
	sField[cnt].AddAmbientPos(  -3329, 522, 56469, 20 , 15 );			//효과음 ( 물레방아 )
	sField[cnt].AddAmbientPos(  -39, 604, 54080, 10 , 6 );				//효과음 ( 신비한소리 )


	for (int warp = 0; warp < sField[cnt].WarpGateCount; ++warp)
		sField[cnt].WarpGate[warp].LimitLevel = sField[cnt].LimitLevel;

}
}
