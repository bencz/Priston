#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/ForestVillage.h"

namespace Priston::Game::World::Fields {
void ConfigureForestVillage(int& cnt)
{
	cnt = 9;
	sField[cnt].SetName( "forest\\village-1.ase" , "village-1" );
	sField[cnt].State			= FIELD_STATE_DESERT;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DESERT;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDESERT;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
	sField[cnt].FieldEvent = FIELD_EVENT_NIGHTMARE;					//밤에 몬스터 출현 이벤트
	sField[cnt].BackMusicCode	= BGM_CODE_TOWN1;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	sField[cnt].SetCenterPos( 22214 , -1182 );
	sField[cnt].AddStartPoint( 22214 , -1182 );

	sField[cnt].AddStageObject( "forest\\v2-ani01.ASE" );			//워프게이트

	sField[cnt].AddGate( &sField[cnt+2] , 27110 , -479 , 0 );		//De-3과 연결
	sField[cnt].AddGate( &sField[30] , 21840 , 1062 , 0 );			//SoD2 연결

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 21936 , -1833 , 855 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 21826, -1712, 825 );				// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 

	//Desert 2
}
}
