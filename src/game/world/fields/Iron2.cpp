#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Iron2.h"

namespace Priston::Game::World::Fields {
void ConfigureIron2(int& cnt)
{
	cnt = 28;
	sField[cnt].SetName( "Iron\\iron-2.ASE" , "iron-2" );
	sField[cnt].State			= FIELD_STATE_IRON;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYIRON;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWIRON;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTIRON2;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= -1;

	sField[cnt].SetCenterPos( 33938 , 24229 );

	sField[cnt].AddStartPoint( 35149 , 24326 );
	sField[cnt].AddStartPoint( 44893 , 21380 );

//	sField[cnt].LimitLevel = 85;									//레벨 제한 ( 80 ) - 페룸의 심장
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];


	sField[cnt].AddGate( &sField[cnt+1] , 33618 , 24011 , 0 );
// 45277 21389 1130
// 33618 24011 1204	아이스 입구

	sField[cnt].AddStageObject( "iron\\i2-bip01.ASE" );
	sField[cnt].AddStageObject( "iron\\i2-bip02.ASE" );
	sField[cnt].AddStageObject( "iron\\i2-bip03.ASE" );
	sField[cnt].AddStageObject( "iron\\i2-bip04_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip05_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip06_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip07_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip08_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip09.ASE" );
	sField[cnt].AddStageObject( "iron\\i2-bip10.ASE" );
	sField[cnt].AddStageObject( "iron\\i2-bip11_ani.ASE",1 );
	sField[cnt].AddStageObject( "iron\\i2-bip12_ani.ASE",1 );


}
}
