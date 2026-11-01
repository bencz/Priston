#include "app/sinLinkHeader.h"
#include "game/skills/morion/knight/KnightSkills.h"

int F_Sword_Blast()
{
	//할일엄따	
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_HolyBody()	
{
	pUseSkill->UseTime = SkillLevels<SKILL_HOLY_BODY, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	sinSwitchSkill(pUseSkill);
	return TRUE;
}

int F_Physical_Traning()
{
	//할일엄따
	return TRUE;
}

int F_Double_Crash()
{
	//할일엄따
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Holy_Valor()
{

	pUseSkill->UseTime = SkillLevels<SKILL_HOLY_VALOR, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	sinSwitchSkill(pUseSkill);
	return TRUE;
}

int F_Brandish()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Piercing()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Drastic_Spirit()
{
	pUseSkill->UseTime = SkillLevels<SKILL_DRASTIC_SPIRIT, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	sinSwitchSkill(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_S_Mastery()
{
	
	return TRUE;
}

int F_D_Inhalation()
{
	pUseSkill->UseTime = SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SwitchSkill(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE; 
}

int F_Holy_Incantation()
{
	sinUseManaStamina(pUseSkill); 
	return TRUE;
}

int F_Grand_Cross()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;

}

int F_Divine_Piercing()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Godly_Shield()
{
	pUseSkill->UseTime = SkillLevels<SKILL_GODLY_SHIELD, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SwitchSkill(pUseSkill);
	return TRUE;
}

int F_God_Bless()
{
	pUseSkill->UseTime = SkillLevels<SKILL_GOD_BLESS, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Sword_Of_Justice()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Soul_Breaker()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Crescent_Moon()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Saint_Blade()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

// The caster's icon comes with the self cast (OpenPlayTierFiveSkill), a player's from the server.
int F_Holy_Benedic()
{
	pUseSkill->UseTime = SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>()[pUseSkill->Point-1];
	sinUseManaStamina(pUseSkill);
	return TRUE;
}
