#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon9.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon9(int& cnt)
{
	cnt = 43;
	////////////////////////// // ¹ÚÀç¿ø - ³¡¾ø´Â Å¾ 3Ãþ /////////////////////////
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

	sField[cnt].AddWarpGate( 4896 , -42090, 230, 64 , 32 );					// Å¾ 3Ãþ Ãâ±¸ 
	sField[cnt].AddWarpOutGate( &sField[41] , 5254, -41361 , 139 );			// Å¾ 2Ãþ ÀÔ±¸(Å¾ 3Ãþ¿¡¼­ 2ÃþÀ¸·Î °¥¶§) 
	sField[cnt].WarpGate[sField[cnt].WarpGateActiveNum].LimitLevel = FieldLimitLevel_Table[cnt-2];
	sField[cnt].AddWarpGate( 6408 , -42090, 230, 64 , 32 );
	sField[cnt].AddWarpOutGate( &sField[41] , 5254, -41361 , 139 );
	sField[cnt].WarpGate[sField[cnt].WarpGateActiveNum].LimitLevel = FieldLimitLevel_Table[cnt-2];


}
}
