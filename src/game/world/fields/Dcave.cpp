#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Dcave.h"

namespace Priston::Game::World::Fields {
void ConfigureDcave(int& cnt)
{
	cnt = 26;
	sField[cnt].SetName( "cave\\Dcave.ase" , "Dcave" );
	sField[cnt].State			= FIELD_STATE_DUNGEON;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_DUNGEON;

	sField[cnt].SetCenterPos( 158814 , 20070 );

	sField[cnt].AddWarpGate( 158042 , 19525, 330 , 120 , 32 );					//ÀÔ±¸
	sField[cnt].AddWarpOutGate( &sField[cnt-1] , 124396, 33291 , 37 );			//¹ú²Üµ¿±¼ Ãâ±¸

	sField[cnt].AddWarpGate( 158023 , 20453, 240 , 120 , 32 );					//ÀÔ±¸
	sField[cnt].AddWarpOutGate( &sField[cnt-2] , 125566, 24825 ,480 );			//¹ö¼¸µ¿±¼ Ãâ±¸

	sField[cnt].AddStageObject( "cave\\Dcave_ani01.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani02.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani03.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani04.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani05.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani06.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani07.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani08.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani09.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani10.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani11.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani12.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani13.ASE" );
	sField[cnt].AddStageObject( "cave\\Dcave_ani14.ASE" );


}
}
