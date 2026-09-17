#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon3.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon3(int& cnt)
{
	cnt = 15;
	sField[cnt].SetName( "dungeon\\dun-3.ase" , "dun-3" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( 1827 , -28586 );

	//sField[cnt].AddWarpGate( 1823 , -28985, 90 , 64 , 32 );					//带傈2面 涝备
	sField[cnt].AddWarpGate( 1810 , -28924, 0 , 64 , 32 );						//带傈2面 涝备
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -8176, -25775 , 77 );			//带傈2摸 免备
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -3738, -27990 , 73 );			//带傈2摸 免备
	

	//Office
}
}
