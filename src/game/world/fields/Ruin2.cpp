#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ruin2.h"

namespace Priston::Game::World::Fields {
void ConfigureRuin2(int& cnt)
{
	cnt = 6;
	sField[cnt].SetName( "Ruin\\ruin-2.ase" , "ruin-2" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN2;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN2;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN2;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 7459 , 23984 );
	sField[cnt].AddStartPoint( 3976 , 19645 );
	sField[cnt].AddStartPoint( 5832 , 23751 );
	sField[cnt].AddStartPoint( 5615 , 25117 );
	sField[cnt].AddStageObject( "ruin\\ruin_ani01.ASE" );			//워프게이트
	sField[cnt].AddGate( &sField[cnt+1] , 10019 , 18031 , 0 );
	sField[cnt].AddGate( &sField[cnt+11] , 4470 , 27774 , 0 );			//모라이온 가을필드와 연결
	sField[cnt].AddGate( &sField[34] , 12713 , 23409 , 0 );			//그리디 호수 와 연결
	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 4428 , 22511 , 845 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 4547, 22616, 817 );				// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 


	//Ruin 1
}
}
