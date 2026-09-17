#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ice1.h"

namespace Priston::Game::World::Fields {
void ConfigureIce1(int& cnt)
{
	cnt = 31;
	//아이스1 필드
	sField[cnt].SetName( "Ice\\ice1.ASE" , "ice1" );
	sField[cnt].State			= FIELD_STATE_ICE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYSNOW;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWSNOW;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTSNOW;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_ICE;

	sField[cnt].SetCenterPos( 32313 , 28529 );
	sField[cnt].AddGate( &sField[35] , 33729 , 38029 , 0 );			//Ice 2 and connection


	sField[cnt].AddStageObject( "ice\\ice_ani_01.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leewood01.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leewood03.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leewood04.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf01.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf02.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf03.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf04.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf05.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf06.ASE" );
	sField[cnt].AddStageObject( "ice\\ice_bip_leaf07.ASE" );
	sField[cnt].LimitLevel = 90;



}
}
