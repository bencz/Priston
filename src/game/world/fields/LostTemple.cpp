#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/LostTemple.h"

namespace Priston::Game::World::Fields {
void ConfigureLostTemple(int& cnt)
{
	cnt = 38; 
	//로스트 템플 
	sField[cnt].SetName( "Losttemple\\lost_temple.ASE" , "Losttemple" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYTEMPLE;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWTEMPLE;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTTEMPLE;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;

	sField[cnt].SetCenterPos( -11718 , 10794 );
//	sField[cnt].LimitLevel = 100;									//레벨 제한 - 잃어버린 사원
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];
	

}
}
