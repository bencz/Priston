#include "game/world/fields/FieldDefinitionContext.h"
#include "game/world/fields/QuestIV.h"

namespace Priston::Game::World::Fields {
void ConfigureQuestIV(int& cnt)
{
	cnt = 32;
	//퀘스트 대련장
	sField[cnt].SetName( "quest\\quest_IV.ASE" , "quest_IV" );
	sField[cnt].State			= FIELD_STATE_QUEST_ARENA;
	sField[cnt].BackImageCode[0]= 0;
	sField[cnt].BackImageCode[1]= 0;
	sField[cnt].BackImageCode[2]= 0;
	sField[cnt].ServerCode		= PLAY_SERVER_CODE_EXTEND;
	sField[cnt].BackMusicCode	= BGM_CODE_SOD3;

	sField[cnt].SetCenterPos( 22497 , 9605 );


}
}
