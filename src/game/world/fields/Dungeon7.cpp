#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon7.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon7(int& cnt)
{
	cnt = 40;
	////////////////////////// pluto 추가 던전 /////////////////////////
	sField[cnt].SetName( "endless\\dun-7.ase", "dun-7" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 14255,  -39099 );

	sField[cnt].AddWarpGate( 14242, -40988, 259, 64, 32 );					
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 5255, -37897 ,86 );

	sField[cnt].AddWarpGate( 14246 , -38912, 220, 64 , 32 );					// 던전2충 출구
	sField[cnt].AddWarpOutGate( &sField[38] , -12272, 11299 , 509 );				// 탑밖으로 나가는 입구		
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 100;		//레벨제한 ( 100 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt-2];
	sField[cnt].LimitLevel = 100;		//레벨 제한

	//sField[cnt].AddAmbientPos( -15385, 100,  -24949 , 128 , 0 );				//효과음 ( 던전 수레 )


}
}
