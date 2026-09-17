#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Desert3.h"

namespace Priston::Game::World::Fields {
void ConfigureDesert3(int& cnt)
{
	cnt = 11;
	sField[cnt].SetName( "desert\\De-3.ase" , "De-3" );
	sField[cnt].State			= FIELD_STATE_DESERT;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DESERT;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDESERT;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 34758 , -1323 );
	sField[cnt].AddStartPoint( 34758 , -1323 );
	sField[cnt].AddStartPoint( 29424 , 322 );
	sField[cnt].AddGate( &sField[cnt+1] , 34372 , 4277 , 0 );		//De-4과 연결

	sField[cnt].AddWarpGate(29559, 2499, 828, 64, 32);
	sField[cnt].AddWarpOutGate(&sField[46], -11975, -62457, 209);

//	sField[cnt].LimitLevel = 55;									//레벨 제한 55 // 장별 - 필드레벨제한해제 이벤트
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddWarpGate( 36128 , -2162, 804 , 64 , 32 );						//던전4충 입구
	sField[cnt].AddWarpOutGate( &sField[22] , -11088, -41570, 343 );			//던전4층 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+11];

	//Desert 4
}
}
