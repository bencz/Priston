#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Ruin1.h"

namespace Priston::Game::World::Fields {
void ConfigureRuin1(int& cnt)
{
	cnt = 7;
	sField[cnt].SetName( "Ruin\\ruin-1.ase" , "ruin-1" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN2;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN2;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN2;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;
	//sField[cnt].SetCenterPos( 13830 , 15831 );
	sField[cnt].SetCenterPos( 16362 , 14959 );
	sField[cnt].AddStartPoint( 12242 , 16034 );
	sField[cnt].AddStartPoint( 12194 , 8969 );
	sField[cnt].AddGate( &sField[cnt+1] , 13319 , 7102 , 0 );

	sField[cnt].AddWarpGate( 16809 , 15407, 501 , 128 , 32 );					//던전입구
	sField[cnt].AddWarpOutGate( &sField[cnt+6] , -15395, -24185 ,0 );		
//	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = 40;		//레벨제한 ( 55 )
	sField[cnt].WarpGate[ sField[cnt].WarpGateActiveNum ].LimitLevel = FieldLimitLevel_Table[cnt+6];


	//Desert 1
}
}
