#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/ForeverFall4.h"

namespace Priston::Game::World::Fields {
void ConfigureForeverFall4(int& cnt)
{
	cnt = 17;
	sField[cnt].SetName( "forever-fall\\forever-fall-04.ASE" , "forever-fall-04" );
	sField[cnt].State			= FIELD_STATE_FOREST;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYFALL;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWFALL;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTFALL;
	sField[cnt].BackMusicCode	= BGM_CODE_FOREST;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].SetCenterPos( -1583 ,	37905 );
	sField[cnt].AddStartPoint( -2135 , 33668 );
	sField[cnt].AddStartPoint( 4073 , 32119 );

	sField[cnt].AddStageObject( "forever-fall\\4ani-01.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-02.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-03.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-04.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-05.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-06.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-07.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-08.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-09.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-10.ASE" );
	sField[cnt].AddStageObject( "forever-fall\\4ani-11.ASE" );

	sField[cnt].AddGate( &sField[cnt+1] , -2949 , 40442 , 0 );

	sField[cnt].AddAmbientPos( -1448 , 827 , 34188  ,160 , 7 );				//효과음 ( 배 )
	sField[cnt].AddAmbientPos( 618 , 531 , 35981  ,160 , 7 );				//효과음 ( 배 )


	sField[cnt].AddAmbientPos( 2282 , 537 , 32355  ,160 , 20 );				//효과음 ( 부엉 )
	sField[cnt].AddAmbientPos( 2597 , 793 , 30745  ,0 , 20 );				//효과음 ( 부엉 )
	sField[cnt].AddAmbientPos( 2562 , 641 , 32726  ,0 , 20 );				//효과음 ( 부엉 )
	sField[cnt].AddAmbientPos( 3789 , 770 , 30062  ,0 , 20 );				//효과음 ( 부엉 )

	sField[cnt].AddAmbientPos( 3698 , 909 , 34179  ,60 , 14 );				//효과음 ( 구르는물체 )

	

}
}
