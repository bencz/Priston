#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon4.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon4(int& cnt)
{
	cnt = 22;
	////////////////////////// 던전 2차/////////////////////////
	sField[cnt].SetName( "dungeon\\dun-4.ase" , "dun-4" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;

	// 움직이는 오브젝트 
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-01.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-02.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-03.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-04.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-05.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-06.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-07.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-08.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-09.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-10.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-11.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-12.ase" );
	//sField[cnt].AddStageObject( "dungeon\\dun-4-ani-13.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-14.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-15.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-16.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-17.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-18.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-19.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-20.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-21.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-22.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-23.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-24.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-25.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-26.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-27.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-28.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-29.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-30.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-31.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-32.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-33.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-34.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-35.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-36.ase" );
	sField[cnt].AddStageObject( "dungeon\\dun-4-ani-37.ase" );

	sField[cnt].SetCenterPos( -11108 , -41681 );

	sField[cnt].AddWarpGate( -10860 , -41666, 398 , 64 , 32 );					//사막 입구
	sField[cnt].AddWarpOutGate( &sField[cnt-11] , 35872, -2016 ,804 );			//사막 출구

	sField[cnt].AddWarpGate( -12089 , -40380, 95 , 64 , 32 );					//5층 입구

	sField[cnt].AddWarpOutGate( &sField[cnt+1] , -2527, -37196 ,727 );			//5층 출구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , -3669, -36444 ,727 );			//5층 출구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , -4795, -37198 ,727 );			//5층 출구

//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 75;		//레벨제한 ( 80->75 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+1];

	sField[cnt].AddAmbientPos( -10857 , 343 , -42634  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -11299 , 689 , -44077  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -12995 , 689 , -43856  ,10 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -11698 , 343 , -43240  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -13472 , 343 , -42494  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -13447 , 343 , -40892  ,10 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -9956 , 343 , -40637  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -9957 , 443 , -43232  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -14113 , 443 , -42715  ,10 , 24 );				//효과음 ( 추 )
	sField[cnt].AddAmbientPos( -14245 , 343 , -40555  ,10 , 24 );				//효과음 ( 추 )

	sField[cnt].AddAmbientPos( -12071 , 339 , -39600  ,10 , 25 );				//효과음 ( 돌아가는 칼 )

	sField[cnt].AddAmbientPos( -10236 , 443 , -44024  , 0 , 23 );				//효과음 ( 좀비 바퀴 )
	sField[cnt].AddAmbientPos( -12637 , 339 , -38716  , 0 , 23 );				//효과음 ( 좀비 바퀴 )

	//sField[cnt].AddAmbientPos( -13099 , 341 , -41689  , 0 , 23 );				//효과음 ( 펑핑 )

	sField[cnt].AddAmbientPos( -12231 , 94 , -41732  ,10 , 27 );				//효과음 ( 수레 )


}
}
