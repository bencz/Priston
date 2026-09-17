#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Sod2.h"

namespace Priston::Game::World::Fields {
void ConfigureSod2(int& cnt)
{
	cnt = 44;
	////////////////////////// // 박재원 - 끝없는 탑 3층 /////////////////////////
	////////////////////////// 2010.05.07
	sField[cnt].SetName("Sod\\sod-2.ASE", "sod-2");
	sField[cnt].State = FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0] = FIELD_BACKIMAGE_RUIN2;
	sField[cnt].BackImageCode[1] = FIELD_BACKIMAGE_GLOWRUIN2;
	sField[cnt].BackImageCode[2] = FIELD_BACKIMAGE_NIGHTRUIN2;
	sField[cnt].ServerCode = PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode = BGM_CODE_CUSTOM;
	sField[cnt].SetCenterPos(21600, 17000);
}
}
