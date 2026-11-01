#include "app/sinLinkHeader.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/world/field.h"
#include "game/skills/tempskron/pikeman/PikemanSkills.h"

int F_Pike_Wind()
{//파이크 윈드

	CheckMana = SkillLevels<SKILL_PIKE_WIND, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		if(pUseSkill->Skill_Info.UseWeaponCode[0] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
			CheckCharForm();
			sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
			sinSetStamina(sinGetStamina() - CheckStamina);
			cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
			pUseSkill->Mastery =0; //사용후 마스터리 초기화 
			cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  
			ReformCharForm();
			pUseSkill->UseSKillIncreCount++;
			if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
				pUseSkill->UseSKillIncreCount = 0;
				pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

			}

			return TRUE;

		}
	}

	return FALSE;

}

int F_Ice_Attribute()
{//아이스 어트리뷰트 

	/////// 캐릭터 수치를 변경한다 
	cInvenTory.SetItemToChar();

	return TRUE;
}

int F_Critical_Hit()
{//크리티컬 힛

	CheckMana = SkillLevels<SKILL_CRITICAL_HIT, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		CheckCharForm();
		sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
		sinSetStamina(sinGetStamina() - CheckStamina);
		cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
		pUseSkill->Mastery =0; //사용후 마스터리 초기화 
		cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  

		ReformCharForm();
		pUseSkill->UseSKillIncreCount++;
		if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
			pUseSkill->UseSKillIncreCount = 0;
			pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

		}

		return TRUE;

	}
	return FALSE;

}

int F_Jumping_Crash()  
{//점핑 크래쉬 

	CheckMana = SkillLevels<SKILL_JUMPING_CRASH, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		for(int i=0;i<8;i++){
			if(pUseSkill->Skill_Info.UseWeaponCode[i] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
				CheckCharForm();
				sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
				sinSetStamina(sinGetStamina() - CheckStamina);
				cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
				pUseSkill->Mastery =0; //사용후 마스터리 초기화 
				cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  

				ReformCharForm();
				pUseSkill->UseSKillIncreCount++;
				if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
					pUseSkill->UseSKillIncreCount = 0;
					pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

				}

				return TRUE;

			}
		}
	}

	return FALSE;

}

int F_Ground_Pike()
{//그라운드 스파이크 
	CheckMana = SkillLevels<SKILL_GROUND_PIKE, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		if(pUseSkill->Skill_Info.UseWeaponCode[0] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
			CheckCharForm();
			sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
			sinSetStamina(sinGetStamina() - CheckStamina);
			cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
			pUseSkill->Mastery =0; //사용후 마스터리 초기화 
			cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  

			ReformCharForm();
			pUseSkill->UseSKillIncreCount++;
			if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
				pUseSkill->UseSKillIncreCount = 0;
				pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

			}

			return TRUE;

		}
	}

	return FALSE;

}

int F_Tornado_Pike()
{//토네이도  

	CheckMana = SkillLevels<SKILL_TORNADO, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		if(pUseSkill->Skill_Info.UseWeaponCode[0] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
			CheckCharForm();
			sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
			sinSetStamina(sinGetStamina() - CheckStamina);
			cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
			pUseSkill->Mastery =0; //사용후 마스터리 초기화 
			cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  
			ReformCharForm();
			pUseSkill->UseSKillIncreCount++;
			if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
				pUseSkill->UseSKillIncreCount = 0;
				pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

			}

			return TRUE;

		}
	}

	return FALSE;

}

int F_Weapone_Defence_Mastery()
{//웨폰 디펜스 마스터리
	/////// 캐릭터 수치를 변경한다 
	cInvenTory.SetItemToChar();

	return TRUE;
}

int F_Expansion()
{//익스펜션 

	CheckMana = SkillLevels<SKILL_EXPANSION, SkillColumn::UseMana>()[pUseSkill->Point-1];

	/*
	if( chaPremiumitem.m_ManaReducePotiontime > 0 )	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}
	*/

	// 장별 - 테리 속성
	if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션
	{
		CheckMana = CheckMana - ((CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100) + (CheckMana * 20 / 100));
	}

	else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
	{
		CheckMana = CheckMana - (CheckMana * chaPremiumitem.m_ManaReducePotionValue / 100);
	}

	else if( chaPremiumitem.m_TerryTime > 0  && sinChar->GravityScroolCheck[1] == 1)
	{
		CheckMana = CheckMana - (CheckMana * 20 / 100);
	}

	if(RequireStateCheck(CheckMana)){
		for(int i=0;i<8;i++){
			if(pUseSkill->Skill_Info.UseWeaponCode[i] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //

				CheckCharForm();
				sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
				sinSetStamina(sinGetStamina() - CheckStamina);
				cSkill.CheckSkillMasteryForm(pUseSkill); // 스킬 마스터리를 체크한다
				pUseSkill->Mastery =0; //사용후 마스터리 초기화 
				cSkill.ReformSkillMasteryForm(pUseSkill);// 스킬 마스터리 갱신  

				ReformCharForm();
				pUseSkill->UseSKillIncreCount++;
				if(pUseSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[pUseSkill->Skill_Info.SkillNum]+((pUseSkill->Point-1)/3)){
					pUseSkill->UseSKillIncreCount = 0;
					pUseSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

				}

				return TRUE;
			}
		}
	}

	return FALSE;

}

int F_Venom_Spear()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Vanish()
{
	pUseSkill->UseTime = SkillLevels<SKILL_VANISH, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);  
	sinUseManaStamina(pUseSkill);
	
	return TRUE;
}

int F_Critical_Mastery()
{
	return TRUE;
}

int F_Chain_Lance()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Assassin_Eye()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Charging_Strike()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Vague()
{
	pUseSkill->UseTime = SkillLevels<SKILL_VAGUE, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Shadow_Master()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Dancing_Reaper()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Final_Spear()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Amplified()
{
	pUseSkill->UseTime = SkillLevels<SKILL_AMPLIFIED, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Side_Spin_Attack()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}
