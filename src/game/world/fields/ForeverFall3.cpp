#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/ForeverFall3.h"

namespace Priston::Game::World::Fields {
void ConfigureForeverFall3(int& cnt)
{
	cnt = 18;
	sField[cnt].SetName( "forever-fall\\forever-fall-03.ASE" , "forever-fall-03" );
	sField[cnt].State			= FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	//sField[cnt].SetCenterPos( -1909 ,46896 );
	sField[cnt].SetCenterPos( -5823 ,43244 );
	sField[cnt].AddStartPoint( -1516 , 45437 );
	sField[cnt].AddStartPoint( -3586 , 42886 );

	sField[cnt].AddStageObject( "forever-fall\\3ani-01.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\3ani-02.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\3ani-03.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\3ani-04.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\3ani-05.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\3ani-06.ASE" );

	sField[cnt].AddStageObject( "forever-fall\\3ani-07.ASE" );			//워프게이트

	sField[cnt].AddGate( &sField[cnt+1] , -2349 , 49830 , 0 );

	sField[cnt].AddAmbientPos(  -3573 , 861, 42603, 0 , 15 );			//효과음 ( 물레방아 )
	sField[cnt].AddAmbientPos(  -2160,  943, 42588, 0 , 19 );			//효과음 ( 풍차 )

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( -4730 , 48107 , 1173 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , -4615, 48002, 1146 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 

	sField[cnt].AddWarpGate( -6306 , 43241, 779 , 64 , 32 );					//입구 - 벌꿀동굴
	sField[cnt].AddWarpOutGate( &sField[25] , 119025 , 35680 , 499 );			//벌꿀동굴 출구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 55;		//레벨제한 ( 55 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+7];


}
}
