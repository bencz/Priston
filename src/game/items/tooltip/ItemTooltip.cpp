#include "game/items/ItemTable.h"
#include "app/sinLinkHeader.h"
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

	tooltip_.unique = 0; //����ũ �������� üũ�Ѵ� 
	tooltip_.kindFlag = 0;


	tooltip_.infoLineCount=0; //�������� �ټ�
	tooltip_.specialItemLine = 0; //Ưȭ ������ ���ν��� �� �ʱ�ȭ 

	if(pItem->Class == ITEM_CLASS_WEAPON_ONE )
		tooltip_.weaponClass = 1;

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO )
		tooltip_.weaponClass = 2;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA1 )
		tooltip_.weaponClass = 3;
	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA2 ) //�κ� 
		tooltip_.weaponClass = 4;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinOM1 ) //���� 
		tooltip_.weaponClass = 4;

	
	for(int t=0;t<10;t++){ //�ʱ�ȭ 
		tooltip_.redLines[t] = 0;
		tooltip_.requiredLines[t] = 0;
	}
	for ( int t = 0; t <10; t++ )
	{
		tooltip_.mixLines[t] = 0;
		tooltip_.agingLines[t] = 0;

	}

	
	tooltip_.requirements.rDexterity = 0;  //�䱸ġ �÷� �ʱ�ȭ 
	tooltip_.requirements.rHealth    = 0;
	tooltip_.requirements.rLevel     = 0;
	tooltip_.requirements.rSpirit    = 0;
	tooltip_.requirements.rStrength  = 0;
	tooltip_.requirements.rTalent    = 0;

	memset(&szTemp,0,sizeof(szTemp));
	memset(&szTemp2,0,sizeof(szTemp2));
	memset(&tooltip_.leftText,0,sizeof(tooltip_.leftText));
	memset(&tooltip_.rightText,0,sizeof(tooltip_.rightText));

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO && pItem->ItemPosition){ //���ڵ� ���� �ϰ�� 
		memcpy(&tooltip_.info,&cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo,sizeof(sITEMINFO));

	}
	else
		memcpy(&tooltip_.info,&pItem->sItemInfo,sizeof(sITEMINFO));
	const char *displayName = Priston::Items::ItemDisplayName(tooltip_.info.CODE, tooltip_.info.ItemName);
	if(displayName != tooltip_.info.ItemName)
		lstrcpyn(tooltip_.info.ItemName, displayName, sizeof(tooltip_.info.ItemName));

	
	#ifdef	_LANGUAGE_CHINESE //�ؿ� //�߱� 100�� ������ ǥ�� ����
	{
		if( tooltip_.info.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[0]);
		}

		if( tooltip_.info.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[1]);
		}

		if( tooltip_.info.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[2]);
		}

		if( tooltip_.info.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[7]);
		}

		if( tooltip_.info.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[3]);
		}

		if( tooltip_.info.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[4]);
		}
	
		if( tooltip_.info.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[5]);
		}

		if( tooltip_.info.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[6]);
		}

	}
	#endif
	#ifdef	_LANGUAGE_ENGLISH //�ؿ� //���� 100�� ������ ǥ�� ����
	{
		if( tooltip_.info.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[0]);
		}

		if( tooltip_.info.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[1]);
		}

		if( tooltip_.info.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[2]);
		}

		if( tooltip_.info.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[7]);
		}

		if( tooltip_.info.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[3]);
		}

		if( tooltip_.info.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(tooltip_.info.ItemName,ha100LVQuestItemName[4]);
		}
	
		if( tooltip_.info.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[5]);
		}

		if( tooltip_.info.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[6]);
		}

		//DRZ_EDIT Add new class Quest Weapon here.

	}
	#endif
	#ifdef	_LANGUAGE_VEITNAM //�ؿ� //��Ʈ�� 100�� ������ ǥ�� ����
	{
		if( tooltip_.info.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[0]);
		}

		if( tooltip_.info.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[1]);
		}

		if( tooltip_.info.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[2]);
		}

		if( tooltip_.info.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[7]);
		}

		if( tooltip_.info.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[3]);
		}

		if( tooltip_.info.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[4]);
		}
	
		if( tooltip_.info.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[5]);
		}

		if( tooltip_.info.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(tooltip_.info.ItemName, ha100LVQuestItemName[6]);
		}

	}
	#endif

	if(tooltip_.info.UniqueItem)
		tooltip_.unique = 1; //����ũ ������ �÷� 
	if(tooltip_.info.ItemKindCode)
		tooltip_.kindFlag = tooltip_.info.ItemKindCode;

	//��� ������
	if(tooltip_.info.CODE == (sinQT1|sin06)){
		tooltip_.kindFlag = 100;
	}


	//������ �̸�
	if(tooltip_.weaponClass) 
		wsprintf(tooltip_.leftText,"%s%s\r",tooltip_.info.ItemName,"  "); //�׸��� �� ���� 
	else
		wsprintf(tooltip_.leftText,"%s\r",tooltip_.info.ItemName);
	
	//���ָӴ��ϰ��
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinPZ1 || (tooltip_.info.CODE & sinITEM_MASK2) == sinPZ2){
		if(tooltip_.info.PotionCount <= 1){
			wsprintf(tooltip_.leftText,"%s\r",sinLuckyBox);

		}
	}


	lstrcpy(tooltip_.rightText,"\r"); //��ĭ �ǳʶ� 
	tooltip_.infoLineCount++;
	
	//����¡ �������� ��� ������ ������ �ǳʶ� 
	if(tooltip_.info.ItemKindCode == ITEM_KIND_AGING ){
		if(tooltip_.info.ItemAgingCount[1]) tooltip_.agingGauge = 1;
		else tooltip_.agingGauge = 2;
		
		lstrcat(tooltip_.leftText,"\r\r");
		lstrcat(tooltip_.rightText,"\r\r"); //��ĭ  �ǳʶ� 
		tooltip_.infoLineCount++;
		tooltip_.infoLineCount++;
		if(tooltip_.info.ItemAgingCount[0]){
			tooltip_.agingBarLength = (int)((float)((float)125*(((float)tooltip_.info.ItemAgingCount[0]/(float)tooltip_.info.ItemAgingCount[1]))));


		}
		tooltip_.agingLevel4 = tooltip_.info.ItemAgingNum[0];

	}
	if(tooltip_.info.ItemKindCode == ITEM_KIND_QUEST_WEAPON && tooltip_.info.ItemAgingNum[0] < 4 &&
		(tooltip_.info.CODE & sinITEM_MASK2) != sinOR2){     
		lstrcat(tooltip_.leftText,"\r");  
		lstrcat(tooltip_.rightText,"\r"); //��ĭ
		tooltip_.infoLineCount++;

		wsprintf(szTemp,"%s:%d/%d  \r",QuestMonsterName[tooltip_.info.ItemAgingNum[1]],tooltip_.info.ItemAgingCount[1]-tooltip_.info.ItemAgingCount[0],tooltip_.info.ItemAgingCount[1]); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.questLine =  tooltip_.infoLineCount;

		lstrcat(tooltip_.leftText,"\r");
		lstrcat(tooltip_.rightText,"\r"); //��ĭ
		tooltip_.infoLineCount++;


	}

	/////////////��ȯ ������ 
	
	if(pItem->CODE == (sinEC1|sin01)){ //�ʺ������� ���� 
		lstrcpy(szTemp,TownName[0]); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(pItem->CODE == (sinEC1|sin02)){ //�ʺ������� ���� 
		lstrcpy(szTemp,TownName[1]); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(pItem->CODE == (sinEC1|sin04)){ //���ο������
		lstrcpy(szTemp,TownName[2]); 
		lstrcat(tooltip_.leftText,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	//TEST
	/*
	char szTestLinkCore[32];
	memcpy(szTestLinkCore,"��ũ �ھ� �̹����������",32); 
	szTestLinkCore[9]=0;
	char szLinkName[24];
	int len = lstrlen(szTestLinkCore);
	if(szTestLinkCore[len+1] != NULL){
		lstrcpy(szLinkName,&szTestLinkCore[len+1]);
		lstrcpy(szTemp,szLinkName); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}
	*/


	if(pItem->CODE == (sinGP1|sin10) || pItem->CODE == (sinGP1|sin22) ){ //Ŭ�� ũ����Ż // pluto ����� �����
		lstrcpy(szTemp,ClanCristalName); 
		lstrcat(tooltip_.leftText,szTemp);
        lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		for(cnt = 0; cnt <10; cnt++){
			if(!tooltip_.mixLines[cnt]){
				tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
				break;
			}
		}
	}

	//��ũ�ھ� �̸����� ĳ���� �̸��� ���� 
	int len = lstrlen(pItem->sItemInfo.ItemName);   
	char szLinkName[24];
	if(pItem->CODE == (sinEC1|sin05)){ //��ũ�ھ�
		lstrcpy(szTemp,LinkCoreName); 
		lstrcat(tooltip_.leftText,szTemp);
        lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if(pItem->sItemInfo.ItemName[len+1] != NULL){ 
			//�������� ��ĭ�ǳʶ�
			lstrcat(tooltip_.leftText,"\r");
			lstrcat(tooltip_.rightText,"\r"); //��ĭ  �ǳʶ� 
			tooltip_.infoLineCount++;

			lstrcpy(szLinkName,&pItem->sItemInfo.ItemName[len+1]);
			lstrcpy(szTemp,szLinkName);
			lstrcat(tooltip_.leftText,DesLinkCore); //���: �̶�� �ٿ��ش�
			lstrcat(tooltip_.leftText,szTemp);
            lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
			lstrcat(tooltip_.leftText,szTemp2); //�̸��ڿ� \r�� �����Ƿ� �ϳ��ٿ��ش�
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;

			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}

		}
	}

	/* �ƽ����� ������ ����ߵ� -_-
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
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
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
	
	if(tooltip_.info.Damage[0] || tooltip_.info.Damage[1]){ //���ݷ�  ����ġ 
		lstrcpy(szTemp,sinAbilityName[0]); 
		wsprintf(szTemp2,"%d-%d\r",tooltip_.info.Damage[0],tooltip_.info.Damage[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if((tooltip_.info.CODE & sinITEM_MASK2)==sinWA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWC1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWH1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWP1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS2 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWT1 )

				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}
		
	}

	if(tooltip_.info.Attack_Speed){  
		lstrcpy(szTemp,sinAbilityName[1]);
		if(CheckQuestItemDownFlag && tooltip_.info.ItemKindCode == ITEM_KIND_QUEST_WEAPON){
			wsprintf(szTemp2,"%d\r",tooltip_.info.Attack_Speed-2);
			tooltip_.redLines[9] = tooltip_.infoLineCount+1;
		}
		else{
			wsprintf(szTemp2,"%d\r",tooltip_.info.Attack_Speed);
		}
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[2]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Shooting_Range);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		/*
		if((sInfo.ItemKindMask & SIN_ADD_ATTACK_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++)
				if(!MixItemLine[cnt])MixItemLine[cnt] = ItemInfoCol;


		}
		*/
		//����¡ ���� 
		/*
		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWS1||
				(sInfo.CODE & sinITEM_MASK2)==sinWT1)
				AgingItemLine[AgingCnt++] = ItemInfoCol;

		}
		*/


	}
	if(tooltip_.info.Critical_Hit){
		lstrcpy(szTemp,sinAbilityName[3]);
		wsprintf(szTemp2,"%d%s\r",tooltip_.info.Critical_Hit,"%");
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_CRITICAL)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	(tooltip_.info.CODE & sinITEM_MASK2)==sinWC1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWP1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWT1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS2 )
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}				
	}

	//��� ���� 
	if(tooltip_.info.Defence){
		lstrcpy(szTemp,sinAbilityName[4]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Defence);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_DEFENCE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	(tooltip_.info.CODE & sinITEM_MASK2)==sinOM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA2 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDG1 || // ����� - ����¡ ������ �߰�(�尩)
				(tooltip_.info.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}				

	}

	if(tooltip_.info.Attack_Rating){
		lstrcpy(szTemp,sinAbilityName[5]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Attack_Rating);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_ATTACK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}
		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if((tooltip_.info.CODE & sinITEM_MASK2)==sinWA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWC1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWH1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWP1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS2 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}
		}		
	}

	if(tooltip_.info.fAbsorb){  
		//sinAbsorb = (int)(sInfo.fAbsorb*10.001f);
		sinAbsorb = (int)(GetItemAbsorb(&tooltip_.info)*10.001f);
		sinRightSpot =  sinAbsorb %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[6]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
			if(	(tooltip_.info.CODE & sinITEM_MASK2)==sinOM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA2 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDG1 ){  // ����� - ����¡ ������ �߰�(�尩)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}
		}				
	}

	if(tooltip_.info.fBlock_Rating){
		BlockRate = (int)(tooltip_.info.fBlock_Rating);
		lstrcpy(szTemp,sinAbilityName[7]);
		wsprintf(szTemp2,"%d%s\r",BlockRate,"%");
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
	
		if((tooltip_.info.ItemKindMask & SIN_ADD_BLOCK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}

			}
		}

		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if(	(tooltip_.info.CODE & sinITEM_MASK2)==sinDS1)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;

		}				


	}

	//�̵� ���� 
	if(tooltip_.info.fSpeed){
		sinSpeed  = (int)(tooltip_.info.fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[8]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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

	if(tooltip_.info.Durability[0] || tooltip_.info.Durability[1]){ //������ ����ġ 
		lstrcpy(szTemp,sinAbilityName[9]); 		
		wsprintf(szTemp2,"%d/%d\r",tooltip_.info.Durability[0],tooltip_.info.Durability[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

		if(tooltip_.info.ItemAgingNum[0]){
			if((tooltip_.info.CODE & sinITEM_MASK2)==sinWA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWH1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinOM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDA2 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(tooltip_.info.CODE & sinITEM_MASK2)==sinDG1 || // ����� - ����¡ ������ �߰�(�尩)
				(tooltip_.info.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}

	}

	//ȸ���� 
	if(tooltip_.info.Mana[0] || tooltip_.info.Mana[1]){
		lstrcpy(szTemp,sinAbilityName[10]);
		wsprintf(szTemp2,"%d-%d\r",tooltip_.info.Mana[0],tooltip_.info.Mana[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Life[0] || tooltip_.info.Life[1]){
		lstrcpy(szTemp,sinAbilityName[11]);
		wsprintf(szTemp2,"%d-%d\r",tooltip_.info.Life[0],tooltip_.info.Life[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Stamina[0] || tooltip_.info.Stamina[1]){
		lstrcpy(szTemp,sinAbilityName[12]);
		wsprintf(szTemp2,"%d-%d\r",tooltip_.info.Stamina[0],tooltip_.info.Stamina[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	//���׷� 
	if(tooltip_.info.Resistance[0]){
		lstrcpy(szTemp,sinAbilityName[13]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[0]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[14]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[1]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Resistance[2]){
		lstrcpy(szTemp,sinAbilityName[15]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[2]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[16]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[3]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[17]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[4]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[18]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[5]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[19]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[6]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	if(tooltip_.info.Resistance[7]){
		lstrcpy(szTemp,sinAbilityName[20]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Resistance[7]);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}

	if(tooltip_.info.fLife_Regen && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(tooltip_.info.fLife_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[21]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[22]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[23]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[24]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[25]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		if((tooltip_.info.ItemKindMask & SIN_ADD_MANA)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!tooltip_.mixLines[cnt]){
					tooltip_.mixLines[cnt] = tooltip_.infoLineCount;
					break;
				}
			}
		}

		//����¡ ���� 
		if(tooltip_.info.ItemAgingNum[0]){
			if((tooltip_.info.CODE & sinITEM_MASK2)==sinWM1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWS1 ||
				(tooltip_.info.CODE & sinITEM_MASK2)==sinWT1){
				tooltip_.agingLines[AgingCnt++] = tooltip_.infoLineCount;
			}

		}

	}
	if(tooltip_.info.fIncrease_Stamina){
		AddState = (int)tooltip_.info.fIncrease_Stamina;
		lstrcpy(szTemp,sinAbilityName[26]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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
		lstrcpy(szTemp,sinAbilityName[27]); 		
		wsprintf(szTemp2,"%d\r",tooltip_.info.Potion_Space);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;

	}
	//�䱸ġ 
	int i = 0;
	if(tooltip_.info.Level){  
		lstrcpy(szTemp,sinAbilityName[28]);
		if((tooltip_.info.CODE & sinITEM_MASK2) == sinFO1){
			lstrcat(tooltip_.leftText,"\r");
			lstrcat(tooltip_.rightText,"\r"); //��ĭ  �ǳʶ� 
			tooltip_.infoLineCount++;

			for( i = 0; i < 12 ; i++){ // ����� : ��� ���� �߰��� ���� ���� 12�� ����
				if( ((pItem->CODE&sinITEM_MASK3)== SheltomCode2[i]) ) // ����� - �Ϲ� ���� �߰�
				{
					if(i <= 3){
						wsprintf(szTemp2,"%d-%d\r",ForceOrbUseLevel[i][0],ForceOrbUseLevel[i][1]);
					}
					else{
						wsprintf(szTemp2,"%d+\r",ForceOrbUseLevel[i][0]);
					}
					break;
				}
				else if(((pItem->CODE&sinITEM_MASK3)== MagicSheltomCode[i])) // ����� - ���� ����(��� ����)
				{
					if(i <= 3){
						wsprintf(szTemp2,"%d-%d\r",MagicForceOrbUseLevel[i][0],MagicForceOrbUseLevel[i][1]);
					}
					else{
						wsprintf(szTemp2,"%d+\r",MagicForceOrbUseLevel[i][0]);
					}
					break;
				}
				else if( ( (pItem->CODE&sinITEM_MASK3)== BillingMagicSheltomCode[i]) ) // ����� - ��� ���� ���� �߰�
				{
					wsprintf(szTemp2,"%d+\r",BillingMagicForceOrbUseLevel[i][0]);
					break;
				}
			}
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.requiredLines[0] = tooltip_.infoLineCount;
			if(sinChar->Level < ForceOrbUseLevel[i][0] ||
				sinChar->Level > ForceOrbUseLevel[i][1]){
				tooltip_.requirements.rLevel = 1;
				tooltip_.redLines[0]=tooltip_.infoLineCount;
			}

		}
		else{
			wsprintf(szTemp2,"%d\r",tooltip_.info.Level);
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.requiredLines[0] = tooltip_.infoLineCount;
			if(tooltip_.info.Level >sinChar->Level){
				tooltip_.requirements.rLevel = 1;
				tooltip_.redLines[0]=tooltip_.infoLineCount;
			}
		}
	}

	//��������
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinFO1){      
		for( i = 0; i < 12 ; i++){ // ����� : ��� ���� �߰��� ���� ���� 12�� ����
			if((pItem->CODE&sinITEM_MASK3)== SheltomCode2[i]){
				lstrcpy(szTemp,sinAddDamageItem); 		
				wsprintf(szTemp2,"%d\r",ForceOrbDamage[i]);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				// ����� : ��� ���� �߰�
				if(i>5 && i<10){ // ����� : ��� ���� �߰�(��Ű, �����, �췹����, �̶��� ������ ��� ���ݷ� ���� 10%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",10,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==10){ // ����� : ��� ���� �߰�(���丣�� ������ ��� ���ݷ� ���� 15%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",15,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==11){ // ����� : ��� ���� �߰�(�̴ϱ׸� ������ ��� ���ݷ� ���� 20%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",20,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",ForceOrbUseTime[i],SecName);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;
			}
			else if((pItem->CODE&sinITEM_MASK3)== MagicSheltomCode[i]) // ����� - ���� ���� �߰�
			{
				lstrcpy(szTemp,sinAddDamageItem); 		
				wsprintf(szTemp2,"%d\r",MagicForceOrbDamage[i]);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				// ����� - ���� ���� �߰�
				if(i>5 && i<10){ // ����� - ���� ���� �߰�(��Ű, �����, �췹����, �̶��� ������ ��� ���ݷ� ���� 10%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",10,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==10){ // ����� - ���� ���� �߰�(���丣�� ������ ��� ���ݷ� ���� 15%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",15,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}
				else if(i==11){ // ����� - ���� ���� �߰�(�̴ϱ׸� ������ ��� ���ݷ� ���� 20%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",20,"%");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
				}

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",MagicForceOrbUseTime[i],SecName);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;	
			}
			else if((pItem->CODE&sinITEM_MASK3)== BillingMagicSheltomCode[i]) // ����� - ��� ���� ���� �߰�
			{
				// ����� - ��� ���� ���� �߰�(���ݷ� ���� 15%�� �� �ٿ��ش�) 
				lstrcpy(szTemp,AddPercentDamage3);
				wsprintf(szTemp2,"%d%s\r",15,"%");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",BillingMagicForceOrbUseTime[i],SecName);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;	
			}
		}
	}

	//�Ѻ��̺�Ʈ �׽�Ʈ //Kyle����
	//14��
	if(pItem->sItemInfo.CODE == (sinDA1|sin48) || pItem->sItemInfo.CODE == (sinDA2|sin48))
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime);
		lstrcpy(szTemp,sinContinueTimeItem); 		
		wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//�� �� �� : �����,  �ۼ��� : 08.04.07
	//��    �� : Ŭ��ġ���� ����
	//�����Ⱓ : 5��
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
		lstrcpy(szTemp,sinContinueTimeItem); 		
		wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//�� �� �� : �����,  �ۼ��� : 09.12.08
	//��    �� : ��Ÿ ��, ��Ÿ �ƹķ� �Ⱓ���� ����
	//�����Ⱓ : 3��
	if( pItem->sItemInfo.CODE == (sinOR2|sin27) || pItem->sItemInfo.CODE == (sinOA1|sin32) )  // ��Ÿ ��, �ƹķ�
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*3)-(NowTime-pItem->sItemInfo.dwCreateTime);
	//	DWORD Time    = 0;  // ����� : ��Ÿ��, ��Ÿ�ƹķ��� �ͽ��ĵǸ鼭 �ð��� �ʱ�ȭ �Ǿ� ������ ������Ű�� ����. �����ð� 0���� ǥ��
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  

		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}
	
	//�� �� �� : �����,  �ۼ��� : 09.07.31
	//��    �� : �̺�Ʈ ��, �̺�Ʈ �ƹķ� �Ⱓ���� ����
	//�����Ⱓ : 7��
	if( pItem->sItemInfo.CODE == (sinOR2|sin28) || pItem->sItemInfo.CODE == (sinOA1|sin33) )  // �̺�Ʈ ��, �ƹķ�
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		//DWORD Time    = 0;  // ����� - �̺�Ʈ��, �̺�Ʈ�ƹķ� ������ ������Ű�� ����. �����ð� 0���� ǥ��
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//�� �� �� : �����,  �ۼ��� : 09.12.17
	//��    �� : �̺�Ʈ ��, �̺�Ʈ �ƹķ� �Ⱓ���� ����
	//�����Ⱓ : 1�ð�
	if( pItem->sItemInfo.CODE == (sinOR2|sin29) || pItem->sItemInfo.CODE == (sinOA1|sin34) )  // �̺�Ʈ ��, �ƹķ�
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime); // 1�ð����� ����
		//DWORD Time    = 0;  // ����� - �̺�Ʈ��, �̺�Ʈ�ƹķ� ������ ������Ű�� ����. �����ð� 0���� ǥ��
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
		//	wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  // 1�� �̻� ������
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������

		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//�� �� �� : �����,  �ۼ��� : 09.12.17
	//��    �� : �̺�Ʈ ��, �̺�Ʈ �ƹķ� �Ⱓ���� ����
	//�����Ⱓ : 1��
	if( pItem->sItemInfo.CODE == (sinOR2|sin30) || pItem->sItemInfo.CODE == (sinOA1|sin35) )  // �̺�Ʈ ��, �ƹķ�
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24)-(NowTime-pItem->sItemInfo.dwCreateTime); // 1�Ϸ� ����
		//DWORD Time    = 0;  // ����� - �̺�Ʈ��, �̺�Ʈ�ƹķ� ������ ������Ű�� ����. �����ð� 0���� ǥ��
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			//	wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  // 1�� �̻� ������
				wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
			//	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������

		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	//�� �� �� : �庰,  �ۼ��� : 10.02.02
	//��    �� : ��Ʈ��(�߷�Ÿ�� �̺�Ʈ) �Ⱓ���� ����
	//�����Ⱓ : 7��
	if( pItem->sItemInfo.CODE == (sinOR2|sin33) ) 
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		//DWORD Time    = 0;  // 
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//�� �� �� : �庰,  �ۼ��� : 10.02.09
	//��    �� : ���� ����� �Ⱓ���� ����
	//�����Ⱓ : 7��
	if( pItem->sItemInfo.CODE == (sinOA1|sin36) )  // ������ �����
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  

		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - ĵ������
	//�� �� �� : �庰,  �ۼ��� : 10.02.24
	//��    �� : ��Ʈ�ƹķ�(ĵ������) �Ⱓ���� ����
	//�����Ⱓ : 7��
	if( pItem->sItemInfo.CODE == (sinOA1|sin37) ) 
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		//DWORD Time    = 0;  // 
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	// �庰 - ���ǵ� ����(1��)
	if( pItem->sItemInfo.CODE == (sinDB1|sin33) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*1)-(NowTime-pItem->sItemInfo.dwCreateTime);
		lstrcpy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - ���ǵ� ����(1�ð�)
	if( pItem->sItemInfo.CODE == (sinDB1|sin34) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime);
		lstrcpy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	// �庰 - ���� �ϸ�(1��)
	if( pItem->sItemInfo.CODE == (sinOA2|sin33) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*1)-(NowTime-pItem->sItemInfo.dwCreateTime);
		lstrcpy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - ���� �ϸ�(1�ð�)
	if( pItem->sItemInfo.CODE == (sinOA2|sin34) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60)-(NowTime-pItem->sItemInfo.dwCreateTime);
		lstrcpy(szTemp,sinContinueTimeItem); 	
		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - �ҿｺ��
	//�����Ⱓ : 7��
	if( pItem->sItemInfo.CODE == (sinOR2|sin36) || pItem->sItemInfo.CODE == (sinOR2|sin37) ||
		pItem->sItemInfo.CODE == (sinOR2|sin38) || pItem->sItemInfo.CODE == (sinOR2|sin39) ||
		pItem->sItemInfo.CODE == (sinOR2|sin40) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		//DWORD Time    = 0;  // 
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - �ҿｺ��
	//�����Ⱓ : 14��
	if( pItem->sItemInfo.CODE == (sinOA1|sin39) || pItem->sItemInfo.CODE == (sinOA1|sin40) ||
		pItem->sItemInfo.CODE == (sinOA1|sin41) || pItem->sItemInfo.CODE == (sinOA1|sin42) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime); // 7�Ϸ� ����
		//DWORD Time    = 0;  // 
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}

	// �庰 - ���� �̺�Ʈ �̺�Ʈ �ƹķ�, �� 
	//�����Ⱓ : 14��
	if( pItem->sItemInfo.CODE == (sinOR2|sin34) || pItem->sItemInfo.CODE == (sinOR2|sin35) ||
		pItem->sItemInfo.CODE == (sinOA1|sin38) )
	{
		DWORD NowTime = GetPlayTime_T();
		DWORD Time    = (60*60*24*14)-(NowTime-pItem->sItemInfo.dwCreateTime);
		//DWORD Time    = 0;  // 
		lstrcpy(szTemp,sinContinueTimeItem);

		if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
			wsprintf(szTemp2,"%s\r",ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
		else
			wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  
		//	wsprintf(szTemp2,"%d%s%d%s\r",(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2); //1�Ϸ� ������
		// 	wsprintf(szTemp2,"%d%s\r",(Time/60)%60,sinMinute2);  // 1�ð����� ������
		
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;	
	}


	//��Ƽ�� �ڽ�Ƭ
	//7��
	 if(pItem->sItemInfo.CODE == (sinDA1|sin31) || pItem->sItemInfo.CODE == (sinDA2|sin31) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin33) || pItem->sItemInfo.CODE == (sinDA2|sin33) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin35) || pItem->sItemInfo.CODE == (sinDA2|sin35) ||
		pItem->sItemInfo.CODE == (sinDA1|sin37) || pItem->sItemInfo.CODE == (sinDA2|sin37) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin39) || pItem->sItemInfo.CODE == (sinDA2|sin39) ||
		pItem->sItemInfo.CODE == (sinDA1|sin41) || pItem->sItemInfo.CODE == (sinDA2|sin41) ||
		pItem->sItemInfo.CODE == (sinDA1|sin43) || pItem->sItemInfo.CODE == (sinDA2|sin43) ||
		pItem->sItemInfo.CODE == (sinDA1|sin45) || pItem->sItemInfo.CODE == (sinDA2|sin45) ||
	    pItem->sItemInfo.CODE == (sinDB1|sin31) || // ����� - ���ǵ� ����(7��) �߰�
		pItem->sItemInfo.CODE == (sinOA2|sin31) || // ����� - ���� �ϸ�(7��) �߰�
		pItem->sItemInfo.CODE == (sinOR2|sin31) || // ����� - ���� ���� �� �߰�(�ٺ�)
		pItem->sItemInfo.CODE == (sinOR2|sin32) )  // ����� - ���� ���� �� �߰�(ǻ��)
	 {
				DWORD NowTime = GetPlayTime_T();
			    DWORD Time    = (60*60*24*7)-(NowTime-pItem->sItemInfo.dwCreateTime);
				lstrcpy(szTemp,sinContinueTimeItem); 	
				if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
					wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
				else
					wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;	

	}
	//30��
	 if(pItem->sItemInfo.CODE == (sinDA1|sin32) || pItem->sItemInfo.CODE == (sinDA2|sin32) ||
	    pItem->sItemInfo.CODE == (sinDA1|sin34) || pItem->sItemInfo.CODE == (sinDA2|sin34) || 
		pItem->sItemInfo.CODE == (sinDA1|sin36) || pItem->sItemInfo.CODE == (sinDA2|sin36) || 
	    pItem->sItemInfo.CODE == (sinDA1|sin38) || pItem->sItemInfo.CODE == (sinDA2|sin38) ||  
	    pItem->sItemInfo.CODE == (sinDA1|sin40) || pItem->sItemInfo.CODE == (sinDA2|sin40) ||
		pItem->sItemInfo.CODE == (sinDA1|sin42) || pItem->sItemInfo.CODE == (sinDA2|sin42) ||
		pItem->sItemInfo.CODE == (sinDA1|sin44) || pItem->sItemInfo.CODE == (sinDA2|sin44) ||
		pItem->sItemInfo.CODE == (sinDA1|sin46) || pItem->sItemInfo.CODE == (sinDA2|sin46) ||
		pItem->sItemInfo.CODE == (sinDA1|sin54) || pItem->sItemInfo.CODE == (sinDA2|sin54) || // ����� - ������ ���� �߰�(����)
		pItem->sItemInfo.CODE == (sinDA1|sin55) || pItem->sItemInfo.CODE == (sinDA2|sin55) || // ����� - ������ ���� �߰�(����)
		pItem->sItemInfo.CODE == (sinDB1|sin32) || // ����� - ���ǵ� ����(30��) �߰�
		pItem->sItemInfo.CODE == (sinOA2|sin32) || // ����� - ���� �ϸ�(30��) �߰�
		pItem->sItemInfo.CODE == (sinSP1|sin34) )  // ����� - ȣ���� ĸ��(30��) �߰�
	 {						
				DWORD NowTime = GetPlayTime_T();
			    DWORD Time    = (60*60*24*30)-(NowTime-pItem->sItemInfo.dwCreateTime);
				lstrcpy(szTemp,sinContinueTimeItem); 	
				if( DeleteEventItem_TimeOut( &pItem->sItemInfo )==TRUE ) // ������ �����Ⱓ�� 0�� ���� ����� �������� �ٽ� �ð��� �þ�� ���� ������.
					wsprintf(szTemp2,"%s\r", ExpireItem);  // ������ �Ⱓ�� ����Ǿ��� ��� �Ⱓ���� �޽����� �ѷ��ش�.  
				else
					wsprintf(szTemp2,"%d%s%d%s%d%s\r",(Time/60/60)/24,sinDay4,(Time/60/60)%24,sinHour4,(Time/60)%60,sinMinute2);  //
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;	
	}
	//�����̾� ����ȭ ������
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBI1 ){	
		for(int i=0;i<7;i++){ 
			if(pItem->CODE==dwPremiumItemCode[i]){
				lstrcpy(szTemp,PremiumItemDoc[i][0]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				lstrcpy(szTemp,PremiumItemDoc[i][1]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
				break;
			}
		}
	}
	//haGoon �籸�� ������
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinSE1){
		for(int i=0;i<MAX_SEEL_COUNT;i++){  // ����� - ���̿��� �� �߰� (3���� -> 4����) ������ ���� ���
			if(pItem->CODE==sReconItem[i].dwCODE){
				lstrcpy(szTemp,sinAbilityName[28]); 		
				wsprintf(szTemp2,"%d-%d\r",sReconItem[i].iLevel[0],sReconItem[i].iLevel[1]);
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;
			}
		}
	}

	//haGoon ������ ������ 
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBC1){
		for( i = 0; i < 16 ; i++){ 
			if((pItem->CODE&sinITEM_MASK3)== dwCastlItemCODE[i]){
				//������ ����
				if(i==5 || i==6 || i==7){
					lstrcpy(szTemp,CastlItemInfo[5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					lstrcpy(szTemp,CastlItemInfo2[5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
		
					wsprintf(szTemp,AttributeTower[3],60);
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					lstrcpy(szTemp,AttributeTower[i-5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
					tooltip_.redLines[1]=tooltip_.infoLineCount;
					
					break;
				}
				else if(i > 7){
					lstrcpy(szTemp,CastlItemInfo[6]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					lstrcpy(szTemp,CastlItemInfo2[6]);
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					wsprintf(szTemp,AttributeTower[3],60);
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					lstrcpy(szTemp,CharClassTarget[i-8]);
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;
					tooltip_.redLines[1]=tooltip_.infoLineCount;

					break;
				}
				else{
					lstrcpy(szTemp,CastlItemInfo[i]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					lstrcpy(szTemp,CastlItemInfo2[i]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(tooltip_.leftText,szTemp);
					lstrcat(tooltip_.rightText,szTemp2);
					tooltip_.infoLineCount++;

					if(i<3){
						 		
						wsprintf(szTemp,AttributeTower[3],30);
						wsprintf(szTemp2,"\r");
						lstrcat(tooltip_.leftText,szTemp);
						lstrcat(tooltip_.rightText,szTemp2);
						tooltip_.infoLineCount++;
					}
					break;
				}
			}
		}

	}

	// ����� - �ν��� ������(�����, ���, �ٷ�)
	if((tooltip_.info.CODE & sinITEM_MASK2) == sinBC1)
	{
		for( i = 0; i < 9 ; i++) // ���� �ν��� �������� 9������ �߰��Ǿ���.
		{ 
			if((pItem->CODE&sinITEM_MASK3)== dwBoosterItemCode[i])
			{
				int m,n=0; 
				if(i>=0 && i<=2) m=0; // ����� 
				if(i>=3 && i<=5) m=1; // ���
				if(i>=6 && i<=8) m=2; // �ٷ�

				//������ ����
				lstrcpy(szTemp,BoosterItemInfo[m]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				lstrcpy(szTemp,BoosterItemInfo2[m]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				if(i==0 || i==3 || i==6) n=0; // 1�ð�
				if(i==1 || i==4 || i==7) n=1; // 3�ð�
				if(i==2 || i==5 || i==8) n=2; // 1��
				wsprintf(szTemp,AttributeTower[3],BoosterItem_UseTime[n]);
				wsprintf(szTemp2,"\r");
				lstrcat(tooltip_.leftText,szTemp);
				lstrcat(tooltip_.rightText,szTemp2);
				tooltip_.infoLineCount++;

				break;
			}	

		}

	}

	if(tooltip_.info.Strength){
		lstrcpy(szTemp,sinAbilityName[29]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Strength);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[1] = tooltip_.infoLineCount;
		if(tooltip_.info.Strength >sinChar->Strength){
			tooltip_.requirements.rStrength = 1;
			tooltip_.redLines[1]=tooltip_.infoLineCount;

		}

	}

	if(tooltip_.info.Spirit && (tooltip_.info.CODE & sinITEM_MASK2) != sinFO1){
		lstrcpy(szTemp,sinAbilityName[30]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Spirit);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[2] = tooltip_.infoLineCount;
		if(tooltip_.info.Spirit > sinChar->Spirit){
			tooltip_.requirements.rSpirit = 1;
			tooltip_.redLines[2]=tooltip_.infoLineCount;
			
		}

	}
	
	if(tooltip_.info.Talent){
		lstrcpy(szTemp,sinAbilityName[31]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Talent);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[3] = tooltip_.infoLineCount;
		if(tooltip_.info.Talent > sinChar->Talent ){
			tooltip_.requirements.rTalent = 1;
			tooltip_.redLines[3]=tooltip_.infoLineCount;

		}
	}

	if(tooltip_.info.Dexterity){
		lstrcpy(szTemp,sinAbilityName[32]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Dexterity);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
		tooltip_.infoLineCount++;
		tooltip_.requiredLines[4] = tooltip_.infoLineCount;
		if(tooltip_.info.Dexterity > sinChar->Dexterity){
			tooltip_.requirements.rDexterity =1;
			tooltip_.redLines[4]=tooltip_.infoLineCount;

		}

	}
	if(tooltip_.info.Health){
		lstrcpy(szTemp,sinAbilityName[33]);
		wsprintf(szTemp2,"%d\r",tooltip_.info.Health);
		lstrcat(tooltip_.leftText,szTemp);
		lstrcat(tooltip_.rightText,szTemp2);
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

int cITEM::SearchSpecialItemJob(DWORD SpecialJob_CODE) //Ưȭ ĳ���� ���� ������  
{

//  WS201 WS202 WS203
	int cnt;

	char	szTemp[64];
	char    szTemp2[64];
	tooltip_.specialNameCount = 0;

	cnt = 0;
	while(1) {
		if ( JobDataBase[cnt].JobBitCode ==0 )break;
		if ( JobDataBase[cnt].JobBitCode & SpecialJob_CODE ) {
			wsprintf(szTemp,SpecialName3,JobDataBase[cnt].szName2);
			lstrcpy(szTemp2,"  \r");
			lstrcat(tooltip_.leftText,szTemp);
			lstrcat(tooltip_.rightText,szTemp2);
			tooltip_.infoLineCount++;
			tooltip_.specialItemLine = tooltip_.infoLineCount+1;
			tooltip_.specialNameCount++;
			tooltip_.specialItemLine -= (tooltip_.specialNameCount-1);

		}
		cnt++;
	}
	return FALSE;
}

