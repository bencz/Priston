#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/Greedy.h"

namespace Priston::Game::World::Fields {
void ConfigureGreedy(int& cnt)
{
	cnt = 34;
	//그리디 호수
	sField[cnt].SetName( "Greedy\\Greedy.ase" , "Greedy" );
	sField[cnt].State			= FIELD_STATE_ICE;
	sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAYGREDDY;
	sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWGREDDY;
	sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTGREDDY;
	sField[cnt].BackMusicCode	= BGM_CODE_DESERT;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_MAIN;

	sField[cnt].SetCenterPos( 13930	, 23206 );
	sField[cnt].LimitLevel = FieldLimitLevel_Table[cnt];

	sField[cnt].AddStageObject( "Greedy\\vane1_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\vane2_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\vane3_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\vane4_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\ani_tail.ASE" );
	sField[cnt].AddStageObject( "Greedy\\ship_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\ship1_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\ship2_ani.ASE" );
	sField[cnt].AddStageObject( "Greedy\\ship3_ani.ASE" );
	//
	sField[cnt].AddStageObject( "Greedy\\flower_animi01.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi02.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi03.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi04.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi05.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi06.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi07.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi08.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi09.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_animi10.ASE" );
	
	sField[cnt].AddStageObject( "Greedy\\flower_ani00.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani01.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani02.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani03.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani04.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani05.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani06.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani07.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani08.ASE" );
	sField[cnt].AddStageObject( "Greedy\\flower_ani09.ASE" );
	
	sField[cnt].AddStageObject( "Greedy\\door.ASE" );


}
}
