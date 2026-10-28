#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon8.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon8(int& cnt)
{
	cnt = 41;
	////////////////////////// pluto 추가 던전 /////////////////////////
	sField[cnt].SetName( "endless\\dun-8.ase", "dun-8" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 5255, -37897 );

	sField[cnt].AddWarpGate( 5253 , -37708, 69, 64 , 32 );					//던전입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , 14242, -41199 ,220 );			//필드입구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 100;		//레벨제한 ( 100 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt-1];
	sField[cnt].LimitLevel = 100;		//레벨 제한

	// 박재원 - 끝없는 탑 3층	
	sField[cnt].AddWarpGate( 5254 , -41500, 139, 64 , 32 );						// 탑 2층 출구(끝없는 탑 2층에서 3층으로 올라가는 출구)
	sField[cnt].AddWarpOutGate( &sField[43] , 4896, -42220 ,202 );			    // 탑 3층 입구 
	sField[cnt].AddWarpOutGate( &sField[43] , 6408, -42220 ,202 );			    // 탑 3층 입구 
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel =102;		//레벨제한 (102)
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+2];


}
}
