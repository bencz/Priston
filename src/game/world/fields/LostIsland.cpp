#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/LostIsland.h"

namespace Priston::Game::World::Fields {
void ConfigureLostIsland(int& cnt)
{
	cnt = 37;
	//로스트 아일랜드 
	sField[cnt].SetName( "lost\\lostisland.ASE" , "lost" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYLOST;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWLOST;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTLOST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;

	sField[cnt].SetCenterPos( -12555	, -1113 );

	sField[cnt].AddGate( &sField[cnt+1] , -11586 , 7704 , 0 );

	sField[cnt].AddStageObject( "lost\\wf_ani.ASE" );
	sField[cnt].AddStageObject( "lost\\ani_shop01.ASE" );
	sField[cnt].AddStageObject( "lost\\ani_shop02.ASE" );
	sField[cnt].AddStageObject( "lost\\ani_shop03.ASE" );
	sField[cnt].AddStageObject( "lost\\ani_shop04.ASE" );

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( -12610 , -1349 , 694 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , -12555, -1113, 668 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 

	sField[cnt].AddWarpGate( -14197 , -1788 , 174 , 64 , 32 );
	sField[cnt].AddWarpOutGate( &sField[49] , -21965, -5655, 159 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[49];

	
}
}
