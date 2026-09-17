#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon1.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon1(int& cnt)
{
	cnt = 13;
	sField[cnt].SetName( "dungeon\\dun-1.ase" , "dun-1" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].AddStageObject( "dungeon\\dun-1-wheel.ase" );
	sField[cnt].SetCenterPos( -15384 , -24310 );
	sField[cnt].AddWarpGate( -15388 , -24073, 100 , 64 , 32 );					//던전입구
	sField[cnt].AddWarpOutGate( &sField[cnt-6] , 16649, 15238 ,501 );			//필드입구
	sField[cnt].AddWarpGate( -15305 , -28824, 1 , 64 , 32 );					//던전2충 출구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , -6027, -26881 , 99 );			//던전2층 입구		
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 50;		//레벨제한 ( 50 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+1];
	sField[cnt].AddAmbientPos( -15385, 100,  -24949 , 128 , 0 );				//효과음 ( 던전 수레 )


	//Dungeon 2
}
}
