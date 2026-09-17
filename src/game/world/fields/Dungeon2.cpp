#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon2.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon2(int& cnt)
{
	cnt = 14;
	sField[cnt].SetName( "dungeon\\dun-2.ase" , "dun-2" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].SetCenterPos( -6108 , -26880 );

	sField[cnt].AddWarpGate( -5908 , -26878, 136 , 64 , 32 );					//던전1충 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -15314, -28718 , 58 );			//던전1층 출구		

	sField[cnt].AddWarpGate( -8019 , -25768, 21 , 64 , 32 );					//던전3충 입구 1
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1810, -28802 , 0 );			//던전3층 출구 1
	//sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1805, -28845 , 90 );			//던전3층 출구 1
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 60;		//레벨제한 ( 50 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+1];

	sField[cnt].AddWarpGate( -3918 , -27988, 21 , 64 , 32 );					//던전3충 입구 2
	//sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1805, -28845 , 90 );			//던전3층 출구 2
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1810, -28802 , 0 );			//던전3층 출구 1
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 60;		//레벨제한 ( 50 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+1];
	

	//Dungeon 3
}
}
