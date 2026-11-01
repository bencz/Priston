#include "app/sinLinkHeader.h"
#include "game/skills/morion/atalanta/AtalantaSkills.h"

int F_S_Strike()
{
	//할일엄따
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Farina()
{
	//할일 엄따
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_D_Mastery()
{
	//으앙~~ 나두 할일엄따
	
	return TRUE;
}

int F_V_Spear()
{
	//으아아앙 나두 할일이 엄떠여 ㅜ.ㅜ 
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Windy()
{
	
	pUseSkill->UseTime = SkillLevels<SKILL_WINDY, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill); 
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Twist_Javelin()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Soul_Sucker()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Fire_Javelin()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Split_Javelin()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_T_Of_Valhalla()
{
	//sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	//sinSwitchSkill(pUseSkill); //지금 현제는 스위치할게 엄따 
	//cInvenTory.SetItemToChar(); //셋팅을 변경한다 

	if(!pUseSkill->SkillTaget_CODE)
		SetT_Of_ValhallaFlag2 = 1;


	return TRUE;
}

int F_Lightning_Javelin()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Storm_Javelin()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Hall_Of_Valhalla()
{
	//잠시대기
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_X_Rage()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Frost_Javelin()
{
	pUseSkill->UseTime = SkillLevels<SKILL_FROST_JAVELIN, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Vengeance()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

// Talaria's icon comes from the server (smTRANSCODE_TALARIA).
int F_Talaria()
{
	pUseSkill->UseTime = SkillLevels<SKILL_TALARIA, SkillColumn::Time>()[pUseSkill->Point-1];
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Galaxy_Coup()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Summon_Arcuda()
{
	pUseSkill->UseTime = SUMMON_SKILL_TIME;
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	ResetSummonMode( SKILL_SUMMON_ARCUDA );
	return TRUE;
}

int F_Snippy_Fear()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}
