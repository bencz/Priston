#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/LandOfNurwn.h"

namespace Priston::Game::World::Fields {
void ConfigureLandOfNurwn(int& cnt)
{
	cnt = 53;

	sField[cnt].SetName( "LandofNurwn\\LandofNurwn.ASE", "LandofNurwn" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYGREDDY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWGREDDY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTGREDDY;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -11702, -87663 );
	sField[cnt].AddStartPoint( -11702, -87663 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];
}
}
