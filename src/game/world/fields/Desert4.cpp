#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Desert4.h"

namespace Priston::Game::World::Fields {
void ConfigureDesert4(int& cnt)
{
	cnt = 12;
	sField[cnt].SetName( "desert\\De-4.ase" , "De-4" );
	sField[cnt].State			= FIELD_STATE_DESERT;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DESERT;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDESERT;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	//sField[cnt].SetCenterPos( 36763 , 10587 );
	sField[cnt].SetCenterPos( 43988 , 12053 );
	sField[cnt].AddStageObject( "desert\\d4-ani01.ASE" );			//워프게이트
	sField[cnt].AddStartPoint( 33740 , 6491 );
	sField[cnt].AddStartPoint( 40691 , 11056 );
	sField[cnt].AddGate( &sField[27] , 44545 , 13063 , 0 );			//Iron-1 연결
	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 33979 , 6080 , 969 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 34100, 6214, 940 );				// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 


	//Dungeon 1
}
}
