#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Castle.h"

namespace Priston::Game::World::Fields {
void ConfigureCastle(int& cnt)
{
	cnt = 33;
	//템스크론성
	sField[cnt].SetName( "castle\\castle.ase" , "castle" );
	sField[cnt].State			= FIELD_STATE_CASTLE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN2;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN2;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN2;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_SOD3;

	sField[cnt].SetCenterPos( 35225	, -23847 );

	sField[cnt].AddStartPoint( 33920 , -23479 );
	sField[cnt].AddStartPoint( 35247 , -23355 );
	sField[cnt].AddStartPoint( 36164 , -23446 );

	sField[cnt].AddStageObject( "castle\\wf_gate_ani.ASE" );

	sField[cnt].AddStageObject( "castle\\crystal_ani01.ASE" );
	sField[cnt].AddStageObject( "castle\\crystal_ani02.ASE" );
	sField[cnt].AddStageObject( "castle\\crystal_ani03.ASE" );
	sField[cnt].AddStageObject( "castle\\crystal_ani04.ASE" );
	sField[cnt].AddStageObject( "castle\\crystal_ani05.ASE" );
	sField[cnt].AddStageObject( "castle\\crystal_ani06.ASE" );

	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 32527 , -30693 , 774 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 32739, -30474, 711 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 


}
}
