#include "core/text/BoundedText.h"
#include <cstdio>
#include "game/items/ItemTable.h"
#include "app/sinLinkHeader.h"
#include "game/quests/FuryOfPhantomQuest.h"
#include "Language/language.h"

int cITEM::ShowItemInfo(sITEM *pItem ,int Flag,int Index)
{
	int   cnt = 0;
	int   BlockRate = 0;
	int   sinSpeed  = 0; 
	int   sinAbsorb = 0;
	int   sinLeftSpot = 0;
	int   sinRightSpot= 0;
	int   sinRegen = 0;

	char	szTemp[64];
	char    szTemp2[64];
	tooltip_.weaponClass = 0;
	tooltip_.agingGauge = 0;
	tooltip_.agingBarLength = 0;
	tooltip_.agingLevel4 = 0;
	tooltip_.questLine = 0;

	int AgingCnt = 0;

	tooltip_.unique = 0; //????? ???????? ????? 
	tooltip_.kindFlag = 0;


	tooltip_.infoLineCount=0; //???????? ???
	tooltip_.specialItemLine = 0; //?? ?????? ???¥í??? ?? ???? 

	if(pItem->Class == ITEM_CLASS_WEAPON_ONE )
		tooltip_.weaponClass = 1;

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO )
		tooltip_.weaponClass = 2;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA1 )
		tooltip_.weaponClass = 3;
	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA2 ) //?¥ê? 
		tooltip_.weaponClass = 4;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinOM1 ) //???? 
		tooltip_.weaponClass = 4;

	
	for(int t=0;t<10;t++){ //???? 
		tooltip_.redLines[t] = 0;
		tooltip_.requiredLines[t] = 0;
	}
	for ( int t = 0; t <10; t++ )
	{
		tooltip_.mixLines[t] = 0;
		tooltip_.agingLines[t] = 0;

	}

	
	tooltip_.requirements.rDexterity = 0;  //??? ?¡À? ???? 
	tooltip_.requirements.rHealth    = 0;
	tooltip_.requirements.rLevel     = 0;
	tooltip_.requirements.rSpirit    = 0;
	tooltip_.requirements.rStrength  = 0;
	tooltip_.requirements.rTalent    = 0;

	memset(&szTemp,0,sizeof(szTemp));
	memset(&szTemp2,0,sizeof(szTemp2));
	memset(&tooltip_.leftText,0,sizeof(tooltip_.leftText));
	memset(&tooltip_.rightText,0,sizeof(tooltip_.rightText));

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO && pItem->ItemPosition){ //????? ???? ???? 
		memcpy(&tooltip_.info,&cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo,sizeof(sITEMINFO));

	}
	else
		memcpy(&tooltip_.info,&pItem->sItemInfo,sizeof(sITEMINFO));
	const char *displayName = Priston::Items::ItemDisplayName(tooltip_.info.CODE, tooltip_.info.ItemName);
	if(displayName != tooltip_.info.ItemName)
		lstrcpyn(tooltip_.info.ItemName, displayName, sizeof(tooltip_.info.ItemName));

	for(int choice = 1; choice <= Priston::FuryOfPhantomQuest::CHOICES; ++choice)
		if(tooltip_.info.CODE == Priston::FuryOfPhantomQuest::Weapon(choice))
			Priston::Text::Copy(tooltip_.info.ItemName, ha100LVQuestItemName[choice-1]);

	if(tooltip_.info.UniqueItem)
		tooltip_.unique = 1; //????? ?????? ?¡À? 
	if(tooltip_.info.ItemKindCode)
		tooltip_.kindFlag = tooltip_.info.ItemKindCode;

	//??? ??????
	if(tooltip_.info.CODE == (sinQT1|sin06)){
		tooltip_.kindFlag = 100;
	}


	//?????? ???
	if(tooltip_.weaponClass) 
		std::snprintf(tooltip_.leftText, Priston::Text::Capacity(tooltip_.leftText),"%s%s\r",tooltip_.info.ItemName,"  "); //????? ??? ???? 
	else
		std::snprintf(tooltip_.leftText, Priston::Text::Capacity(tooltip_.leftText),"%s\r",tooltip_.info.ItemName);
	
	//??????????
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinPZ1 || (tooltip_.info.CODE & sinITEM_MASK2) == sinPZ2){
		if(tooltip_.info.PotionCount <= 1){
			std::snprintf(tooltip_.leftText, Priston::Text::Capacity(tooltip_.leftText),"%s\r",sinLuckyBox);

		}
	}


	Priston::Text::Copy(tooltip_.rightText,"\r"); //??? ???? 
	tooltip_.infoLineCount++;
	
	//????¢® ???????? ??? ?????? ?????? ???? 
	if(tooltip_.info.ItemKindCode == ITEM_KIND_AGING ){
		if(tooltip_.info.ItemAgingCount[1]) tooltip_.agingGauge = 1;
		else tooltip_.agingGauge = 2;
		
		Priston::Text::Append(tooltip_.leftText,"\r\r");
		Priston::Text::Append(tooltip_.rightText,"\r\r"); //???  ???? 
		tooltip_.infoLineCount++;
		tooltip_.infoLineCount++;
		if(tooltip_.info.ItemAgingCount[0]){
			tooltip_.agingBarLength = (int)((float)((float)125*(((float)tooltip_.info.ItemAgingCount[0]/(float)tooltip_.info.ItemAgingCount[1]))));


		}
		tooltip_.agingLevel4 = tooltip_.info.ItemAgingNum[0];

	}
	if(tooltip_.info.ItemKindCode == ITEM_KIND_QUEST_WEAPON && tooltip_.info.ItemAgingNum[0] < 4 &&
		(tooltip_.info.CODE & sinITEM_MASK2) != sinOR2){     
		Priston::Text::Append(tooltip_.leftText,"\r");  
		Priston::Text::Append(tooltip_.rightText,"\r"); //???
		tooltip_.infoLineCount++;

		std::snprintf(szTemp, Priston::Text::Capacity(szTemp),"%s:%d/%d  \r",QuestMonsterName[tooltip_.info.ItemAgingNum[1]],tooltip_.info.ItemAgingCount[1]-tooltip_.info.ItemAgingCount[0],tooltip_.info.ItemAgingCount[1]); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.questLine =  tooltip_.infoLineCount;

		Priston::Text::Append(tooltip_.leftText,"\r");
		Priston::Text::Append(tooltip_.rightText,"\r"); //???
		tooltip_.infoLineCount++;


	}

	/////////////??? ?????? 
	
	if(pItem->CODE == (sinEC1|sin01)){ //????????? ???? 
		Priston::Text::Copy(szTemp,TownName[0]); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(pItem->CODE == (sinEC1|sin02)){ //????????? ???? 
		Priston::Text::Copy(szTemp,TownName[1]); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(pItem->CODE == (sinEC1|sin04)){ //???¥ï???????
		Priston::Text::Copy(szTemp,TownName[2]); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	//TEST
	/*
	char szTestLinkCore[32];
	memcpy(szTestLinkCore,"??? ??? ????????????",32); 
	szTestLinkCore[9]=0;
	char szLinkName[24];
	int len = lstrlen(szTestLinkCore);
	if(szTestLinkCore[len+1] != NULL){
		lstrcpy(szLinkName,&szTestLinkCore[len+1]);
		lstrcpy(szTemp,szLinkName); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}
	*/


	if(pItem->CODE == (sinGP1|sin10) || pItem->CODE == (sinGP1|sin22) ){ //??? ?????? // pluto ????? ?????
		Priston::Text::Copy(szTemp,ClanCristalName); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
        Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		for(cnt = 0; cnt <10; cnt++){
			if(!tooltip_.mixLines[cnt]){
				tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
				break;
			}
		}
	}

	//?????? ??????? ©¦???? ????? ????? 
	int len = lstrlen(pItem->sItemInfo.ItemName);   
	char szLinkName[24];
	if(pItem->CODE == (sinEC1|sin05)){ //??????
		Priston::Text::Copy(szTemp,LinkCoreName); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
        Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if(pItem->sItemInfo.ItemName[len+1] != NULL){ 
			//???????? ???????
			Priston::Text::Append(tooltip_.leftText,"\r");
			Priston::Text::Append(tooltip_.rightText,"\r"); //???  ???? 
			tooltip_.infoLineCount++;

			Priston::Text::Copy(szLinkName,&pItem->sItemInfo.ItemName[len+1]);
			Priston::Text::Copy(szTemp,szLinkName);
			Priston::Text::Append(tooltip_.leftText,DesLinkCore); //???: ???? ??????
			Priston::Text::Append(tooltip_.leftText,szTemp);
            Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
			Priston::Text::Append(tooltip_.leftText,szTemp2); //?????? \r?? ??????? ?????????
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}

		}
	}

	/* ??????? ?????? ?????? -_-
	if(sInfo.CODE == (sinQT1|sin06)){
		lstrcpy(szTemp,VampOption[0]);
		wsprintf(szTemp2,"%d%s\r",50,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		lstrcpy(szTemp,VampOption[1]);
		wsprintf(szTemp2,"%d%s\r",20,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		lstrcpy(szTemp,VampOption[2]);
		wsprintf(szTemp2,"%d%s\r",15,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;


		sinRegen = (int)(1.6f*10.001f);
		sinRightSpot =  sinRegen %10; //????? ???????
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,VampOption[3]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		lstrcpy(szTemp,VampOption[4]);
		wsprintf(szTemp2,"%d%s\r",3,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}
	*/
	
	if(tooltip_.info.Damage[0] || tooltip_.info.Damage[1]){ //?????  ????? 
		Priston::Text::Copy(szTemp,sinAbilityName[0]); 
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",tooltip_.info.Damage[0],tooltip_.info.Damage[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_DAMAGE_MIN)!=0 || 
			(tooltip_.info.ItemKindMask & SIN_ADD_DAMAGE_MAX)!=0 ){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}
		}
		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(AgingFamily(tooltip_.info.CODE)==sinWA1 ||
				AgingFamily(tooltip_.info.CODE)==sinWC1 ||
				AgingFamily(tooltip_.info.CODE)==sinWH1 ||
				AgingFamily(tooltip_.info.CODE)==sinWM1 ||
				AgingFamily(tooltip_.info.CODE)==sinWP1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS2 ||
				AgingFamily(tooltip_.info.CODE)==sinWT1 )

				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}
		
	}

	if(tooltip_.info.Attack_Speed){  
		Priston::Text::Copy(szTemp,sinAbilityName[1]);
		if(CheckQuestItemDownFlag && tooltip_.info.ItemKindCode == ITEM_KIND_QUEST_WEAPON){
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Attack_Speed-2);
			tooltip_.redLines[9] = tooltip_.infoLineCount+1;
		}
		else{
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Attack_Speed);
		}
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_ATTACK_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}
		}

	}

	if(tooltip_.info.Shooting_Range){ 
		Priston::Text::Copy(szTemp,sinAbilityName[2]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Shooting_Range);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		/*
		if((sInfo.ItemKindMask & SIN_ADD_ATTACK_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++)
				if(!MixItemLine[cnt])MixItemLine[cnt] = ItemInfoCol;


		}
		*/
		//????¢® ???? 
		/*
		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWS1||
				(sInfo.CODE & sinITEM_MASK2)==sinWT1)
				AgingItemLine[AgingCnt++] = ItemInfoCol;

		}
		*/


	}
	if(tooltip_.info.Critical_Hit){
		Priston::Text::Copy(szTemp,sinAbilityName[3]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",tooltip_.info.Critical_Hit,"%");
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_CRITICAL)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	AgingFamily(tooltip_.info.CODE)==sinWC1 ||
				AgingFamily(tooltip_.info.CODE)==sinWP1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS1 ||
				AgingFamily(tooltip_.info.CODE)==sinWT1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS2 )
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}				
	}

	//??? ???? 
	if(tooltip_.info.Defence){
		Priston::Text::Copy(szTemp,sinAbilityName[4]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Defence);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_DEFENCE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	AgingFamily(tooltip_.info.CODE)==sinOM1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA2 ||
				AgingFamily(tooltip_.info.CODE)==sinDB1 || // ????? - ????¢® ?????? ???(????)
				AgingFamily(tooltip_.info.CODE)==sinDG1 || // ????? - ????¢® ?????? ???(??)
				AgingFamily(tooltip_.info.CODE)==sinOA2 ){ // ????? - ????¢® ?????? ???(???)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}				

	}

	if(tooltip_.info.Attack_Rating){
		Priston::Text::Copy(szTemp,sinAbilityName[5]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Attack_Rating);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_ATTACK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(AgingFamily(tooltip_.info.CODE)==sinWA1 ||
				AgingFamily(tooltip_.info.CODE)==sinWC1 ||
				AgingFamily(tooltip_.info.CODE)==sinWM1 ||
				AgingFamily(tooltip_.info.CODE)==sinWH1 ||
				AgingFamily(tooltip_.info.CODE)==sinWP1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS2 ||
				AgingFamily(tooltip_.info.CODE)==sinOA2 ){ // ????? - ????¢® ?????? ???(???)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}
		}		
	}

	if(tooltip_.info.fAbsorb){  
		//sinAbsorb = (int)(sInfo.fAbsorb*10.001f);
		sinAbsorb = (int)(GetItemAbsorb(&tooltip_.info)*10.001f);
		sinRightSpot =  sinAbsorb %10; //????? ???????
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinAbilityName[6]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_ABSORB)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}

		}
		if(tooltip_.info.ItemAgingNum[0]){
			if(	AgingFamily(tooltip_.info.CODE)==sinOM1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA1 ||
				AgingFamily(tooltip_.info.CODE)==sinDS1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA2 ||
				AgingFamily(tooltip_.info.CODE)==sinDB1 || // ????? - ????¢® ?????? ???(????)
				AgingFamily(tooltip_.info.CODE)==sinDG1 ){  // ????? - ????¢® ?????? ???(??)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}
		}				
	}

	if(tooltip_.info.fBlock_Rating){
		BlockRate = (int)(tooltip_.info.fBlock_Rating);
		Priston::Text::Copy(szTemp,sinAbilityName[7]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",BlockRate,"%");
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	
		if((tooltip_.info.ItemKindMask & SIN_ADD_BLOCK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}
		}

		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	AgingFamily(tooltip_.info.CODE)==sinDS1)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}				


	}

	//??? ???? 
	if(tooltip_.info.fSpeed){
		sinSpeed  = (int)(tooltip_.info.fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //????? ???????
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinAbilityName[8]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_MOVE_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}

		}

	}

	if(tooltip_.info.Durability[0] || tooltip_.info.Durability[1]){ //?????? ????? 
		Priston::Text::Copy(szTemp,sinAbilityName[9]); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d/%d\r",tooltip_.info.Durability[0],tooltip_.info.Durability[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

		if(tooltip_.info.ItemAgingNum[0]){
			if(AgingFamily(tooltip_.info.CODE)==sinWA1 ||
				AgingFamily(tooltip_.info.CODE)==sinWH1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS1 ||
				AgingFamily(tooltip_.info.CODE)==sinDS1 ||
				AgingFamily(tooltip_.info.CODE)==sinOM1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA1 ||
				AgingFamily(tooltip_.info.CODE)==sinDA2 ||
				AgingFamily(tooltip_.info.CODE)==sinDB1 || // ????? - ????¢® ?????? ???(????)
				AgingFamily(tooltip_.info.CODE)==sinDG1 || // ????? - ????¢® ?????? ???(??)
				AgingFamily(tooltip_.info.CODE)==sinOA2 ){ // ????? - ????¢® ?????? ???(???)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}

	}

	//????? 
	if(tooltip_.info.Mana[0] || tooltip_.info.Mana[1]){
		Priston::Text::Copy(szTemp,sinAbilityName[10]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",tooltip_.info.Mana[0],tooltip_.info.Mana[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Life[0] || tooltip_.info.Life[1]){
		Priston::Text::Copy(szTemp,sinAbilityName[11]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",tooltip_.info.Life[0],tooltip_.info.Life[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Stamina[0] || tooltip_.info.Stamina[1]){
		Priston::Text::Copy(szTemp,sinAbilityName[12]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",tooltip_.info.Stamina[0],tooltip_.info.Stamina[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	//????? 
	if(tooltip_.info.Resistance[0]){
		Priston::Text::Copy(szTemp,sinAbilityName[13]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[0]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_BIO)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
	}
	if(tooltip_.info.Resistance[1]){
		Priston::Text::Copy(szTemp,sinAbilityName[14]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Resistance[2]){
		Priston::Text::Copy(szTemp,sinAbilityName[15]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[2]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_FIRE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}

		}

	}

	if(tooltip_.info.Resistance[3]){
		Priston::Text::Copy(szTemp,sinAbilityName[16]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[3]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_ICE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
	}
	if(tooltip_.info.Resistance[4]){
		Priston::Text::Copy(szTemp,sinAbilityName[17]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[4]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_LIGHTNING)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
	}
	if(tooltip_.info.Resistance[5]){
		Priston::Text::Copy(szTemp,sinAbilityName[18]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[5]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_POISON)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
	}
	if(tooltip_.info.Resistance[6]){ 
		Priston::Text::Copy(szTemp,sinAbilityName[19]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[6]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Resistance[7]){
		Priston::Text::Copy(szTemp,sinAbilityName[20]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Resistance[7]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.fLife_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(tooltip_.info.fLife_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //????? ???????
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinAbilityName[21]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_LIFEREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

	}

	if(tooltip_.info.fMana_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(tooltip_.info.fMana_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //????? ???????
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinAbilityName[22]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

		if((tooltip_.info.ItemKindMask & SIN_ADD_MANAREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

	}

	if(tooltip_.info.fStamina_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(tooltip_.info.fStamina_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //????? ???????
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinAbilityName[23]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_STAMINAREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

	}
	int AddState;
	if(tooltip_.info.fIncrease_Life){
		AddState = (int)tooltip_.info.fIncrease_Life;
		Priston::Text::Copy(szTemp,sinAbilityName[24]); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",AddState);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_LIFE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
	}
	if(tooltip_.info.fIncrease_Mana){
		AddState = (int)tooltip_.info.fIncrease_Mana;
		Priston::Text::Copy(szTemp,sinAbilityName[25]); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",AddState);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_MANA)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

		//????¢® ???? 
		if(tooltip_.info.ItemAgingNum[0]){
			if(AgingFamily(tooltip_.info.CODE)==sinWM1 ||
				AgingFamily(tooltip_.info.CODE)==sinWS1 ||
				AgingFamily(tooltip_.info.CODE)==sinWT1){
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}

	}
	if(tooltip_.info.fIncrease_Stamina){
		AddState = (int)tooltip_.info.fIncrease_Stamina;
		Priston::Text::Copy(szTemp,sinAbilityName[26]); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",AddState);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_STAMINA)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

	}
	if(tooltip_.info.Potion_Space){
		Priston::Text::Copy(szTemp,sinAbilityName[27]); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Potion_Space);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	//??? 
	int i = 0;
	if(tooltip_.info.Level){  
		Priston::Text::Copy(szTemp,sinAbilityName[28]);
		if((tooltip_.info.CODE & sinITEM_MASK2) == sinFO1){
			Priston::Text::Append(tooltip_.leftText,"\r");
			Priston::Text::Append(tooltip_.rightText,"\r"); //???  ???? 
			tooltip_.infoLineCount++;

			for( i = 0; i < 12 ; i++){ // ????? : ??? ???? ????? ???? ???? 12?? ????
				if( ((pItem->CODE&sinITEM_MASK3)== SheltomCode2[i]) ) // ????? - ??? ???? ???
				{
					if(i <= 3){
						std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",ForceOrbUseLevel[i][0],ForceOrbUseLevel[i][1]);
					}
					else{
						std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d+\r",ForceOrbUseLevel[i][0]);
					}
					break;
				}
				else if(((pItem->CODE&sinITEM_MASK3)== MagicSheltomCode[i])) // ????? - ???? ????(??? ????)
				{
					if(i <= 3){
						std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",MagicForceOrbUseLevel[i][0],MagicForceOrbUseLevel[i][1]);
					}
					else{
						std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d+\r",MagicForceOrbUseLevel[i][0]);
					}
					break;
				}
				else if( ( (pItem->CODE&sinITEM_MASK3)== BillingMagicSheltomCode[i]) ) // ????? - ??? ???? ???? ???
				{
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d+\r",BillingMagicForceOrbUseLevel[i][0]);
					break;
				}
			}
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.requiredLines[0] = tooltip_.infoLineCount;
			if(sinChar->Level < ForceOrbUseLevel[i][0] ||
				sinChar->Level > ForceOrbUseLevel[i][1]){
				tooltip_.requirements.rLevel = 1;
				tooltip_.redLines[0]=tooltip_.infoLineCount;
			}

		}
		else{
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Level);
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.requiredLines[0] = tooltip_.infoLineCount;
			if(tooltip_.info.Level >sinChar->Level){
				tooltip_.requirements.rLevel = 1;
				tooltip_.redLines[0]=tooltip_.infoLineCount;
			}
		}
	}

	//????????
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinFO1){      
		for( i = 0; i < 12 ; i++){ // ????? : ??? ???? ????? ???? ???? 12?? ????
			if((pItem->CODE&sinITEM_MASK3)== SheltomCode2[i]){
				Priston::Text::Copy(szTemp,sinAddDamageItem); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",ForceOrbDamage[i]);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				// ????? : ??? ???? ???
				if(i>5 && i<10){ // ????? : ??? ???? ???(???, ?????, ?Ãï????, ????? ?????? ??? ????? ???? 10%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",10,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==10){ // ????? : ??? ???? ???(?????? ?????? ??? ????? ???? 15%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",15,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==11){ // ????? : ??? ???? ???(????? ?????? ??? ????? ???? 20%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",20,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}

				Priston::Text::Copy(szTemp,sinContinueTimeItem); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",ForceOrbUseTime[i],SecName);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;
			}
			else if((pItem->CODE&sinITEM_MASK3)== MagicSheltomCode[i]) // ????? - ???? ???? ???
			{
				Priston::Text::Copy(szTemp,sinAddDamageItem); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",MagicForceOrbDamage[i]);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				// ????? - ???? ???? ???
				if(i>5 && i<10){ // ????? - ???? ???? ???(???, ?????, ?Ãï????, ????? ?????? ??? ????? ???? 10%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",10,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==10){ // ????? - ???? ???? ???(?????? ?????? ??? ????? ???? 15%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",15,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==11){ // ????? - ???? ???? ???(????? ?????? ??? ????? ???? 20%?? ?? ??????) 
					Priston::Text::Copy(szTemp,AddPercentDamage3);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",20,"%");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}

				Priston::Text::Copy(szTemp,sinContinueTimeItem); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",MagicForceOrbUseTime[i],SecName);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;	
			}
			else if((pItem->CODE&sinITEM_MASK3)== BillingMagicSheltomCode[i]) // ????? - ??? ???? ???? ???
			{
				// ????? - ??? ???? ???? ???(????? ???? 15%?? ?? ??????) 
				Priston::Text::Copy(szTemp,AddPercentDamage3);
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",15,"%");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				Priston::Text::Copy(szTemp,sinContinueTimeItem); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",BillingMagicForceOrbUseTime[i],SecName);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;	
			}
		}
	}

	//??????? ???? //Kyle????
	//14??
	if(pItem->sItemInfo.CODE == (sinDA1|sin48) || pItem->sItemInfo.CODE == (sinDA2|sin48))
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//?? ?? ?? : ?????,  ????? : 08.04.07
	//??    ?? : ???????? ????
	//?????? : 5??
	//if((sInfo.CODE & sinITEM_MASK2) == sin06)
	if(pItem->sItemInfo.CODE == (sinOR2|sin06) || pItem->sItemInfo.CODE == (sinOR2|sin07) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin08) || pItem->sItemInfo.CODE == (sinOR2|sin09) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin10) || pItem->sItemInfo.CODE == (sinOR2|sin11) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin12) || pItem->sItemInfo.CODE == (sinOR2|sin13) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin14) || pItem->sItemInfo.CODE == (sinOR2|sin15) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin16) || pItem->sItemInfo.CODE == (sinOR2|sin17) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin18) || pItem->sItemInfo.CODE == (sinOR2|sin19) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin20) || pItem->sItemInfo.CODE == (sinOR2|sin21) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin22) || pItem->sItemInfo.CODE == (sinOR2|sin23) ||
	   pItem->sItemInfo.CODE == (sinOR2|sin24) || pItem->sItemInfo.CODE == (sinOR2|sin25))
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*5)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 		
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//?? ?? ?? : ?????,  ????? : 09.12.08
	//??    ?? : ??? ??, ??? ???? ?????? ????
	//?????? : 3??
	if( pItem->sItemInfo.CODE == (sinOR2|sin27) || pItem->sItemInfo.CODE == (sinOA1|sin32) )  // ??? ??, ????
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*3)-(NowTime-pItem->sItemInfo.dwCreateTime);
	//	DWORD Time    = 0;  // ????? : ?????, ????????? ??????? ?©£??? ???? ??? ?????? ????????? ????. ?????©£? 0???? ???
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  

		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}
	
	//?? ?? ?? : ?????,  ????? : 09.07.31
	//??    ?? : ???? ??, ???? ???? ?????? ????
	//?????? : 7??
	if( pItem->sItemInfo.CODE == (sinOR2|sin28) || pItem->sItemInfo.CODE == (sinOA1|sin33) )  // ???? ??, ????
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		//DWORD Time    = 0;  // ????? - ??????, ???????? ?????? ????????? ????. ?????©£? 0???? ???
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//?? ?? ?? : ?????,  ????? : 09.12.17
	//??    ?? : ???? ??, ???? ???? ?????? ????
	//?????? : 1?©£?
	if( pItem->sItemInfo.CODE == (sinOR2|sin29) || pItem->sItemInfo.CODE == (sinOA1|sin34) )  // ???? ??, ????
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime); // 1?©£????? ????
		//DWORD Time    = 0;  // ????? - ??????, ???????? ?????? ????????? ????. ?????©£? 0???? ???
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
		//	wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  // 1?? ??? ??????
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		 	std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????

		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//?? ?? ?? : ?????,  ????? : 09.12.17
	//??    ?? : ???? ??, ???? ???? ?????? ????
	//?????? : 1??
	if( pItem->sItemInfo.CODE == (sinOR2|sin30) || pItem->sItemInfo.CODE == (sinOA1|sin35) )  // ???? ??, ????
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24)-(NowTime-pItem->sItemInfo.dwCreateTime); // 1??? ????
		//DWORD Time    = 0;  // ????? - ??????, ???????? ?????? ????????? ????. ?????©£? 0???? ???
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			//	wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  // 1?? ??? ??????
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
			//	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????

		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//?? ?? ?? : ??,  ????? : 10.02.02
	//??    ?? : ?????(?????? ????) ?????? ????
	//?????? : 7??
	if( pItem->sItemInfo.CODE == (sinOR2|sin33) ) 
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		//DWORD Time    = 0;  // 
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//?? ?? ?? : ??,  ????? : 10.02.09
	//??    ?? : ???? ????? ?????? ????
	//?????? : 7??
	if( pItem->sItemInfo.CODE == (sinOA1|sin36) )  // ?????? ?????
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  

		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ???????
	//?? ?? ?? : ??,  ????? : 10.02.24
	//??    ?? : ???????(???????) ?????? ????
	//?????? : 7??
	if( pItem->sItemInfo.CODE == (sinOA1|sin37) ) 
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		//DWORD Time    = 0;  // 
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	// ?? - ????? ????(1??)
	if( pItem->sItemInfo.CODE == (sinDB1|sin33) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*1)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ????? ????(1?©£?)
	if( pItem->sItemInfo.CODE == (sinDB1|sin34) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	// ?? - ???? ???(1??)
	if( pItem->sItemInfo.CODE == (sinOA2|sin33) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*1)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ???? ???(1?©£?)
	if( pItem->sItemInfo.CODE == (sinOA2|sin34) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime);
		Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ?????
	//?????? : 7??
	if( pItem->sItemInfo.CODE == (sinOR2|sin36) || pItem->sItemInfo.CODE == (sinOR2|sin37) ||
		pItem->sItemInfo.CODE == (sinOR2|sin38) || pItem->sItemInfo.CODE == (sinOR2|sin39) ||
		pItem->sItemInfo.CODE == (sinOR2|sin40) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		//DWORD Time    = 0;  // 
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ?????
	//?????? : 14??
	if( pItem->sItemInfo.CODE == (sinOA1|sin39) || pItem->sItemInfo.CODE == (sinOA1|sin40) ||
		pItem->sItemInfo.CODE == (sinOA1|sin41) || pItem->sItemInfo.CODE == (sinOA1|sin42) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7??? ????
		//DWORD Time    = 0;  // 
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// ?? - ???? ???? ???? ????, ?? 
	//?????? : 14??
	if( pItem->sItemInfo.CODE == (sinOR2|sin34) || pItem->sItemInfo.CODE == (sinOR2|sin35) ||
		pItem->sItemInfo.CODE == (sinOA1|sin38) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime);
		//DWORD Time    = 0;  // 
		Priston::Text::Copy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r",ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
		else
			std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1??? ??????
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1?©£????? ??????
		
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//????? ????
	//7??
	 if(pItem->sItemInfo.CODE == (sinDA1|sin31) || pItem->sItemInfo.CODE == (sinDA2|sin31) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin33) || pItem->sItemInfo.CODE == (sinDA2|sin33) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin35) || pItem->sItemInfo.CODE == (sinDA2|sin35) ||
		pItem->sItemInfo.CODE == (sinDA1|sin37) || pItem->sItemInfo.CODE == (sinDA2|sin37) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin39) || pItem->sItemInfo.CODE == (sinDA2|sin39) ||
		pItem->sItemInfo.CODE == (sinDA1|sin41) || pItem->sItemInfo.CODE == (sinDA2|sin41) ||
		pItem->sItemInfo.CODE == (sinDA1|sin43) || pItem->sItemInfo.CODE == (sinDA2|sin43) ||
		pItem->sItemInfo.CODE == (sinDA1|sin45) || pItem->sItemInfo.CODE == (sinDA2|sin45) ||
	    pItem->sItemInfo.CODE == (sinDB1|sin31) || // ????? - ????? ????(7??) ???
		pItem->sItemInfo.CODE == (sinOA2|sin31) || // ????? - ???? ???(7??) ???
		pItem->sItemInfo.CODE == (sinOR2|sin31) || // ????? - ???? ???? ?? ???(???)
		pItem->sItemInfo.CODE == (sinOR2|sin32) )  // ????? - ???? ???? ?? ???(???)
	 {
				DWORD NowTime = GetPlayTime_T();
			    DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime);
				Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
				if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
				else
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;	

	}
	//30??
	 if(pItem->sItemInfo.CODE == (sinDA1|sin32) || pItem->sItemInfo.CODE == (sinDA2|sin32) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin34) || pItem->sItemInfo.CODE == (sinDA2|sin34) || 
		pItem->sItemInfo.CODE == (sinDA1|sin36) || pItem->sItemInfo.CODE == (sinDA2|sin36) || 
	    pItem->sItemInfo.CODE == (sinDA1|sin38) || pItem->sItemInfo.CODE == (sinDA2|sin38) ||  
	    pItem->sItemInfo.CODE == (sinDA1|sin40) || pItem->sItemInfo.CODE == (sinDA2|sin40) ||
		pItem->sItemInfo.CODE == (sinDA1|sin42) || pItem->sItemInfo.CODE == (sinDA2|sin42) ||
		pItem->sItemInfo.CODE == (sinDA1|sin44) || pItem->sItemInfo.CODE == (sinDA2|sin44) ||
		pItem->sItemInfo.CODE == (sinDA1|sin46) || pItem->sItemInfo.CODE == (sinDA2|sin46) ||
		pItem->sItemInfo.CODE == (sinDA1|sin54) || pItem->sItemInfo.CODE == (sinDA2|sin54) || // ????? - ?????? ???? ???(????)
		pItem->sItemInfo.CODE == (sinDA1|sin55) || pItem->sItemInfo.CODE == (sinDA2|sin55) || // ????? - ?????? ???? ???(????)
		pItem->sItemInfo.CODE == (sinDB1|sin32) || // ????? - ????? ????(30??) ???
		pItem->sItemInfo.CODE == (sinOA2|sin32) || // ????? - ???? ???(30??) ???
		pItem->sItemInfo.CODE == (sinSP1|sin34) )  // ????? - ????? ©§??(30??) ???
	 {						
				DWORD NowTime = GetPlayTime_T();
			    DWORD Time    = (60*60*24*30)-(NowTime-pItem->sItemInfo.dwCreateTime);
				Priston::Text::Copy(szTemp,sinContinueTimeItem); 	
				if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ?????? ???????? 0?? ???? ????? ???????? ??? ?©£??? ?©­??? ???? ??????.
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%s\r", ExpireItem);  // ?????? ???? ???????? ??? ?????? ??????? ??????.  
				else
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;	
	}
	//??????? ????? ??????
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBI1 ){	
		for(int i=0;i<7;i++){ 
			if(pItem->CODE==dwPremiumItemCode[i]){
				Priston::Text::Copy(szTemp,PremiumItemDoc[i][0]); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				Priston::Text::Copy(szTemp,PremiumItemDoc[i][1]); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;
			}
		}
	}
	//haGoon ???? ??????
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinSE1){
		for(int i=0;i<MAX_SEEL_COUNT;i++){  // ????? - ??????? ?? ??? (3???? -> 4????) ?????? ???? ???
			if(pItem->CODE==sReconItem[i].dwCODE){
				Priston::Text::Copy(szTemp,sinAbilityName[28]); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d-%d\r",sReconItem[i].iLevel[0],sReconItem[i].iLevel[1]);
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
			}
		}
	}

	//haGoon ?????? ?????? 
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBC1){
		for( i = 0; i < 16 ; i++){ 
			if((pItem->CODE&sinITEM_MASK3)== dwCastlItemCODE[i]){
				//?????? ????
				if(i==5 || i==6 || i==7){
					Priston::Text::Copy(szTemp,CastlItemInfo[5]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					Priston::Text::Copy(szTemp,CastlItemInfo2[5]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
		
					std::snprintf(szTemp, Priston::Text::Capacity(szTemp),AttributeTower[3],60);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					Priston::Text::Copy(szTemp,AttributeTower[i-5]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
					tooltip_.redLines[1]=tooltip_.infoLineCount;
					
					break;
				}
				else if(i > 7){
					Priston::Text::Copy(szTemp,CastlItemInfo[6]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					Priston::Text::Copy(szTemp,CastlItemInfo2[6]);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					std::snprintf(szTemp, Priston::Text::Capacity(szTemp),AttributeTower[3],60);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					Priston::Text::Copy(szTemp,CharClassTarget[i-8]);
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
					tooltip_.redLines[1]=tooltip_.infoLineCount;

					break;
				}
				else{
					Priston::Text::Copy(szTemp,CastlItemInfo[i]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					Priston::Text::Copy(szTemp,CastlItemInfo2[i]); 		
					std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
					Priston::Text::Append(tooltip_.leftText,szTemp);
					Priston::Text::Append(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					if(i<3){
						 		
						std::snprintf(szTemp, Priston::Text::Capacity(szTemp),AttributeTower[3],30);
						std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
						Priston::Text::Append(tooltip_.leftText,szTemp);
						Priston::Text::Append(tooltip_.rightText,szTemp2);
						tooltip_.infoLineCount++;
					}
					break;
				}
			}
		}

	}

	// ????? - ?¥í??? ??????(?????, ???, ???)
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBC1)
	{
		for( i = 0; i < 9 ; i++) // ???? ?¥í??? ???????? 9?????? ????????.
		{ 
			if((pItem->CODE&sinITEM_MASK3)== dwBoosterItemCode[i])
			{
				int m,n=0; 
				if(i>=0 && i<=2) m=0; // ????? 
				if(i>=3 && i<=5) m=1; // ???
				if(i>=6 && i<=8) m=2; // ???

				//?????? ????
				Priston::Text::Copy(szTemp,BoosterItemInfo[m]); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				Priston::Text::Copy(szTemp,BoosterItemInfo2[m]); 		
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				if(i==0 || i==3 || i==6) n=0; // 1?©£?
				if(i==1 || i==4 || i==7) n=1; // 3?©£?
				if(i==2 || i==5 || i==8) n=2; // 1??
				std::snprintf(szTemp, Priston::Text::Capacity(szTemp),AttributeTower[3],BoosterItem_UseTime[n]);
				std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"\r");
				Priston::Text::Append(tooltip_.leftText,szTemp);
				Priston::Text::Append(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				break;
			}	

		}

	}

	if(tooltip_.info.Strength){
		Priston::Text::Copy(szTemp,sinAbilityName[29]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Strength);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[1] = tooltip_.infoLineCount;
		if(tooltip_.info.Strength >sinChar->Strength){
			tooltip_.requirements.rStrength = 1;
			tooltip_.redLines[1]=tooltip_.infoLineCount;

		}

	}

	if(tooltip_.info.Spirit && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		Priston::Text::Copy(szTemp,sinAbilityName[30]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Spirit);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[2] = tooltip_.infoLineCount;
		if(tooltip_.info.Spirit > sinChar->Spirit){
			tooltip_.requirements.rSpirit = 1;
			tooltip_.redLines[2]=tooltip_.infoLineCount;
			
		}

	}
	
	if(tooltip_.info.Talent){
		Priston::Text::Copy(szTemp,sinAbilityName[31]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Talent);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[3] = tooltip_.infoLineCount;
		if(tooltip_.info.Talent > sinChar->Talent ){
			tooltip_.requirements.rTalent = 1;
			tooltip_.redLines[3]=tooltip_.infoLineCount;

		}
	}

	if(tooltip_.info.Dexterity){
		Priston::Text::Copy(szTemp,sinAbilityName[32]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Dexterity);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[4] = tooltip_.infoLineCount;
		if(tooltip_.info.Dexterity > sinChar->Dexterity){
			tooltip_.requirements.rDexterity =1;
			tooltip_.redLines[4]=tooltip_.infoLineCount;

		}

	}
	if(tooltip_.info.Health){
		Priston::Text::Copy(szTemp,sinAbilityName[33]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.Health);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[5] = tooltip_.infoLineCount;
		if(tooltip_.info.Health > sinChar->Health){
			tooltip_.requirements.rHealth = 1;
			tooltip_.redLines[5]=tooltip_.infoLineCount;
		}

	}

	ShowItemInfo2(pItem , Flag , Index);
	return TRUE;
}

int cITEM::SearchSpecialItemJob(DWORD SpecialJob_CODE) //?? ©¦???? ???? ??????  
{

//  WS201 WS202 WS203
	int cnt;

	char	szTemp[64];
	char    szTemp2[64];
	tooltip_.specialNameCount = 0;

	for( cnt=1; cnt<=MAX_JOBNUM; cnt++ ) {
		const JOB_DATA_CODE *job = GetJobDataCode( cnt , 0 );
		if ( job && (job->JobBitCode & SpecialJob_CODE) ) {
			std::snprintf(szTemp, Priston::Text::Capacity(szTemp),SpecialName3,job->szName2);
			Priston::Text::Copy(szTemp2,"  \r");
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.specialItemLine = tooltip_.infoLineCount+1;
			tooltip_.specialNameCount++;
			tooltip_.specialItemLine -= (tooltip_.specialNameCount-1);

		}
	}
	return FALSE;
}

