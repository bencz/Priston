#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ice2.h"

namespace Priston::Game::World::Fields {
void ConfigureIce2(int& cnt)
{
	cnt = 35;
	//아이스2 필드
	sField[cnt].SetName( "Ice\\ice_2.ASE" , "ice2" );
	sField[cnt].State			= FIELD_STATE_ICE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYSNOW;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWSNOW;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTSNOW;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_ICE;
	sField[cnt].LimitLevel = 90;


	//해외 임시
	sField[cnt].AddGate( &sField[31] , 35364 , 39518 , 0 );			//아이스1 연결

	sField[cnt].SetCenterPos( 36264 , 40182 );

	sField[cnt].AddWarpGate( 37981, 50790 , 1216, 64 , 32 );				//보스존입구
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 33000 ,50036 ,1512 );


}
}
