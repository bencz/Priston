#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Forest2.h"

namespace Priston::Game::World::Fields {
void ConfigureForest2(int& cnt)
{
	cnt = 1;
	sField[cnt].SetName( "forest\\fore-2.ase" , "fore-2" );
	sField[cnt].State			= FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDAY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHT;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;

	//sField[cnt].AddStageObject( "forest\\2ani-01.ASE" );
	//sField[cnt].AddStageObject( "forest\\2ani-02.ASE" );
	//sField[cnt].AddStageObject( "forest\\2ani-03.ASE" );
	sField[cnt].AddStageObject( "forest\\2ani-04.ASE" );			//워프게이트
	//sField[cnt].AddStageObject( "forest\\2ani-05.ASE" );

	sField[cnt].SetCenterPos( -5427 , -9915 );
	sField[cnt].AddStartPoint( -2272 , -10314 );
	sField[cnt].AddStartPoint( -7192 , -11175 );

	sField[cnt].AddGate( &sField[cnt+1] , -292 , -9548 , 0 );

	sField[cnt].AddAmbientPos(  -3775, 171,-14447, 160 , 13 );				//효과음 ( 폭포 )

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( -3408 , -12447 , 251 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , -3265, -12583, 214 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 


	//Forest 1
}
}
