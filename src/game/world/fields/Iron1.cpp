#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Iron1.h"

namespace Priston::Game::World::Fields {
void ConfigureIron1(int& cnt)
{
	cnt = 27;
	sField[cnt].SetName( "Iron\\iron-1.ASE" , "iron-1" );						// È¥µ·ÀÇ Ã¶·Î
	sField[cnt].State			= FIELD_STATE_IRON;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYIRON;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWIRON;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTIRON1;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= -1;

	//44545 13063 775
	sField[cnt].SetCenterPos( 47617 , 13626 );

	sField[cnt].AddStartPoint( 46905 , 13478 );
	sField[cnt].AddStartPoint( 47357 , 20845 );
	sField[cnt].AddStartPoint( 46741 , 21349 );
//	sField[cnt].LimitLevel = 80;									//·¹º§ Á¦ÇÑ ( 80 )
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddGate( &sField[cnt+1] , 45316 , 21407 , 0 );

	sField[cnt].AddStageObject( "iron\\i1-ani01_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani02_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani03_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani04_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani05_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani06_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani07_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani08_Bip.ASE" , 1 );

	sField[cnt].AddStageObject( "iron\\i1-ani09_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani10_Bip.ASE" , 1 );
	sField[cnt].AddStageObject( "iron\\i1-ani11_Bip.ASE" , 1 );

	sField[cnt].AddStageObject( "iron\\iron-ani01.ASE" );
	sField[cnt].AddStageObject( "iron\\iron-ani02.ASE" );
	sField[cnt].AddStageObject( "iron\\iron-ani03.ASE" );


}
}
