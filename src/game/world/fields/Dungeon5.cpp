#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon5.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon5(int& cnt)
{
	cnt = 23;
	sField[cnt].SetName( "dungeon\\dun-5.ase" , "dun-5" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].SetCenterPos( -3675 , -36597 );

	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-01.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-02.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-03.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-04.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-05.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-06.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-07.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-08.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-09.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-10.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-11.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-12.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-13.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-14.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-15.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-16.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-17.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-18.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-19.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-20.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-21.ASE" );
	sField[cnt].AddStageObject( "dungeon\\dun-5-ani-22.ASE" );

	sField[cnt].AddAmbientPos( -3660 , 730 , -36915  ,40 , 23 );				//효과음 ( 좀비바퀴 )

	sField[cnt].AddAmbientPos( -2166 , 732 , -36125  ,0 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -5150 , 732 , -36123  ,0 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -6175 , 762 , -41850  ,0 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -1239 , 762 , -41850  ,0 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -1251 , 794 , -38207  ,0 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -2424 , 732 , -38229  ,0 , 7 );				//효과음 ( 새장 )
	sField[cnt].AddAmbientPos( -3611 , 885 , -39747  ,0 , 7 );				//효과음 ( 새장 )
	sField[cnt].AddAmbientPos( -4798 , 732 , -38212  ,0 , 7 );				//효과음 ( 새장 )

	sField[cnt].AddWarpGate( -3665 , -36334, 762 , 64 , 32 );					//4층 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -12073, -40701 ,95 );			//4층 출구

	sField[cnt].AddWarpGate( -4895 , -37132, 762 , 64 , 32 );					//4층 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -12073, -40701 ,95 );			//4층 출구

	sField[cnt].AddWarpGate( -2441 , -37137, 762 , 64 , 32 );					//4층 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -12073, -40701 ,95 );			//4층 출구


	// 박재원 - 신규 던전 추가(신전 2층에서 3층으로 갈때) 신전 2층에서 3층으로 가는 출구는 두군데로 설정
	// 2층에서 3층으로 갈때도 3층에 입구를 두군데로 설정한다
	sField[cnt].AddWarpGate( -3207 , -43830, 553 , 128 , 32 );					//신전2층 출구
	sField[cnt].AddWarpOutGate( &sField[42] , -3650, -45312 ,116 );			    //신전3층 입구
	sField[cnt].AddWarpOutGate( &sField[42] , -3668, -50022 ,3 );			    //신전3층 입구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 80;		//레벨제한 (80)
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+19];

	sField[cnt].AddWarpGate( -4025 , -43821, 553 , 128 , 32 );					//신전2층 출구
	sField[cnt].AddWarpOutGate( &sField[42] , -3650, -45312 ,116 );			    //신전3층 입구
	sField[cnt].AddWarpOutGate( &sField[42] , -3668, -50022 ,3 );			    //신전3층 입구
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 80;		//레벨제한 (80)
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+19];


}
}
