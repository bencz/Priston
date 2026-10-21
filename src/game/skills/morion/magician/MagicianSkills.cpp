#include "app/sinLinkHeader.h"
#include "game/skills/morion/magician/MagicianSkills.h"

int F_Agony()
{
	short TempLife,TempLife2,TempMana;
	sinUseManaStamina(pUseSkill);	
	TempLife = (short)(((float)sinChar->Life[1]/100.0f)*(float)Agony_ConvLife[pUseSkill->Point-1]);
	TempMana = (short)(((float)sinChar->Mana[1]/100.0f)*(float)Agony_ConvLife[pUseSkill->Point-1]);
	if((sinGetLife()-TempLife) > 0){
		TempLife2 = sinGetLife()-TempLife;
		sinSetLife(TempLife2);
		TempMana = sinGetMana()+TempMana;
		sinSetMana(TempMana);
	
	};
	
	//
	//sinSetLife

	return TRUE;
}

int F_FireBolt()
{
	//메롱
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Zenith()
{
	//pUseSkill->Time[1] = Zenith_Time[pUseSkill->Point-1];
	pUseSkill->UseTime = Zenith_Time[pUseSkill->Point-1]; 
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);	
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_FireBall()
{
	//모라이온 끝!
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Mental_Mastery()
{
	return TRUE;
}

int F_Watornado()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Enchant_Weapon()
{

	//pUseSkill->UseTime = Enchant_Weapon_Time[pUseSkill->Point-1];
	//sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Dead_Ray()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Energy_Shield()
{
	pUseSkill->UseTime = Energy_Shield_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Diastrophism()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Spirit_Elemental()
{
	pUseSkill->UseTime = Spirit_Elemental_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_D_Sword()
{
	pUseSkill->UseTime = Dancing_Sword_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Fire_Elemental() //조금 생각해봐야함
{
	pUseSkill->UseTime = 6*60;;
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SummonSkillCodeIndex[1] = 1; // Match the server's automatic mode on every summon.
	return TRUE;
}

int F_Flame_Wave()
{
	sinUseManaStamina(pUseSkill); //소환물은 어케해야할지 대기
	return TRUE;
}

int F_Distortion()
{
	pUseSkill->UseTime = Distortion_Time[pUseSkill->Point-1];
	//sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	//cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	
	return TRUE;
}

int F_Meteo()
{
	sinUseManaStamina(pUseSkill); //소환물은 어케해야할지 대기
	return TRUE;
}

int F_ZenithFromServer(int Time) //파티원에 적용시키기위해서 서버에서 받아온다 
{
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = 1;
			ContinueSkill[i].CODE = SKILL_ZENITH;
			ContinueSkill[i].Time[1] = Time;
			ContinueSkill[i].PartyFlag = 1;
			break;

		}
	}
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}
