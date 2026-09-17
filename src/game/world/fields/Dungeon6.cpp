#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon6.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon6(int& cnt)
{
	cnt = 41;
	////////////////////////// 박재원 - 신규 던전 추가 /////////////////////////
	////////////////////////// 09.12.14
	sField[cnt].SetName( "dungeon\\Dun-6a.ASE", "dun-6" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -3660, -45200 );

	// 박재원 - 신규 던전 오브젝트 애니 추가
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-001.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-002.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-003.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-004.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-005.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-006.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-007.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-008.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-009.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-010.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-011.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-012.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-013.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-014.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-015.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-016.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-017.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-018.ASE" );
	sField[cnt].AddStageObject( "dungeon\\Dun-6a-ani-019.ASE" );

	// 박재원 - 신규 던전 효과음 추가
	sField[cnt].AddAmbientPos( -3648 , 3   , -50013  ,0 , 7 );				//효과음 ( 새장 ) 남
	sField[cnt].AddAmbientPos( -4349 , 454 , -47777  ,0 , 7 );				//효과음 ( 새장 ) 남서 2층
	sField[cnt].AddAmbientPos( -5130 , 454 , -47587  ,0 , 7 );				//효과음 ( 새장 ) 남서 2층
	sField[cnt].AddAmbientPos( -2183 , 172 , -47864  ,0 , 7 );				//효과음 ( 새장 ) 남동 
	sField[cnt].AddAmbientPos( -1785 , 167 , -48077  ,0 , 7 );				//효과음 ( 새장 ) 남동 
	sField[cnt].AddAmbientPos( -3725 , 116 , -46758  ,0 , 7 );				//효과음 ( 새장 ) 중앙1
	sField[cnt].AddAmbientPos( -3632 , 3   , -47999  ,0 , 7 );				//효과음 ( 새장 ) 중앙2
	sField[cnt].AddAmbientPos( -627  , 229 , -45987  ,0 , 7 );				//효과음 ( 새장 ) 동
	sField[cnt].AddAmbientPos( -1896 , 116 , -45010  ,0 , 7 );				//효과음 ( 새장 ) 북동
	sField[cnt].AddAmbientPos( -5077 , 116 , -45555  ,0 , 7 );				//효과음 ( 새장 ) 북서
	sField[cnt].AddAmbientPos( -5289 , 116 , -46422  ,0 , 7 );				//효과음 ( 새장 ) 북서


	sField[cnt].AddWarpGate( -3655 , -50603, 3	 , 64 , 32 );					//신전3층 출구(남쪽)
	sField[cnt].AddWarpOutGate( &sField[23] , -2851, -43792 ,642 );			    //신전2층 입구(신전3층에서 2층으로 올때 좌우 계단 랜덤으로 떨어진다)
	sField[cnt].AddWarpOutGate( &sField[23] , -4422, -43801 ,642 );			    //신전2층 입구(신전3층에서 2층으로 올때 좌우 계단 랜덤으로 떨어진다)
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt-19];


}
}
