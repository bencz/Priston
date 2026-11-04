#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dungeon2.h"

namespace Priston::Game::World::Fields {
void ConfigureDungeon2(int& cnt)
{
	cnt = 14;
	sField[cnt].SetName( "dungeon\\dun-2.ase" , "dun-2" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;
	sField[cnt].SetCenterPos( -6108 , -26880 );

	sField[cnt].AddWarpGate( -5908 , -26878, 136 , 64 , 32 );					//带傈1面 涝备
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , -15314, -28718 , 58 );			//带傈1摸 免备		

	sField[cnt].AddWarpGate( -8019 , -25768, 21 , 64 , 32 );					//带傈3面 涝备 1
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1810, -28802 , 0 );			//带傈3摸 免备 1
	//sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1805, -28845 , 90 );			//带傈3摸 免备 1

	sField[cnt].AddWarpGate( -3918 , -27988, 21 , 64 , 32 );					//带傈3面 涝备 2
	//sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1805, -28845 , 90 );			//带傈3摸 免备 2
	sField[cnt].AddWarpOutGate( &sField[cnt+1] , 1810, -28802 , 0 );			//带傈3摸 免备 1
	

	//Dungeon 3
}
}
