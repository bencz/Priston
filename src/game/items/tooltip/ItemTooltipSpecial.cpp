#include "app/sinLinkHeader.h"
#include "Language/language.h"

int cITEM::ShowItemInfo2(sITEM *pItem ,int Flag,int Index)
{
	int   BlockRate = 0;
	int   sinSpeed  = 0; 
	int   sinAbsorb = 0;
	int   sinLeftSpot = 0;
	int   sinRightSpot= 0;
	int sinMagic_Mastery;

	int   sinRegen = 0;

	char	szTemp[64];
	char    szTemp2[64];

	tooltip_.requirements.rDexterity = 0;  //??? ?¡À? ???? 
	tooltip_.requirements.rHealth    = 0;
	tooltip_.requirements.rLevel     = 0;
	tooltip_.requirements.rSpirit    = 0;
	tooltip_.requirements.rStrength  = 0;
	tooltip_.requirements.rTalent    = 0;
	
	memset(&szTemp,0,sizeof(szTemp));
	memset(&szTemp2,0,sizeof(szTemp2));

	
	//////////////////////////?? ?????? 
	if(tooltip_.info.JobCodeMask && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){ //©¦???? ?? ?????????  
		SearchSpecialItemJob(tooltip_.info.JobCodeMask); //??“N?? ©¦???? Name?? ???¢¥? (???? ??? ????)
		
	}

	if(tooltip_.info.JobItem.Add_Attack_Speed){ 
		lstrcpy(szTemp,sinSpecialName[0]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Attack_Speed);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Critical_Hit){ 
		lstrcpy(szTemp,sinSpecialName[1]);
		wsprintf(szTemp2,"%d%s\r",tooltip_.info.JobItem.Add_Critical_Hit,"%");
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Defence){ 
		lstrcpy(szTemp,sinSpecialName[2]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Defence);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_fAbsorb){ 
		sinAbsorb = (int)(tooltip_.info.JobItem.Add_fAbsorb*10.001f);
		sinRightSpot =  sinAbsorb %10; //????? ???????
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[3]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_fBlock_Rating ){ 
		BlockRate = (int)(tooltip_.info.JobItem.Add_fBlock_Rating);
		lstrcpy(szTemp,sinSpecialName[4]);
		wsprintf(szTemp2,"%d%s\r",BlockRate,"%");
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	
	if(tooltip_.info.JobItem.Add_fMagic_Mastery){ 
		sinMagic_Mastery = (int)(tooltip_.info.JobItem.Add_fMagic_Mastery);
		lstrcpy(szTemp,sinSpecialName[5]);
		wsprintf(szTemp2,"%d\r",sinMagic_Mastery);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_fSpeed){ 
		sinSpeed  = (int)(tooltip_.info.JobItem.Add_fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //????? ???????
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[6]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_Resistance[0]){
		lstrcpy(szTemp,sinSpecialName[7]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[0]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}
	if(tooltip_.info.JobItem.Add_Resistance[1]){
		lstrcpy(szTemp,sinSpecialName[8]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}

	if(tooltip_.info.JobItem.Add_Resistance[2]){
		lstrcpy(szTemp,sinSpecialName[9]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[2]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[3]){
		lstrcpy(szTemp,sinSpecialName[10]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[3]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[4]){
		lstrcpy(szTemp,sinSpecialName[11]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[4]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[5]){
		lstrcpy(szTemp,sinSpecialName[12]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[5]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[6]){
		lstrcpy(szTemp,sinSpecialName[13]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[6]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[7]){
		lstrcpy(szTemp,sinSpecialName[14]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Resistance[7]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Damage[1]){
		lstrcpy(szTemp,sinSpecialName[15]);
		wsprintf(szTemp2,"LV/%d\r",tooltip_.info.JobItem.Lev_Damage[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Rating){
		lstrcpy(szTemp,sinSpecialName[16]);
		wsprintf(szTemp2,"LV/%d\r",tooltip_.info.JobItem.Lev_Attack_Rating);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_Shooting_Range){
		lstrcpy(szTemp,sinSpecialName[17]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Add_Shooting_Range);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Resistance[0]){
		lstrcpy(szTemp,sinSpecialName[18]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[0]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[1]){
		lstrcpy(szTemp,sinSpecialName[19]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[2]){
		lstrcpy(szTemp,sinSpecialName[20]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[2]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[3]){
		lstrcpy(szTemp,sinSpecialName[21]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[3]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[4]){
		wsprintf(szTemp,sinSpecialName[22]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[4]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Resistance[5]){
		lstrcpy(szTemp,sinSpecialName[23]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[5]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;


	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[6]){
		lstrcpy(szTemp,sinSpecialName[24]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[6]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[7]){
		lstrcpy(szTemp,sinSpecialName[25]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[7]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Life){
		lstrcpy(szTemp,sinSpecialName[26]);
		wsprintf(szTemp2,"LV/%d\r",tooltip_.info.JobItem.Lev_Life);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Mana){
		lstrcpy(szTemp,sinSpecialName[27]);
		wsprintf(szTemp2,"LV/%d\r",tooltip_.info.JobItem.Lev_Mana);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	int sinPer_Regen;
	if(tooltip_.info.JobItem.Per_Life_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Life_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;

		lstrcpy(szTemp,sinSpecialName[28]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Per_Mana_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Mana_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[29]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Per_Stamina_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Stamina_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[30]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	
	char szTemp7[64];
	memset(szTemp7,0,sizeof(szTemp7)); 
	if(cShop.OpenFlag){  //?????? ?????????? ?????? ??????   
		lstrcpy(szTemp,"\r");
		lstrcpy(szTemp2,"\r");
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	
		if(tooltip_.info.Price && pItem->CODE != (sinGF1|sin01) && pItem->CODE != (sinGF1|sin02)){ //?????????? ?????? ?????????¢¥?       
			if(Flag == 2){ //?¥ê??? 
				tooltip_.price = 	cInvenTory.GetInvenItemPrice(pItem);
				pItem->SellPrice = tooltip_.price.SellPrice; //??? ?????? ??????? 
				lstrcpy(szTemp,sinSpecialName[31]);
//				wsprintf(szTemp2,"%d\r",pItem->SellPrice);
				NumLineComa(pItem->SellPrice, szTemp7);
				lstrcpy(szTemp2,szTemp7);
				lstrcat(szTemp2,"\r");

			}
			if(Flag == 1){ //???? 
				lstrcpy(szTemp,sinSpecialName[32]);
				//--------------------------------------------------------------------------//
				#ifdef HASIEGE_MODE
					//<ha>?????? ???????? ?????????? ???????
					NumLineComa(cShop.haShopItemPrice(tooltip_.info.Price), szTemp7);
				#else
					NumLineComa(tooltip_.info.Price, szTemp7);
				#endif
				//---------------------------------------------------------------------------//
				
				lstrcpy(szTemp2,szTemp7);
				lstrcat(szTemp2,"\r");

				//wsprintf(szTemp2,"%d\r",sInfo.Price);
				

			}
				
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
		}

	}
	tooltip_.shopPriceLine = 0;
	if(cMyShop.OpenFlag || cCharShop.OpenFlag){  
		if(Flag == 3){ //???¥ë??? 
			lstrcpy(szTemp,"\r");
			lstrcpy(szTemp2,"\r");
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			lstrcpy(szTemp,MyShopItemSell5);
			NumLineComa(MyShopItemSellMoney2, szTemp7);
			lstrcpy(szTemp2,szTemp7);
			lstrcat(szTemp2,"    \r");

			//wsprintf(szTemp2,"%d\r",MyShopItemSellMoney2);
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.shopPriceLine = tooltip_.infoLineCount;

		}
	}
	if(pItem->CODE == (sinGF1|sin01) ){        
		lstrcat(tooltip_.leftText,"\r");
		lstrcat(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		wsprintf(szTemp,sinGold,tooltip_.info.Price); 
		lstrcat(szTemp,"\r"); //??? ???? 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}

	//?????? ????????? ??????????? ?????? 
	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_COPY_ITEM){
		lstrcat(tooltip_.leftText,"\r");
		lstrcat(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		lstrcpy(szTemp,sinCopyItem5); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[6] = tooltip_.infoLineCount;

	}

	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_GIVE_ITEM ){
		lstrcat(tooltip_.leftText,"\r");
		lstrcat(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		lstrcpy(szTemp,sinGiveItem5); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[7] = tooltip_.infoLineCount;

	}
	////////????????? ??????
	if ( cItem.GetItemLimitTime( pItem )==FALSE ) {
	//if(pItem->LimitTimeFlag){
		lstrcat(tooltip_.leftText,"\r");
		lstrcat(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		lstrcpy(szTemp,sinItemLimitTimeOverMsg); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[8] = tooltip_.infoLineCount;

	}
	///////????????? ??????
	if(MyShopItemIndex[Index]){ 
		if(Flag == 2){
			lstrcat(tooltip_.leftText,"\r"); 
			lstrcat(tooltip_.rightText,"\r"); //??? ????
			tooltip_.infoLineCount++;

			wsprintf(szTemp,"%s",NowMyShopSell); 
			lstrcat(tooltip_.leftText,szTemp);
			lstrcpy(szTemp2,"\r"); //??? ???? 
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			tooltip_.redLines[9] = tooltip_.infoLineCount;
		}
	}

	if(smConfig.DebugMode && VRKeyBuff[VK_CONTROL] ){ //?????? ????? ?©ª????? ??????? 
		
		wsprintf(szTemp,"%d\r",pItem->sItemInfo.ItemHeader.dwChkSum); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

		wsprintf(szTemp,"%d\r",pItem->sItemInfo.ItemHeader.Head); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //??? ???? 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}


	GetInfoBoxSize(pItem , tooltip_.infoLineCount);

	tooltip_.lineCount = tooltip_.infoLineCount;

	return TRUE;

}

//????? ??? ????? 
