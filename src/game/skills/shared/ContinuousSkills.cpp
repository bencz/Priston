/*----------------------------------------------------------------------------*
*	파일명 :  Morayion.cpp	
*	하는일 :  모라이온의 스킬
*	작성일 :  최종업데이트 9월
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	

#include "app/sinLinkHeader.h"

/*----------------------------------------------------------------------------*
*						기본 설정 함수 	
*-----------------------------------------------------------------------------*/	
//스킬을 사용할수있는지를 체크한다 
DWORD sinNotToggleSkill_CODE[][5] = {
	{SKILL_HOLY_BODY,SKILL_HOLY_VALOR,SKILL_DRASTIC_SPIRIT,0},
	{SKILL_ZENITH,0},
	{SKILL_WINDY,0},
	{SKILL_HOLY_REFLECTION,0},
	{SKILL_SPIRIT_ELEMENTAL,0},
	{SKILL_DANCING_SWORD,0},
	{SKILL_CONCENTRATION,0},
	{SKILL_SWIFT_AXE,0},
	{SKILL_FALCON,0},
	{SKILL_GOLDEN_FALCON,0},
	{SKILL_SCOUT_HAWK,0},
	{SKILL_DIVINE_INHALATION,0},
	{SKILL_METAL_ARMOR,0},
	{SKILL_SPARK_SHIELD,0},
	{SKILL_VANISH,0},
	{SKILL_ALAS,0},
	{SKILL_INPES,0},
	{SKILL_BLIND,0},
	{SKILL_ADVENT_MIGAL,SKILL_ADVENT_MIDRANDA,0},
	{SKILL_RAIN_MAKER,0},
	{SKILL_RECALL_BLOODYKNIGHT,0},
	{SKILL_RAGE,0},
	{SKILL_DEEP_BREATH,0},
	{SKILL_NERVES_OF_STEEL,0},
	{SKILL_CREED,0},
	{SKILL_HARD_TRAINING,0},
	{SKILL_HYPER_SONIC,0},
	{SKILL_POWER_ENHANCEMENT,0},
	{SKILL_BLOODY_BERSERKER,0},
	{SKILL_GODLY_SHIELD,0},
	{SKILL_GOD_BLESS,0},
	{SKILL_FROST_JAVELIN,0},
	{SKILL_REGENERATION_FIELD,0},
	{SKILL_SUMMON_MUSPELL,0},
	{SKILL_FIRE_ELEMENTAL,0},
	{SKILL_DISTORTION,0},
//	{SKILL_COMPULSION,0}, // 장별 - 스킬밸런스 조정(10.08.10)
	{SKILL_MAGNETIC_SPHERE,0},
	{SKILL_METAL_GOLEM,0},
	{SKILL_BERSERKER,0},
	{SKILL_ASSASSIN_EYE,0},
	{SKILL_VAGUE,0},
	{SKILL_RECALL_WOLVERIN,0},
	{SKILL_SUMMON_ARCUDA,0},
	{SKILL_SUMMON_RAMIEL,0},
	{SKILL_BLESSING_KRISHNA,0},
	{SKILL_THIRD_ANIMA,0},
	//공성전 아이템 스킬
	{SCROLL_INVULNERABILITY,0},
	{SCROLL_CRITICAL,0},
	{SCROLL_EVASION,0},
	{STONE_R_FIRECRYTAL,0},
	{STONE_R_ICECRYTAL,0},
	{STONE_R_LINGHTINGCRYTAL,0},
	{STONE_A_FIGHTER,0},
	{STONE_A_MECHANICIAN,0},
	{STONE_A_PIKEMAN,0},
	{STONE_A_ARCHER,0},
	{STONE_A_KNIGHT,0},
	{STONE_A_ATALANTA,0},
	{STONE_A_MAGICIAN,0},
	{STONE_A_PRIESTESS,0},
	//{SKILL_TRIUMPH_OF_VALHALLA,SKILL_HALL_OF_VALHALLA,0},
	0,    //0을 써주지않으면 무한루프를 돌수있다
};

void GrantContinueSkill( DWORD code , int seconds , int point , int flag )
{
	sSKILL buff;
	ZeroMemory( &buff , sizeof(sSKILL) );
	buff.CODE = code;
	buff.UseTime = seconds;
	buff.Flag = flag;
	buff.Point = point;
	sinContinueSkillSet( &buff );
	// sinContinueSkillSet marks every buff as the player's own.
	for ( auto &skill : ContinueSkill )
		if ( skill.Flag && skill.CODE==code ) skill.Flag = flag;
}

int ContinueSkillValue( DWORD code , const int *table )
{
	const int index = cSkill.SearchContiueSkillIndex( code );
	if ( !index ) return 0;
	const int point = ContinueSkill[index-1].Point;
	return point>0 && point<=10 ? table[point-1] : 0;
}

// The new classes' buffs other players draw on this one (aura, companion), with the time left.
bool KeptClassSkill( const sSKILL &skill , DWORD &play , int &remainingMs )
{
	static const struct { DWORD Code; DWORD Play; } kept[] = {
		{ SKILL_ALAS , SKILL_PLAY_ALAS },
		{ SKILL_INPES , SKILL_PLAY_INPES },
		{ SKILL_ADVENT_MIGAL , SKILL_PLAY_ADVENT_MIGAL },
		{ SKILL_RAIN_MAKER , SKILL_PLAY_RAIN_MAKER },
		{ SKILL_ADVENT_MIDRANDA , SKILL_PLAY_ADVENT_MIDRANDA },
		{ SKILL_RAGE , SKILL_PLAY_RAGE },
		{ SKILL_DEEP_BREATH , SKILL_PLAY_DEEP_BREATH },
		{ SKILL_NERVES_OF_STEEL , SKILL_PLAY_NERVES_OF_STEEL },
		{ SKILL_CREED , SKILL_PLAY_CREED },
		{ SKILL_HARD_TRAINING , SKILL_PLAY_HARD_TRAINING },
	};
	if ( !skill.Flag ) return false;
	for ( const auto &entry : kept ) {
		if ( entry.Code!=skill.CODE ) continue;
		play = entry.Play;
		remainingMs = ( skill.UseTime*70 - skill.CheckTime )*1000/70;
		return remainingMs>0;
	}
	return false;
}

// Mana a skill costs after the Mana Reduce potion and the Terry gravity scroll.
int SkillManaCost( const sSKILL *lpSkill )
{
	if ( !lpSkill->Skill_Info.UseMana ) return 0;
	const int cost = lpSkill->Skill_Info.UseMana[lpSkill->Point - 1];
	int saved = 0;
	if ( chaPremiumitem.m_ManaReducePotiontime > 0 )
		saved += cost * chaPremiumitem.m_ManaReducePotionValue / 100;
	if ( chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1 )
		saved += cost * 20 / 100;
	return cost - saved;
}

int sinCheckSkillUseOk(sSKILL *lpSkill)
{ 

	ContinueSkillCancelFlag = 0; //이곳에서 초기화해준다 
	int i = 0;

	//SkillInfo 데이타를 검사한다 
	if(!cSkill.CheckCharSkillInfo())return FALSE;  

	const CLASS_SKILL_SET *skillSet = FindClassSkillSet( sinChar->JOB_CODE );
	if ( skillSet && (lpSkill->CODE & sinSKILL_MASK1)!=skillSet->Group )
		return FALSE;


	/*
	//마나와 스테미나를 한번더 체크한다 // 장별-마나 리듀스 썼을 경우
	if(lpSkill->Skill_Info.UseMana)
	{ 
		if( chaPremiumitem.m_ManaReducePotiontime > 0 )
		{
			if(sinGetMana() >= lpSkill->Skill_Info.UseMana[lpSkill->Point - 1] - (lpSkill->Skill_Info.UseMana[lpSkill->Point - 1] * chaPremiumitem.m_ManaReducePotionValue / 100) && 
				sinGetStamina() >= lpSkill->Skill_Info.UseStamina[0] + (lpSkill->Skill_Info.UseStamina[1]*(lpSkill->Point-1)))
			{
				return TRUE;
			}
			else
				return FALSE;
		}
		else
		{
			if((sinGetMana() - lpSkill->Skill_Info.UseMana[lpSkill->Point - 1]) < 0)
			return FALSE;
		}
	}

	if(lpSkill->Skill_Info.UseStamina[0]){
		if((sinGetStamina() - (lpSkill->Skill_Info.UseStamina[0] + (lpSkill->Skill_Info.UseStamina[1]*(lpSkill->Point-1)))) < 0 )
			return FALSE;

	}
	*/


	/*
	 //마나와 스테미나를 한번더 체크한다 // 장별-마나 리듀스 썼을 경우
	if(lpSkill->Skill_Info.UseMana)
	{ 
		if(chaPremiumitem.m_ManaReducePotiontime > 0) // 박재원 - 마나 리듀스 사용중일 경우 스킬 사용가능한 마나도 함께 줄인다.
		{
			if(sinGetMana() - ( lpSkill->Skill_Info.UseMana[lpSkill->Point - 1] - (lpSkill->Skill_Info.UseMana[lpSkill->Point - 1] * chaPremiumitem.m_ManaReducePotionValue / 100) ) < 0)
				return FALSE;
		}
		else
		{
			if((sinGetMana() - lpSkill->Skill_Info.UseMana[lpSkill->Point - 1]) < 0)
				return FALSE;	    
		}  
	}
	*/

	if ( sinGetMana() < SkillManaCost( lpSkill ) )
		return FALSE;

	//토글되면 안되는 스킬을 체크해준다 
	int CntSkillNum = 0;  //스킬을 카운트 해준다
	int k = 0;
	
	int Index3 = 0; //포스오브네이처 
	if(Index3 = cSkill.SearchContiueSkillIndex(SKILL_FORCE_OF_NATURE)){
		if(ContinueSkill[Index3-1].Flag == 1 && lpSkill->CODE == SKILL_FORCE_OF_NATURE)
			return FALSE;
	}

	if(Index3 = cSkill.SearchContiueSkillIndex(SKILL_HALL_OF_VALHALLA)){
		if(ContinueSkill[Index3-1].Flag == 1 && lpSkill->CODE == SKILL_HALL_OF_VALHALLA)
			return FALSE;
	}

	while(1){
		if(!sinNotToggleSkill_CODE[CntSkillNum][0])break;    //지속형 스킬이 아니라면 while문을 빠져나온다.
		for(i = 0 ; 0 != sinNotToggleSkill_CODE[CntSkillNum][i] ; i++){
            if(sinNotToggleSkill_CODE[CntSkillNum][i] == lpSkill->CODE ){ //현재 사용된 지속형스킬을 찾는다.
				//같이 사용하면 안돼는 스킬을 체크해준다.
				for(k = 0 ; 0 != sinNotToggleSkill_CODE[CntSkillNum][k] ; k++){ 
					for( int j = 0 ; j < MAX_CONTINUE_SKILL ; j++){   
						if(ContinueSkill[j].Flag && ContinueSkill[j].CODE == sinNotToggleSkill_CODE[CntSkillNum][k]){
							return FALSE;
						}
					}
				}
			}
		}
		CntSkillNum++;  
	}


	int UseFlag  = 0; 
	int UseFlag2 = 0;

	if(lpSkill->Skill_Info.UseWeaponCode[0]){
		UseFlag = 1;
		for(int i=0;i<8;i++){
			if(lpSkill->Skill_Info.UseWeaponCode[i]){
				if(lpSkill->Skill_Info.UseWeaponCode[i] == (cInvenTory.InvenItem[sInven[0].ItemIndex-1].CODE&sinITEM_MASK2)){ //
					UseFlag2 = 1;
					break;
				}
			}
		}
	}

	//메탈아머 매특만 사용할수있음
	if(lpSkill->CODE == SKILL_METAL_ARMOR){
		if(sInven[2].ItemIndex){
			if(cInvenTory.InvenItem[sInven[2].ItemIndex-1].sItemInfo.JobCodeMask == sinChar->JobBitMask){
				if(lpSkill->UseSkillFlag){
					return TRUE;
				}
			}
		}
		return FALSE;
	}

	if(UseFlag){
		if(UseFlag2 && lpSkill->UseSkillFlag)
			return TRUE;
	}
	else{
		if(lpSkill->UseSkillFlag)
			return TRUE;
	}

	//////////// 아틀란타 방패던지기 , 쉴드 스트라이크
	if(lpSkill->CODE == SKILL_SHIELD_STRIKE || lpSkill->CODE == SKILL_SOUL_SUCKER || lpSkill->CODE == SKILL_EXTREME_SHIELD || lpSkill->CODE == SKILL_DIVINE_INHALATION || lpSkill->CODE == SKILL_SPARK_SHIELD || lpSkill->CODE == SKILL_GODLY_SHIELD){
		if(lpSkill->UseSkillFlag){
			if(lpSkill->Skill_Info.UseWeaponCode[0] == (cInvenTory.InvenItem[sInven[1].ItemIndex-1].CODE&sinITEM_MASK2)){ //
				return TRUE;
			}
		}
	}

	return FALSE;
}

//사용한 스킬의 기력과 마나를 소모한다
int sinUseManaStamina(sSKILL *lpSkill)
{
	/*
	if( chaPremiumitem.m_ManaReducePotiontime <= 0 )	// pluto 마나 리듀스 포션
	{
		if(lpSkill->Skill_Info.UseMana){
			sinSetMana(sinGetMana() - lpSkill->Skill_Info.UseMana[lpSkill->Point - 1]);
		}
	}
	else
	{
		if( lpSkill->Skill_Info.UseMana )
		{
			sinSetMana( sinGetMana() - ( lpSkill->Skill_Info.UseMana[ lpSkill->Point - 1] - (lpSkill->Skill_Info.UseMana[ lpSkill->Point - 1] * chaPremiumitem.m_ManaReducePotionValue / 100) )  );
		}
	}
	*/

	sinSetMana( sinGetMana() - SkillManaCost( lpSkill ) );


	// 박재원 - 근력 리듀스 포션
	if(lpSkill->Skill_Info.UseStamina[0])
	{
		if( chaPremiumitem.m_StaminaReducePotiontime <= 0 )
		{
			sinSetStamina(sinGetStamina() - (lpSkill->Skill_Info.UseStamina[0] + (lpSkill->Skill_Info.UseStamina[1]*(lpSkill->Point-1))));
		}
		else
		{
			sinSetStamina(sinGetStamina() - ( (lpSkill->Skill_Info.UseStamina[0] + (lpSkill->Skill_Info.UseStamina[1]*(lpSkill->Point-1)))
				- ( (lpSkill->Skill_Info.UseStamina[0] + (lpSkill->Skill_Info.UseStamina[1]*(lpSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100)) );
		}
	}

	cSkill.CheckSkillMasteryForm(lpSkill); // 스킬 마스터리를 체크한다
	lpSkill->Mastery =0; //사용후 딜레이값 초기화 
	cSkill.ReformSkillMasteryForm(lpSkill);

	
	lpSkill->UseSKillIncreCount++;
	if(lpSkill->UseSKillIncreCount >= sinMasteryIncreaIndex[lpSkill->Skill_Info.SkillNum]+((lpSkill->Point-1)/3)){
		lpSkill->UseSKillIncreCount = 0;
		lpSkill->UseSkillCount += USE_SKILL_MASTERY_COUNT;

	}

	return TRUE;
}

//지속적으로 사용될 스킬을 셋팅한다 
int sinContinueSkillSet(sSKILL *lpSkill)
{
	int i = 0;
	//에너지 쉴드만 예외처리(해외)
	if(lpSkill->CODE == SKILL_ENERGY_SHIELD|| lpSkill->CODE == SKILL_COMPULSION) // 장별 - 스킬밸런스 조정(10.08.10)
	{
		for( i = 0 ; i < MAX_CONTINUE_SKILL ; i++)
		{
			if(ContinueSkill[i].Flag )
			{
				if(ContinueSkill[i].CODE == SKILL_ENERGY_SHIELD || ContinueSkill[i].CODE == SKILL_COMPULSION) // 장별 - 스킬밸런스 조정(10.08.10)
				{
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					break;
				}
			}
		}
	}

	for(i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			memcpy(&ContinueSkill[i],lpSkill,sizeof(sSKILL));
			ContinueSkill[i].Flag = 1;
			cSkill.SearchSkillDoc(&ContinueSkill[i]);
			if((lpSkill->CODE != SKILL_FORCE_ORB && lpSkill->CODE != CHANGE_JOB3_QUEST && lpSkill->CODE != CHANGE_JOB5_QUEST &&lpSkill->CODE != CHANGE_ELEMENTARY_QUEST &&
				lpSkill->CODE != BOOSTER_ITEM_LIFE && lpSkill->CODE != BOOSTER_ITEM_MANA && lpSkill->CODE != BOOSTER_ITEM_STAMINA))  // 박재원 - 부스터 아이템
				ContinueSkill[i].MatIcon = 0;//초기화한번더해준다
			break;

		}
	}

	return TRUE;
}
//시간이 지나면 지속사용스킬셋팅을 초기화한다
int sinCheckContinueSkill()
{
	//템스크론 cpp에서 체크하고있음
	/*
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			ContinueSkill[i].Time[0]++;
			if(ContinueSkill[i].Time[0] >= ContinueSkill[i].Time[1]*70){
				memset(&ContinueSkill[i],0,sizeof(sSKILL));
				cInvenTory.SetItemToChar(); //셋팅을 변경한다 
			}
		}
	}
	*/
	return TRUE;
}
/*----------------------------------------------------------------------------*
*						스킬을 토글한다 
*-----------------------------------------------------------------------------*/	
int sinSwitchSkill(sSKILL *pSkill)
{
	/* 파티원 스킬때문에 스킬을 스위치하지않는다 
	int i = 0;
	switch(pSkill->CODE){
		case SKILL_HOLY_VALOR:
			for(i = 0; i < 10 ; i++){
				if(ContinueSkill[i].CODE == SKILL_HOLY_BODY || ContinueSkill[i].CODE == SKILL_DRASTIC_SPIRIT){
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					cInvenTory.SetItemToChar();

				}
			}
		break;
		case SKILL_HOLY_BODY:
			for(i = 0; i < 10 ; i++){
				if(ContinueSkill[i].CODE == SKILL_HOLY_VALOR || ContinueSkill[i].CODE == SKILL_DRASTIC_SPIRIT){
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					cInvenTory.SetItemToChar();
				}
			}
		break;
		case SKILL_DRASTIC_SPIRIT:
			for(i = 0; i < 10 ; i++){
				if(ContinueSkill[i].CODE == SKILL_HOLY_VALOR || ContinueSkill[i].CODE == SKILL_DRASTIC_SPIRIT){
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					cInvenTory.SetItemToChar();
				}
			}
		break;

	}
	*/

	return TRUE;
}

/*----------------------------------------------------------------------------*
*						모라이온 스킬함수 
*-----------------------------------------------------------------------------*/	

//////////////// 나이트
