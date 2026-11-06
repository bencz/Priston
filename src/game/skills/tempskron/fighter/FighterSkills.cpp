#include "app/sinLinkHeader.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/world/field.h"
#include "game/skills/tempskron/fighter/FighterSkills.h"

int F_Melee_Mastery()
{//밀리 마스터리 

	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Fire_Attribute()
{//파이어 어트리뷰트 

	/////// 캐릭터 수치를 변경한다 
	cInvenTory.SetItemToChar();

	return TRUE;
}

int F_Raving()
{//레이빙 

	float CheckLife = 0;

	CheckMana = SkillLevels<SKILL_RAVING, SkillColumn::UseMana>()[pUseSkill->Point-1];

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

	CheckLife = (float)((SkillLevelRates<SKILL_RAVING, SkillColumn::UseLife>()[pUseSkill->Point-1]/10)/sinChar->Life[1])*100;
	
	if(RequireStateCheck(CheckMana)){
		if( (int)CheckLife <= sinGetLife()){
			for(int i=0;i<8;i++){
				if(pUseSkill->Skill_Info.UseWeaponCode[i] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
					CheckCharForm();
					sinSetMana(sinGetMana() - CheckMana);	    //사용된 마나 , 스테미나 , 숙련도 
					sinSetStamina(sinGetStamina() - CheckStamina);
					sinSetLife(sinGetLife()-(int)CheckLife);      //사용될때 라이프를 감소시킨다 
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
	}

	return FALSE;
}

int F_Impact()
{//임펙트 

	CheckMana = SkillLevels<SKILL_IMPACT, SkillColumn::UseMana>()[pUseSkill->Point-1];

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

	else if( chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1 )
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

int F_Triple_Impact()
{//트리플 임펙트 


	CheckMana = SkillLevels<SKILL_TRIPLE_IMPACT, SkillColumn::UseMana>()[pUseSkill->Point-1];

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

int F_Brutal_Swing()
{//부루탈 스윙


	CheckMana = SkillLevels<SKILL_BRUTAL_SWING, SkillColumn::UseMana>()[pUseSkill->Point-1];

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

int F_Roar()
{//로어 

	CheckMana = SkillLevels<SKILL_ROAR, SkillColumn::UseMana>()[pUseSkill->Point-1];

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
		//무기 코드에 상관없이 사용할수있다 
		//if(pUseSkill->Skill_Info.UseWeaponCode[0] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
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

		//}
	}

	return FALSE;
}

int F_RageOfZecram()
{//레이지 오브 자크람

	CheckMana = SkillLevels<SKILL_RAGE_OF_ZECRAM, SkillColumn::UseMana>()[pUseSkill->Point-1];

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

int F_Concentration()
{
	pUseSkill->UseTime = SkillLevels<SKILL_CONCENTRATION, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SwitchSkill(pUseSkill);
	cInvenTory.SetItemToChar();

	return TRUE;
}

int F_Avanging_Crash()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Swift_Axe()
{
	pUseSkill->UseTime = SkillLevels<SKILL_SWIFT_AXE, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SwitchSkill(pUseSkill);
	cInvenTory.SetItemToChar();

	return TRUE;
}

int F_Bone_Crash()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Destoryer()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Berserker()
{
	pUseSkill->UseTime = SkillLevels<SKILL_BERSERKER, SkillColumn::Time>()[pUseSkill->Point-1];
	// Berserker and Bloody Berserker end each other; the bloody one's grown body goes with it.
	if ( cSkill.SearchContiueSkill( SKILL_BLOODY_BERSERKER ) ) lpCurPlayer->AttackAnger = 0;
	SwitchSkill(pUseSkill);
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Cyclone_Strike()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Boost_Health()
{
	return TRUE;
}

int F_Down_Hit()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Power_Dash()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Mortal_Blow()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Bloody_Berserker()
{
	pUseSkill->UseTime = SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	SwitchSkill(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int RavingLifeCost( int point , int maxLife )
{
	return ( (int)( SkillLevelRates<SKILL_RAVING, SkillColumn::UseLife>()[point-1]*10 )*maxLife )/1000;
}
