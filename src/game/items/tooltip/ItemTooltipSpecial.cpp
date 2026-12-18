#include "core/text/BoundedText.h"
#include <cstdio>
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
		Priston::Text::Copy(szTemp,sinSpecialName[0]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Attack_Speed);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Critical_Hit){ 
		Priston::Text::Copy(szTemp,sinSpecialName[1]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",tooltip_.info.JobItem.Add_Critical_Hit,"%");
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Defence){ 
		Priston::Text::Copy(szTemp,sinSpecialName[2]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Defence);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_fAbsorb){ 
		sinAbsorb = (int)(tooltip_.info.JobItem.Add_fAbsorb*10.001f);
		sinRightSpot =  sinAbsorb %10; //????? ???????
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinSpecialName[3]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_fBlock_Rating ){ 
		BlockRate = (int)(tooltip_.info.JobItem.Add_fBlock_Rating);
		Priston::Text::Copy(szTemp,sinSpecialName[4]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d%s\r",BlockRate,"%");
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	
	if(tooltip_.info.JobItem.Add_fMagic_Mastery){ 
		sinMagic_Mastery = (int)(tooltip_.info.JobItem.Add_fMagic_Mastery);
		Priston::Text::Copy(szTemp,sinSpecialName[5]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",sinMagic_Mastery);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_fSpeed){ 
		sinSpeed  = (int)(tooltip_.info.JobItem.Add_fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //????? ???????
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinSpecialName[6]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot,sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_Resistance[0]){
		Priston::Text::Copy(szTemp,sinSpecialName[7]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[0]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}
	if(tooltip_.info.JobItem.Add_Resistance[1]){
		Priston::Text::Copy(szTemp,sinSpecialName[8]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}

	if(tooltip_.info.JobItem.Add_Resistance[2]){
		Priston::Text::Copy(szTemp,sinSpecialName[9]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[2]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[3]){
		Priston::Text::Copy(szTemp,sinSpecialName[10]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[3]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[4]){
		Priston::Text::Copy(szTemp,sinSpecialName[11]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[4]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[5]){
		Priston::Text::Copy(szTemp,sinSpecialName[12]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[5]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[6]){
		Priston::Text::Copy(szTemp,sinSpecialName[13]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[6]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Add_Resistance[7]){
		Priston::Text::Copy(szTemp,sinSpecialName[14]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Resistance[7]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Damage[1]){
		Priston::Text::Copy(szTemp,sinSpecialName[15]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"LV/%d\r",tooltip_.info.JobItem.Lev_Damage[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Rating){
		Priston::Text::Copy(szTemp,sinSpecialName[16]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"LV/%d\r",tooltip_.info.JobItem.Lev_Attack_Rating);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Add_Shooting_Range){
		Priston::Text::Copy(szTemp,sinSpecialName[17]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Add_Shooting_Range);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Resistance[0]){
		Priston::Text::Copy(szTemp,sinSpecialName[18]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[0]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[1]){
		Priston::Text::Copy(szTemp,sinSpecialName[19]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[1]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[2]){
		Priston::Text::Copy(szTemp,sinSpecialName[20]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[2]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[3]){
		Priston::Text::Copy(szTemp,sinSpecialName[21]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[3]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[4]){
		std::snprintf(szTemp, Priston::Text::Capacity(szTemp),sinSpecialName[22]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[4]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Lev_Attack_Resistance[5]){
		Priston::Text::Copy(szTemp,sinSpecialName[23]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[5]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;


	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[6]){
		Priston::Text::Copy(szTemp,sinSpecialName[24]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[6]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Attack_Resistance[7]){
		Priston::Text::Copy(szTemp,sinSpecialName[25]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d\r",tooltip_.info.JobItem.Lev_Attack_Resistance[7]);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Life){
		Priston::Text::Copy(szTemp,sinSpecialName[26]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"LV/%d\r",tooltip_.info.JobItem.Lev_Life);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Lev_Mana){
		Priston::Text::Copy(szTemp,sinSpecialName[27]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"LV/%d\r",tooltip_.info.JobItem.Lev_Mana);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	int sinPer_Regen;
	if(tooltip_.info.JobItem.Per_Life_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Life_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;

		Priston::Text::Copy(szTemp,sinSpecialName[28]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot , sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.JobItem.Per_Mana_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Mana_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinSpecialName[29]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot , sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.JobItem.Per_Stamina_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(tooltip_.info.JobItem.Per_Stamina_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //????? ???????
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		Priston::Text::Copy(szTemp,sinSpecialName[30]);
		std::snprintf(szTemp2, Priston::Text::Capacity(szTemp2),"%d.%d\r",sinLeftSpot , sinRightSpot);
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	
	char szTemp7[64];
	memset(szTemp7,0,sizeof(szTemp7)); 
	if(cShop.OpenFlag){  //?????? ?????????? ?????? ??????   
		Priston::Text::Copy(szTemp,"\r");
		Priston::Text::Copy(szTemp2,"\r");
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	
		if(tooltip_.info.Price && pItem->CODE != (sinGF1|sin01) && pItem->CODE != (sinGF1|sin02)){ //?????????? ?????? ?????????¢¥?       
			if(Flag == 2){ //?¥ê??? 
				tooltip_.price = 	cInvenTory.GetInvenItemPrice(pItem);
				pItem->SellPrice = tooltip_.price.SellPrice; //??? ?????? ??????? 
				Priston::Text::Copy(szTemp,sinSpecialName[31]);
//				wsprintf(szTemp2,"%d\r",pItem->SellPrice);
				NumLineComa(pItem->SellPrice, szTemp7);
				Priston::Text::Copy(szTemp2,szTemp7);
				Priston::Text::Append(szTemp2,"\r");

			}
			if(Flag == 1){ //???? 
				Priston::Text::Copy(szTemp,sinSpecialName[32]);
				//--------------------------------------------------------------------------//
				#ifdef HASIEGE_MODE
					//<ha>?????? ???????? ?????????? ???????
					NumLineComa(cShop.haShopItemPrice(tooltip_.info.Price), szTemp7);
				#else
					NumLineComa(tooltip_.info.Price, szTemp7);
				#endif
				//---------------------------------------------------------------------------//
				
				Priston::Text::Copy(szTemp2,szTemp7);
				Priston::Text::Append(szTemp2,"\r");

				//wsprintf(szTemp2,"%d\r",sInfo.Price);
				

			}
				
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
		}

	}
	tooltip_.shopPriceLine = 0;
	if(cMyShop.OpenFlag || cCharShop.OpenFlag){  
		if(Flag == 3){ //???¥ë??? 
			Priston::Text::Copy(szTemp,"\r");
			Priston::Text::Copy(szTemp2,"\r");
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			Priston::Text::Copy(szTemp,MyShopItemSell5);
			NumLineComa(MyShopItemSellMoney2, szTemp7);
			Priston::Text::Copy(szTemp2,szTemp7);
			Priston::Text::Append(szTemp2,"    \r");

			//wsprintf(szTemp2,"%d\r",MyShopItemSellMoney2);
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.shopPriceLine = tooltip_.infoLineCount;

		}
	}
	if(pItem->CODE == (sinGF1|sin01) ){        
		Priston::Text::Append(tooltip_.leftText,"\r");
		Priston::Text::Append(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		std::snprintf(szTemp, Priston::Text::Capacity(szTemp),sinGold,tooltip_.info.Price); 
		Priston::Text::Append(szTemp,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	}

	//?????? ????????? ??????????? ?????? 
	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_COPY_ITEM){
		Priston::Text::Append(tooltip_.leftText,"\r");
		Priston::Text::Append(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		Priston::Text::Copy(szTemp,sinCopyItem5); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[6] = tooltip_.infoLineCount;

	}

	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_GIVE_ITEM ){
		Priston::Text::Append(tooltip_.leftText,"\r");
		Priston::Text::Append(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		Priston::Text::Copy(szTemp,sinGiveItem5); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[7] = tooltip_.infoLineCount;

	}
	////////????????? ??????
	if ( cItem.GetItemLimitTime( pItem )==FALSE ) {
	//if(pItem->LimitTimeFlag){
		Priston::Text::Append(tooltip_.leftText,"\r");
		Priston::Text::Append(tooltip_.rightText,"\r"); //??? ????
		tooltip_.infoLineCount++;

		Priston::Text::Copy(szTemp,sinItemLimitTimeOverMsg); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.redLines[8] = tooltip_.infoLineCount;

	}
	///////????????? ??????
	if(MyShopItemIndex[Index]){ 
		if(Flag == 2){
			Priston::Text::Append(tooltip_.leftText,"\r"); 
			Priston::Text::Append(tooltip_.rightText,"\r"); //??? ????
			tooltip_.infoLineCount++;

			std::snprintf(szTemp, Priston::Text::Capacity(szTemp),"%s",NowMyShopSell); 
			Priston::Text::Append(tooltip_.leftText,szTemp);
			Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
			Priston::Text::Append(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			tooltip_.redLines[9] = tooltip_.infoLineCount;
		}
	}

	if(smConfig.DebugMode && VRKeyBuff[VK_CONTROL] ){ //?????? ????? ?©ª????? ??????? 
		
		std::snprintf(szTemp, Priston::Text::Capacity(szTemp),"%d\r",pItem->sItemInfo.ItemHeader.dwChkSum); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

		std::snprintf(szTemp, Priston::Text::Capacity(szTemp),"%d\r",pItem->sItemInfo.ItemHeader.Head); 
		Priston::Text::Append(tooltip_.leftText,szTemp);
		Priston::Text::Copy(szTemp2,"\r"); //??? ???? 
		Priston::Text::Append(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}


	GetInfoBoxSize(pItem , tooltip_.infoLineCount);

	tooltip_.lineCount = tooltip_.infoLineCount;

	return TRUE;

}

//????? ??? ????? 
