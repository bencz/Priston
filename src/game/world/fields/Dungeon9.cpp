#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon9.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon9(int& cnt)
{
	cnt = 42;
	////////////////////////// // 박재원 - 끝없는 탑 3층 /////////////////////////
	////////////////////////// 2010.05.07
	sField[cnt].SetName( "endless\\dun-9.ASE", "dun-9" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 4896 , -42330 );
	sField[cnt].AddStartPoint( 4896 , -42330 );
	sField[cnt].AddStartPoint( 6418 , -42330 );

	sField[cnt].AddWarpGate( 4896 , -42090, 230, 64 , 32 );					// 탑 3층 출구 
	sField[cnt].AddWarpOutGate( &sField[40] , 5254, -41361 , 139 );			// 탑 2층 입구(탑 3층에서 2층으로 갈때) 
	sField[cnt].WarpGate[sField[cnt].WarpGateActiveNum].LimitLevel = FieldLimitLevel_Table[cnt-2];


}
}
