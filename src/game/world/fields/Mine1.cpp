#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Mine1.h"

namespace Priston::Game::World::Fields {
void ConfigureMine1(int& cnt)
{
	cnt = 44;
	////////////////////////// // 박재원 - 끝없는 탑 3층 /////////////////////////
	////////////////////////// 2010.05.07
	sField[cnt].SetName("Mine\\mine-1.ASE", "mine-1");
	sField[cnt].State = FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0] = 0;
	sField[cnt].BackImageCode[1] = 0;
	sField[cnt].BackImageCode[2] = 0;
	sField[cnt].BackMusicCode = BGM_CODE_DUNGEON;
	sField[cnt].ServerCode = PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos(18006, -34740);

	sField[cnt].AddWarpGate(17944, -34641, 246, 64, 32);		
	sField[cnt].AddWarpOutGate(&sField[31], 35352, 31928, 829);			
	sField[cnt].WarpGate[sField[cnt].WarpGateActiveNum].LimitLevel = 105;

	sField[cnt].AddWarpGate(20396, -36690, 250, 64, 32);
	sField[cnt].AddWarpOutGate(&sField[52], 35235, -93821, 530);
	sField[cnt].WarpGate[sField[cnt].WarpGateActiveNum].LimitLevel = FieldLimitLevel_Table[52];

}
}
