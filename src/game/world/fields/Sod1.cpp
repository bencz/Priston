#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Sod1.h"

namespace Priston::Game::World::Fields {
void ConfigureSod1(int& cnt)
{
	cnt = 30;
	sField[cnt].SetName( "Sod\\sod-1.ASE" , "sod-1" );
	sField[cnt].State			= FIELD_STATE_RUIN;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_RUIN2;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWRUIN2;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTRUIN2;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_CUSTOM;
	sField[cnt].SetCenterPos( 22018 , 6569 );
	sField[cnt].AddStageObject( "sod\\s-ani01_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani02_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani03_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani04_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani05_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani06_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani07_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani08_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani09_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani10_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani11_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani12_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani13_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani14_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani15_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani16_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani17_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "sod\\s-ani18_Bip.ASE" , 1 );


}
}
