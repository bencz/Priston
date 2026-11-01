#include "app/sinLinkHeader.h"
#include "game/skills/morion/magician/MagicianSkills.h"

int F_Agony()
{
	short TempLife,TempLife2,TempMana;
	sinUseManaStamina(pUseSkill);	
	TempLife = (short)(((float)sinChar->Life[1]/100.0f)*(float)SkillLevels<SKILL_AGONY, SkillColumn::ConvLife>()[pUseSkill->Point-1]);
	TempMana = (short)(((float)sinChar->Mana[1]/100.0f)*(float)SkillLevels<SKILL_AGONY, SkillColumn::ConvLife>()[pUseSkill->Point-1]);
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
	pUseSkill->UseTime = SkillLevels<SKILL_ZENITH, SkillColumn::Time>()[pUseSkill->Point-1];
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
	pUseSkill->UseTime = SkillLevels<SKILL_ENERGY_SHIELD, SkillColumn::Time>()[pUseSkill->Point-1];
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
	pUseSkill->UseTime = SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Time>()[pUseSkill->Point-1];
	// Spirit Elemental and Third Anima end each other.
	SwitchSkill(pUseSkill);
	sinEndEffect(lpCurPlayer, SKILL_THIRD_ANIMA);
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_D_Sword()
{
	pUseSkill->UseTime = SkillLevels<SKILL_DANCING_SWORD, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Fire_Elemental() //조금 생각해봐야함
{
	pUseSkill->UseTime = SUMMON_SKILL_TIME;
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	ResetSummonMode( SKILL_FIRE_ELEMENTAL );
	return TRUE;
}

int F_Flame_Wave()
{
	sinUseManaStamina(pUseSkill); //소환물은 어케해야할지 대기
	return TRUE;
}

int F_Distortion()
{
	pUseSkill->UseTime = SkillLevels<SKILL_DISTORTION, SkillColumn::Time>()[pUseSkill->Point-1];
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

int F_Silraphim()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Vis_Tenus()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Prima_Ignis()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

// The caster's icon comes with the self cast (OpenPlayTierFiveSkill), a player's from the server.
int F_Third_Anima()
{
	pUseSkill->UseTime = SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>()[pUseSkill->Point-1];
	sinUseManaStamina(pUseSkill);
	return TRUE;
}
