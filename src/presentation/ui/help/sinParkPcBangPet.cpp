/*----------------------------------------------------------------------------*
*	파일명 :  sinHelpPet.cpp
*	하는일 :  도우미 펫을 맹근다 
*	작성일 :  최종업데이트 3월 
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	
#include "core/text/ScriptTokens.h"
#include "app/sinLinkHeader.h"

//#include "..\\tjboy\\clanmenu\\tjclan.h"
//#include "..\\tjboy\\clanmenu\\Help.h"
#include "game/world/field.h"

cPCBANGPET cPCBANGPet;
int MatPcBangPetImage[4] = {0,};
//int PetMessageOkButtonFlag = 0;
/*----------------------------------------------------------------------------*
*								Init 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::Init()
{
	//PetShow = 1; //일단은 보여지는걸루 한다
	Load();
}
/*----------------------------------------------------------------------------*
*								Load 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::Load()
{
	//MatPetImage[0] =  CreateTextureMaterial( "Image\\SinImage\\PetData\\PR_Box.tga" , 0, 0, 0,0, SMMAT_BLEND_LAMP );
	MatPcBangPetImage[0] =  CreateTextureMaterial( "Effect\\PcBangPet\\Pet_Phoenimin\\Pet_terry01.TGA" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatPcBangPetImage[1] =  CreateTextureMaterial( "Effect\\PcBangPet\\Pet_Phoenimin\\Pet_terry01.TGA" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatPcBangPetImage[2] =  CreateTextureMaterial( "Effect\\PcBangPet\\Pet_Phoenimin\\Pet_terry01.TGA" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatPcBangPetImage[3] =  CreateTextureMaterial( "Effect\\PcBangPet\\Pet_Phoenimin\\Pet_terry01.TGA" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );

}
/*----------------------------------------------------------------------------*
*								Release 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::Release()
{

}
/*----------------------------------------------------------------------------*
*								Draw 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::Draw() //2D
{
}
void cPCBANGPET::Draw(POINT3D *pPosi , POINT3D *pAngle) //3D
{

}
/*----------------------------------------------------------------------------*
*								DrawText 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::DrawText()
{
	
}
/*----------------------------------------------------------------------------*
*								Close 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::Close()
{

}
/*----------------------------------------------------------------------------*
*								Main 			
*-----------------------------------------------------------------------------*/	
DWORD sinPcBangPetLoadingTime = 0;
void cPCBANGPET::Main()
{
	//한번만 실행된다 (호동프린스때문에 지저분해졌다 -_- )
	if(LoadingPet){
		sinPcBangPetLoadingTime++;
		if(sinPcBangPetLoadingTime >= 70*3){
			CheckPetData();
			LoadingPet = 0;
			sinPcBangPetLoadingTime =0;

		}
	}
}
/*----------------------------------------------------------------------------*
*								LButtonDown 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::LButtonDown(int x , int y)
{
}
/*----------------------------------------------------------------------------*
*								LButtonUp 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::LButtonUp(int x , int y)
{

}
/*----------------------------------------------------------------------------*
*								RButtonDown 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::RButtonDown(int x , int y)
{

}
/*----------------------------------------------------------------------------*
*								RButtonUp 			
*-----------------------------------------------------------------------------*/	
void cPCBANGPET::RButtonUp(int x, int y)
{

}

/*----------------------------------------------------------------------------*
*							도움말 파일을 읽어온다	
*-----------------------------------------------------------------------------*/	
/*
char *szPetMessageCommand[] = {
	"*PetKind",
	"*PetName",
	"*Welcom_ALL",
	"*Welcom_Tems",
	"*Welcom_Mora",
	"*ChatBox",
	"*ChatTab_All",
	"*ChatTab_Clan",
	"*ChatTab_Party",
	"*ChatTab_Trade",
	"*ChatTab_Whisper",
	"*Bar_Stamina",
	"*Bar_Life",
	"*LeftSkill",
	"*RightSkill",

	"*Bar_Mana",
	"*DayandNight",
	"*Bar_Exp",
	"*Exp_Num",
	"*Potion_ShortKey",

	"*RunAndWalk",
	"*Camera_Hand",
	"*Camera_Auto",
	"*Camera_Fix",
	"*Mini_Map",
	"*CarStatus",
	"*InvenTory",
	"*Skill",
	"*Party",
	"*Quest",
	"*System",
	"*InvenTory_Item",
	"*Drop_Item",
	"*Monster",
	"*Message",


	"*Battle_Message",
	"*Normal_Message",

	"*Level_Message2-1",
	"*Level_Message2-2",
	"*Level_Message3",
	"*Level_Message4",
	"*Level_Message5",
	"*Level_Message6-1",
	"*Level_Message6-2",
	"*Level_Message7",
	"*Level_Message8",
	"*Level_Message9-1",
	"*Level_Message9-2",
	"*Level_Message10-1",
	"*Level_Message10-2",
	
	"*Special_Message8_Mecha",
	"*Special_Message8_Fighter",
	"*Special_Message8_Pikeman",
	"*Special_Message8_Archer",
	"*Special_Message8_Knight",
	"*Special_Message8_Atalanta",
	"*Special_Message8_Priestess",
	"*Special_Message8_Magician",
	"*Special_Message9",
	"", //이거 안쓰면 좆된다

};
*/

/*----------------------------------------------------------------------------*
*								KeyDown 			
*-----------------------------------------------------------------------------*/	
//int sinTestMessageIndex = 0;
void cPCBANGPET::KeyDown()
{
}
/*----------------------------------------------------------------------------*
*							도움말 파일을 읽어온다	
*-----------------------------------------------------------------------------*/	
int cPCBANGPET::GetFileData()
{
	return TRUE;
}
/*----------------------------------------------------------------------------*
*						메세지를 보여준다								
*-----------------------------------------------------------------------------*/	
int cPCBANGPET::PetMessage(char *Id , int Index) //채팅창 메세지
{
	return TRUE;
}

int cPCBANGPET::DrawPetMessage()
{
	return TRUE;
}

int cPCBANGPET::PetMessageHelp(char *Id) //상단 도움말 메세지
{
	return TRUE;
}

//Pet 사용여부와 로딩등을 체크한다
int cPCBANGPET::CheckPetData() 
{

	//3초간 딜레이를 준후 로딩한다 호동프린스의 간곡한 부탁 -0-
	if(LoadingPet == 0 ){
		LoadingPet = 1;
		return FALSE;

	}
	if( PetShow == 1 && PetKind == 0){
		PetKind = 1;
	}

	//if(!smConfig.DebugMode)return FALSE; //요기는 난중에 빼줘야한다
	//if(sinChar->Level >=10 )return FALSE;
	ShowPet();//Pet을 보여준다
	PetShow = 1; //일단은 보여지는걸루 한다

	return TRUE;
}

//랜덤 메세지
//DWORD dwRandomMsgTime = 0;
int cPCBANGPET::PetRandomNormalMessage()
{

	if(!PetKind || !PetShow)return FALSE;	

	return TRUE;
}
//int PetExpMessage[] = {5,10,20,30,35,40,50,60,70,80,90,100};
//int PetExpIndex = 0;
//int ExpMessageFlag = 0;
int cPCBANGPET::PetRandomBattleMessage()
{
	int RandomNum = 0;
	int i = 0;
	return TRUE;
}

//Pet을 호출한다
int cPCBANGPET::ShowPet()
{
	if(!PetKind) return FALSE;
	//Pet을 호출한다
	switch(PetKind){
		case 1:
			g_HoPCBangAddPet(lpCurPlayer, HoPCBangPet::Type::BurstP);
		break;
		case 2:
			g_HoPCBangAddPet(lpCurPlayer, HoPCBangPet::Type::BurstS);
		break;
		case 3:
			g_HoPCBangAddPet(lpCurPlayer, HoPCBangPet::Type::BurstL);
		break;
		case 4:
			g_HoPCBangAddPet(lpCurPlayer, HoPCBangPet::Type::BurstD);
		break;
	}

	return TRUE;
}
int cPCBANGPET::ClosePet()
{
	
	PetShow = 0;
	g_HoPCBangDeletePet(lpCurPlayer); // PC 방이 아니거나 시간이 다되었으면 사라진다.
	
	return TRUE;
}
int cPCBANGPET::PetOnOff(char *szBuff)
{
	return TRUE;
}