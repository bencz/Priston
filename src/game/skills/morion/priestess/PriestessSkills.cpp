#include "app/sinLinkHeader.h"
#include "game/skills/morion/priestess/PriestessSkills.h"

int F_Healing()
{
	//에이 나두 할일엄떠여...
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_HolyBolt()
{
	//으앙 난 모하라구
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_M_Spark()
{
	//흑흑 일좀 시켜줘여...
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_HolyMind()
{
	//으앙 나두 할일이 엄떠여...
	sinUseManaStamina(pUseSkill);	
	return TRUE;
}

int F_Meditation()
{
	return TRUE;
}

int F_Divine_Lightning()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Holy_Reflection()
{
	pUseSkill->UseTime = SkillLevels<SKILL_HOLY_REFLECTION, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Grand_Healing()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Vigor_Ball()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Resurrection()
{
	sinUseManaStamina(pUseSkill); //
	return TRUE;
}

int F_Extinction()
{
	sinUseManaStamina(pUseSkill); //
	return TRUE;
}

int F_Virtual_Life() //요놈참 문제일세
{
	//sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill); //Set함수에서 해준다
	//sinSwitchSkill(pUseSkill); 
	//cInvenTory.SetItemToChar(); //셋팅을 변경한다 
	return TRUE;
}

int F_Glacial_Spike()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Regeneration_Field()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Chain_Lightning()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Summon_Muspell()
{
	pUseSkill->UseTime = SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::Time>()[pUseSkill->Point-1];
	sinUseManaStamina(pUseSkill); //소환물은 어케해야할지 대기
	sinContinueSkillSet(pUseSkill);
	return TRUE;
}

int F_Spirit_Impact()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Piercing_Ice()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Summon_Ramiel()
{
	pUseSkill->UseTime = SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Time>()[pUseSkill->Point-1];
	sinUseManaStamina(pUseSkill);
	sinContinueSkillSet(pUseSkill);
	return TRUE;
}

int F_Blessing_Krishna()
{
	pUseSkill->UseTime = SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}
