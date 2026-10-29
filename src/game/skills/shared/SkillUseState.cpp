/*----------------------------------------------------------------------------*
*	파일명 :  Tempskron.cpp	
*	하는일 :  템스크론 스킬 
*	작성일 :  최종업데이트 1월
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	

#include "app/sinLinkHeader.h"
#include "game/world/field.h"

//CheckCharForm();//인증
//ReformCharForm();//재
/*----------------------------------------------------------------------------*
*								전역변수 			
*-----------------------------------------------------------------------------*/	
int CheckMana;		//사용될 마나량 
int CheckStamina;	//사용될 스테미나 량 
int CheckMastery;	//사용가능 숙련도 

int NotUseSkillElement[3] ={0,0,0};	//요구치를 충족하지 못한다면  

//수정햇음!!
int sinMasterSkill_Money[SKILL_SLOT_COUNT] = {500,1000,1500,2000,3000,5000,7000,9000,10000,12000,15000,20000,25000,30000,35000,40000,50000,60000,70000,80000};	
int sinMasterSkill_PlusMoney[SKILL_SLOT_COUNT] = {500,600,700,800,1000,1200,1400,1600,2000,2500,3000,4000,5000,6000,7000,8000,10000,12000,14000,16000};	


#define GROUP_MECHANICIAN		0x01000000
#define GROUP_FIGHTER			0x02000000
#define GROUP_PIKEMAN			0x03000000
#define	GROUP_ARCHER			0x04000000



// Uses per mastery step by slot; tier 5 continues tier 4's step.
int sinMasteryIncreaIndex[SKILL_SLOT_COUNT] = {5,5,5,5,7,7,7,7,9,9,9,9,14,15,16,17,18,19,20,21};


//유지형스킬을 무기가바뀔때 취소한다
int ContinueSkillCancelFlag = 0;


//extern sSKILL  *pUseSkill; //사용하기전에 값을 셋팅해준다 
//////////////////// 지속 스킬 사용시 쓰일 변수 

//0 어택 레이팅   1 데미지 2 디펜스 3 흡수력 4 속도  
int SkillTextColor[10] = {0,0,0,0,0,0,0,0,0,0};

//현재 사용중인 스킬을 다시 사용할수없다 
int CheckContinueSkillUse(sSKILL *pSkill)
{
	for(int i=0 ; i < 10 ; i++){ 
		if(ContinueSkill[i].Flag && ContinueSkill[i].CODE == pSkill->CODE){
			return FALSE;
		}
	}
	return TRUE;	
}
///////////////////////////공통 
int ContinueSkillUse(sSKILL *pSkill,int Time)
{
	for(int i=0 ; i < 10 ; i++){
		if(!ContinueSkill[i].Flag){
			memcpy(&ContinueSkill[i],pSkill,sizeof(sSKILL));
			ContinueSkill[i].Flag = 1;
			ContinueSkill[i].UseTime = Time;
			return i+1;
		}
	}
	return FALSE;
}

//스킬을 스위치한다 (모라이온 템스크론 같이 쓴다)
DWORD sinSkillswitchCODE[10][10] = {
	{SKILL_PHYSICAL_ABSORB,SKILL_MAXIMIZE,SKILL_AUTOMATION,SKILL_METAL_ARMOR,0},
	{SKILL_EXTREME_SHIELD,SKILL_SPARK_SHIELD,0},
	{SKILL_CONCENTRATION,SKILL_SWIFT_AXE,0},
	{SKILL_FALCON,SKILL_GOLDEN_FALCON,SKILL_SCOUT_HAWK,0},
	{SKILL_DIVINE_INHALATION,SKILL_GODLY_SHIELD,0},
	{SKILL_BERSERKER,SKILL_BLOODY_BERSERKER,0},
	{SKILL_SPIRIT_ELEMENTAL,SKILL_THIRD_ANIMA,0},
	{STONE_R_FIRECRYTAL,STONE_R_ICECRYTAL,STONE_R_LINGHTINGCRYTAL,0},
	{STONE_A_FIGHTER,STONE_A_MECHANICIAN,STONE_A_PIKEMAN,STONE_A_ARCHER,STONE_A_KNIGHT,STONE_A_ATALANTA,STONE_A_MAGICIAN,STONE_A_PRIESTESS,0},
	0};

void SwitchSkill(sSKILL *pSkill)    
{
	int CodeLine = 0; 
	for(int i = 0; i < 10 ; i++){
		for(int j = 0; j < 10 ; j++){
			if(sinSkillswitchCODE[i][j]){
				if(sinSkillswitchCODE[i][j] == pSkill->CODE){
					CodeLine = i+1;
					break;
				}
			}
		}
	}
	
	if(CodeLine){
		for(int k = 0; k < 10 ; k++){
			if(ContinueSkill[k].Flag){
				for(int t = 0; t < 10 ; t++){
					if(ContinueSkill[k].CODE == sinSkillswitchCODE[CodeLine-1][t]){
						if(sinSkillswitchCODE[CodeLine-1][t] == pSkill->CODE)continue;
						ContinueSkill[k].Flag = 0;ContinueSkill[k].UseTime = 0;ContinueSkill[k].CheckTime =0;
						//유지형 아이콘에서 쓰인다
						ContinueSkill[k].IconFlag = 0;
						ContinueSkill[k].IconPosiX = 0;
						ContinueSkill[k].IconTime = 0;
						ContinueSkill[k].IconAlpha = 0;
						ContinueSkill[k].MatIcon = 0;

						cInvenTory.SetItemToChar();
						SendCancelSkillToServer( sinSkillswitchCODE[CodeLine-1][t]  ,ContinueSkill[k].Point  , 0 , 0 ); //스킬이 취소될때 서버에 알려준다 
						break;
					}
				}
			}
		}
	}
}

//지속적으로 사용중인 스킬을 
void CheckContinueSkill()
{
	int Cancel = 0; 
	for(int i=0 ; i < 10 ; i++){ 
		if(ContinueSkill[i].Flag){
			//무기가 바뀌었으면 스킬을 꺼준다 
			/*
			if(ContinueSkillCancelFlag || !sInven[1].ItemIndex ){
				Cancel = 1;
				ContinueSkillCancelFlag = 0;
			}
			if(sInven[1].ItemIndex  && 
				(cInvenTory.InvenItem[sInven[1].ItemIndex-1].sItemInfo.CODE & sinITEM_MASK2) != sinDS1){
					Cancel = 1;

			}
			if(Cancel){
				switch(ContinueSkill[i].CODE){
					case SKILL_EXTREME_SHIELD:
					case SKILL_SPARK_SHIELD:
					case SKILL_DIVINE_INHALATION:
						ContinueSkill[i].CheckTime = ContinueSkill[i].UseTime*70;
					break;

				}
				Cancel =0;
			}
			*/

			//캐릭 사망시 
			if( sinGetLife() ==0 && ( ContinueSkill[i].CODE != SKILL_FORCE_ORB  && ContinueSkill[i].CODE != CHANGE_JOB3_QUEST&& ContinueSkill[i].CODE != CHANGE_JOB5_QUEST&& ContinueSkill[i].CODE != CHANGE_ELEMENTARY_QUEST&& ContinueSkill[i].CODE !=CLANSKILL_ATTACK && ContinueSkill[i].CODE !=CLANSKILL_EVASION && ContinueSkill[i].CODE !=CLANSKILL_ABSORB &&
				ContinueSkill[i].CODE != SCROLL_P_CRITICAL && ContinueSkill[i].CODE != SCROLL_P_EVASION &&
				ContinueSkill[i].CODE != BOOSTER_ITEM_LIFE && ContinueSkill[i].CODE != BOOSTER_ITEM_MANA && ContinueSkill[i].CODE != BOOSTER_ITEM_STAMINA)) // 박재원 - 부스터 아이템
			{  
				ContinueSkill[i].CheckTime = ContinueSkill[i].UseTime*70; //continue 스킬 초기화
			}
			//캐릭 마을로 왔을시
			if(ContinueSkill[i].CODE != SKILL_HOLY_VALOR && ContinueSkill[i].CODE != SKILL_DRASTIC_SPIRIT && ContinueSkill[i].CODE != SKILL_HOLY_BENEDIC && SKILL_FORCE_ORB != ContinueSkill[i].CODE
				&& CHANGE_JOB3_QUEST != ContinueSkill[i].CODE && CHANGE_JOB5_QUEST != ContinueSkill[i].CODE &&ContinueSkill[i].CODE != CHANGE_ELEMENTARY_QUEST&& ContinueSkill[i].CODE !=CLANSKILL_ATTACK && ContinueSkill[i].CODE !=CLANSKILL_EVASION && ContinueSkill[i].CODE !=CLANSKILL_ABSORB&&
				ContinueSkill[i].CODE != SCROLL_P_CRITICAL && ContinueSkill[i].CODE != SCROLL_P_EVASION &&
				ContinueSkill[i].CODE != BOOSTER_ITEM_LIFE && ContinueSkill[i].CODE != BOOSTER_ITEM_MANA && ContinueSkill[i].CODE != BOOSTER_ITEM_STAMINA) // 박재원 - 부스터 아이템
			{
				if(lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State == FIELD_STATE_VILLAGE){
					if(ContinueSkill[i].CODE == SKILL_VIRTUAL_LIFE)sinVirtualLifeTime = 0; //버추얼라이프 초기화
							
					ContinueSkill[i].CheckTime = ContinueSkill[i].UseTime*70; //continue 스킬 초기화
				}
			}
			
			ContinueSkill[i].CheckTime++;
			//공성전 관련 
			if(ContinueSkill[i].CODE == CLANSKILL_ABSORB || ContinueSkill[i].CODE == CLANSKILL_ATTACK || ContinueSkill[i].CODE == CLANSKILL_EVASION || ContinueSkill[i].CODE ==CHANGE_ELEMENTARY_QUEST){
				//시간을 흐르지 않게 한다.
				ContinueSkill[i].CheckTime--;
			}
			if((ContinueSkill[i].UseTime*70) < ContinueSkill[i].CheckTime){	
				if(ContinueSkill[i].CODE == CHANGE_JOB3_QUEST){ //퀘스트를 한단계 내린다
					if(sinQuest_ChangeJob4.Monster[1])
						sinQuest_ChangeJob4.State--;
					sinQuest_ChangeJob4.Monster[0] = 0; //몬스터수 초기화
					sinQuest_ChangeJob4.Kind = 0;
					SetQuestBoard();
					cMessageBox.ShowMessage(MESSAGE_CHANGEJOB4_FAIL);
					sinPlaySound(SIN_SOUND_FAILD_MIXITEM); //실패 사운드 
				}
				
				ContinueSkill[i].Flag = 0;
				ContinueSkill[i].UseTime = 0;
				ContinueSkill[i].CheckTime =0;

				//유지형 아이콘에서 쓰인다
				ContinueSkill[i].IconFlag = 0;
				ContinueSkill[i].IconPosiX = 0;
				ContinueSkill[i].IconTime = 0;
				ContinueSkill[i].IconAlpha = 0;
				ContinueSkill[i].MatIcon = 0;


				cInvenTory.SetItemToChar(); //스텟을 바꿔준다 (색이있을경우는 스위치로 바꿔준다)
				switch(ContinueSkill[i].CODE){
				case SKILL_EXTREME_SHIELD:
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					cInvenTory.SetItemToChar();
					break;
				case SKILL_PHYSICAL_ABSORB:
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_ABSORB] = SIN_TEXT_COLOR_WHITE;
					break;
				case SKILL_AUTOMATION:	//일단은 이렇게 한다 (젠장 나두 이젠 모르겠다!)
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();

					break;
				case SKILL_MAXIMIZE:	
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();

					break;
				case SKILL_DRASTIC_SPIRIT:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_DEFENSE] = SIN_TEXT_COLOR_WHITE;
					break;
				case SKILL_WINDY: //명중력 상승 
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_ATTACK_RATE] = SIN_TEXT_COLOR_WHITE;
				case SKILL_METAL_ARMOR:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_DEFENSE] = SIN_TEXT_COLOR_WHITE;
					break;
				case SKILL_SPARK_SHIELD:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_DEFENSE] = SIN_TEXT_COLOR_WHITE;
					break;
				case SKILL_CONCENTRATION:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_ATTACK_RATE] = SIN_TEXT_COLOR_WHITE;
					break;
				case SKILL_SWIFT_AXE:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					break;
				case SKILL_DIVINE_INHALATION:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					break;
				case SKILL_COMPULSION:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					SkillTextColor[SIN2_DEFENSE] = SIN_TEXT_COLOR_WHITE;
					break;
				case CLANSKILL_ABSORB:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					break;
				case CLANSKILL_ATTACK:
					ContinueSkill[i].PlusState[0] = 0;
					cInvenTory.SetItemToChar();
					break;
				}
				
				memset(&ContinueSkill[i],0,sizeof(sSKILL));
			}
		}
	}
}


//요구 조건을 검사한다 
int RequireStateCheck(int Mana)
{

	if(pUseSkill)
	{
		CheckStamina	= pUseSkill->Skill_Info.UseStamina[0]+(pUseSkill->Skill_Info.UseStamina[1]*(pUseSkill->Point-1 ));

		// 박재원 - 근력 리듀스 포션
		if(chaPremiumitem.m_StaminaReducePotiontime > 0)
		{
			CheckStamina = CheckStamina - (CheckStamina * chaPremiumitem.m_StaminaReducePotionValue / 100);
		}
	}

	if((sinGetMana() - Mana) >=0 && (sinGetStamina() - CheckStamina) >= 0 && pUseSkill->UseSkillFlag ){
		return TRUE;
	}
	if((sinGetMana() - Mana) < 0)
		NotUseSkillElement[0] = 1;
	else
		NotUseSkillElement[0] = 0;

	if((sinGetStamina() - CheckStamina) < 0)
		NotUseSkillElement[1] = 1;
	else
		NotUseSkillElement[1] = 0;

	if(!pUseSkill->UseSkillFlag)
		NotUseSkillElement[2] = 1;
	else
		NotUseSkillElement[2] = 0;

	if((sinGetMana() - Mana) >=0 && (sinGetStamina() - CheckStamina) >= 0 && pUseSkill->UseSkillFlag ){
		return TRUE;
	}
	
	return FALSE;
}


////////////////////////////메카니션
