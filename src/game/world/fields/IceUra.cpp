#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/IceUra.h"

namespace Priston::Game::World::Fields {
void ConfigureIceUra(int& cnt)
{
	cnt = 29;
	sField[cnt].SetName( "Ice\\ice_ura.ASE" , "ice_ura" );
	sField[cnt].State			= FIELD_STATE_ICE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYSNOW;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWSNOW;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTSNOW;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].SetCenterPos( 32621 , 23865 );
	sField[cnt].AddStageObject( "ice\\ice_ani_01.ASE" );
	//x=31848 z=27225 y=1023
	sField[cnt].AddGate( &sField[cnt+2] , 31848 , 27225 , 0 );
	// 윙 워프 게이트
	sField[cnt].AddWarpGate( 30407 , 22232 , 1349 , 64 , 32 );					// 입구
	sField[cnt].AddWarpOutGate( &sField[cnt] , 30610, 22164, 1304 );			// 출구
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].SpecialEffect = 2;	//특수효과 
	sField[cnt].LimitLevel = 90;									//레벨 제한 ( 80 ) - 유라빌리지
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];
	sField[cnt].FieldSight = 1;										//필드 시야



}
}
