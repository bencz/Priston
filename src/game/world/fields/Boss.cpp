#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Boss.h"

namespace Priston::Game::World::Fields {
void ConfigureBoss(int& cnt)
{
	cnt = 36;
	//보스존
	sField[cnt].SetName( "Boss\\Boss.ASE" , "Boss" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;

	sField[cnt].SetCenterPos( 33000 , 50036 );

	sField[cnt].AddWarpGate( 33012, 49926, 1533 , 64 , 32 );				//보스존출구
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , 37971 ,50460 , 1209 );
	sField[cnt].AddWarpGate( 33015, 53075, 1335, 64, 32 );
	sField[cnt].AddWarpOutGate( &sField[51], 27174, -67848, 1408 );
	sField[cnt].AddWarpOutGate( &sField[51], 22430, -74461, 1537 );
	sField[cnt].AddWarpOutGate( &sField[51], 30380, -78001, 1512 );
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[51];


}
}
