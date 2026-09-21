/*----------------------------------------------------------------------------*
*	���ϸ� :  sinItem.cpp
*	�ϴ��� :  ������ ���� 
*	�ۼ��� :  ����������Ʈ 12�� 
*	������ :  �ڻ� 
*-----------------------------------------------------------------------------*/	

#include "app/sinLinkHeader.h"
#include "Language/language.h"

/*----------------------------------------------------------------------------*
*    						���� ���� 	
*-----------------------------------------------------------------------------*/
cITEM cItem;	 

sITEM TempItem;      //��� ����� ������ ����ü ���� 
sITEM MouseItem;	 //���콺�� �Ű��� ������ 

sITEMREQUIRE sRequire; //������ �䱸ġ �÷�  
POINT ItemBoxPosi; //�ڽ� ��ġ 
POINT ItemBoxSize; //�ڽ� ������ 
POINT TextSetPosi; //�ؽ�Ʈ�� ������ ��ǥ 


char	szInfoBuff[5000];		//�������� ������ ����ִ� ���� 
char    szInfoBuff2[5000];		//�������� ���� ��ġ 

int sinShowItemInfoFlag = 0;    //������ ������ �����ش� 

int tWeaponClass = 0;
int AgingGageFlag = 0;
int AgingBarLenght = 0;

DWORD sinItemTime = 0; //������ ����Ⱓ 
/*----------------------------------------------------------------------------*
*	                �������� �������̽� ���ѱ���
*-----------------------------------------------------------------------------*/
int NotSell_Item_CODECnt = 0;
int NotSell_Item_MASKCnt = 0;
int NotSell_Item_KINDCnt = 0;

int NotDrow_Item_CODECnt = 0;
int NotDrow_Item_MASKCnt = 0;
int NotDrow_Item_KINDCnt = 0;

int NotSet_Item_CODECnt = 0;
int NotSet_Item_MASKCnt = 0;
int NotSet_Item_KINDCnt = 0;


DWORD NotSell_Item_CODE[] = {(sinQT1|sin07),(sinQT1|sin08),0 };
DWORD NotSell_Item_MASK[] = {0 };
DWORD NotSell_Item_KIND[] = {ITEM_KIND_QUEST_WEAPON,0 };

DWORD NotDrow_Item_CODE[] = {(sinQT1|sin07),(sinQT1|sin08),0 };
DWORD NotDrow_Item_MASK[] = {0};
DWORD NotDrow_Item_KIND[] = {ITEM_KIND_QUEST_WEAPON,0 };

DWORD NotSet_Item_CODE[] = {(sinQT1|sin07),(sinQT1|sin08),0 };
DWORD NotSet_Item_MASK[] = {0 };
DWORD NotSet_Item_KIND[] = {ITEM_KIND_QUEST_WEAPON,0 };


/*----------------------------------------------------------------------------*
*	                �����۱���ü�� ������ �ʱ�ȭ�Ѵ� 
*-----------------------------------------------------------------------------*/
// Catalogue definitions are owned by ItemCatalog.cpp and the item-type modules.
/*----------------------------------------------------------------------------*
*							클래스 초기, 종료  
*-----------------------------------------------------------------------------*/	
cITEM::cITEM()
{

}

cITEM::~cITEM()
{

}
/*----------------------------------------------------------------------------*
*							    초기화 
*-----------------------------------------------------------------------------*/	
void cITEM::Init()
{
	for(int cnt=0;cnt<MAX_ITEM;cnt++)//�ڵ带 �����Ѵ� 
		sItem[cnt].sItemInfo.CODE = sItem[cnt].CODE;

	MatItemInfoBox = CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 

	MatItemInfoBox_TopLeft		= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxTopLeft.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_TopRight		= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxTopRight.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_TopCenter	= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxTopCenter.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 

	MatItemInfoBox_BottomLeft	= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxBottomLeft.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_BottomRight	= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxBottomRight.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_BottomCenter	= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxBottomCenter.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 

	MatItemInfoBox_Left			= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxLeft.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_Right		= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxRight.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 
	MatItemInfoBox_Center		= CreateTextureMaterial( "Image\\SinImage\\Items\\ItemInfoBox\\BoxCenter.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA ); 

	Load();


	int CheckCount = 0;
	while(1)
	{
		//////////////////////�ȼ����� ������ ���
		if(NotSell_Item_CODE[NotSell_Item_CODECnt]) 
			NotSell_Item_CODECnt++;
		else 
			CheckCount++;

		if(NotSell_Item_MASK[NotSell_Item_MASKCnt])
			NotSell_Item_MASKCnt++;
		else 
			CheckCount++;

		if(NotSell_Item_KIND[NotSell_Item_KINDCnt])
			NotSell_Item_KINDCnt++;
		else 
			CheckCount++;

		//////////////////////���������� �����۸��
		if(NotDrow_Item_CODE[NotDrow_Item_CODECnt]) 
			NotDrow_Item_CODECnt++;
		else 
			CheckCount++;

		if(NotDrow_Item_MASK[NotDrow_Item_MASKCnt])
			NotDrow_Item_MASKCnt++;
		else 
			CheckCount++;

		if(NotDrow_Item_KIND[NotDrow_Item_KINDCnt])
			NotDrow_Item_KINDCnt++;
		else 
			CheckCount++;

		//////////////////////�����Ҽ����� �����۸��
		if(NotSet_Item_CODE[NotSet_Item_CODECnt]) 
			NotSet_Item_CODECnt++;
		else 
			CheckCount++;

		if(NotSet_Item_MASK[NotSet_Item_MASKCnt])
			NotSet_Item_MASKCnt++;
		else 
			CheckCount++;

		if(NotSet_Item_KIND[NotSet_Item_KINDCnt])
			NotSet_Item_KINDCnt++;
		else 
			CheckCount++;

		if(CheckCount >= 9)
			break;

	}
	// pluto ���� ������ ���� ���� �ʱ�ȭ
	memset( g_Manufacture_ItemInfo, 0, sizeof(SManufacture_ResultItemInfo) );
}
/*----------------------------------------------------------------------------*
*						    Bmp파일을 로드한다 
*-----------------------------------------------------------------------------*/	
void cITEM::Load()
{
	AgingBar	= LoadImageSurface("image\\Sinimage\\shopall\\Aging\\Bar.bmp");
	AgingGage	= LoadImageSurface("image\\Sinimage\\shopall\\Aging\\Bar_.bmp");
	AgingBar2	= LoadImageSurface("image\\Sinimage\\shopall\\Aging\\Aging.bmp");
}
/*----------------------------------------------------------------------------*
*						     Release
*-----------------------------------------------------------------------------*/	
void cITEM::Release()
{
	if(AgingBar)
	{
		AgingBar->Release();
		AgingBar = 0;
	}
	if(AgingGage)
	{
		AgingGage->Release();
		AgingGage = 0;
	}
	if(AgingBar2)
	{
		AgingBar2->Release();
		AgingBar2 =0;
	}
}
/*----------------------------------------------------------------------------*
*							     그리기  
*-----------------------------------------------------------------------------*/	
struct ItemTitleLayout
{
	int textX;
	int iconX;
	int textLength;
};

static ItemTitleLayout LayoutItemTitle(HDC hdc, const char *title,
	int boxX, int boxWidth, bool withIcon)
{
	int length = title ? static_cast<int>(strcspn(title, "\r")) : 0;
	while(length > 0 && title[length - 1] == ' ') --length;
	SIZE size = {};
	HFONT oldFont = hdc ? (HFONT)SelectObject(hdc, sinBoldFont) : 0;
	if(!hdc || !GetTextExtentPoint32(hdc, title, length, &size))
		size.cx = length * 8;
	if(oldFont) SelectObject(hdc, oldFont);
	const int groupWidth = size.cx + (withIcon ? 22 : 0);
	const int textX = boxX + (boxWidth - groupWidth) / 2;
	return {textX, textX + size.cx + 4, length};
}

void cITEM::Draw()
{
	int t=0,i =0;
	char TempBuff[64] = {};
	int tSetTextXposi=0;
	int x,y;
	const char *titleEnd = strchr(szInfoBuff, '\r');
	if(titleEnd)
	{
		const std::size_t titleLength = std::min<std::size_t>(
			static_cast<std::size_t>(titleEnd - szInfoBuff), sizeof(TempBuff) - 1);
		memcpy(TempBuff, szInfoBuff, titleLength);
	}
	if(tWeaponClass && sinShowItemInfoFlag) {
		HDC titleDC = 0;
		const bool hasDC = renderDevice.backSurface->GetDC(&titleDC) == S_OK;
		tSetTextXposi = LayoutItemTitle(hasDC ? titleDC : 0, TempBuff,
			ItemBoxPosi.x, ItemBoxSize.x * 16, true).iconX;
		if(hasDC) renderDevice.backSurface->ReleaseDC(titleDC);
	}

	if(MouseItem.Flag && !sinMessageBoxShowFlag)
	{        
		if(!MouseItem.lpItem)
			dsDrawColorBox( RGBA_MAKE(125,125,255,125) ,MouseItem.x ,MouseItem.y,MouseItem.w ,MouseItem.h); 

		x = pCursorPos.x-(MouseItem.w/2);
		y = pCursorPos.y -(MouseItem.h/2);

		dsDrawOffsetArray = dsARRAY_TOP;
		DrawSprite(x , y , MouseItem.lpItem,0,0,MouseItem.w,MouseItem.h);
		if((MouseItem.sItemInfo.CODE & sinITEM_MASK2) == sinPZ1 || (MouseItem.sItemInfo.CODE & sinITEM_MASK2) == sinPZ2)
		{
			if(MouseItem.sItemInfo.PotionCount == 2)
			{
				if(MouseItem.w == 44 )
					DrawSprite(x , y , cInvenTory.lpPuzzlewidth,0,0,44,22);
				if(MouseItem.w == 22 )
					DrawSprite(x , y, cInvenTory.lpPuzzleHeight,0,0,22,44);	
			}
		}

		if(cMyShop.OpenFlag)
			dsDrawColorBox( RGBA_MAKE(0,0,128,125) ,x ,y,MouseItem.w ,MouseItem.h); 
	}

	if(sinShowItemInfoFlag)
	{ 
		if(sinShowItemInfoFlag == 1)dsDrawOffsetArray = dsARRAY_TOP;
		else dsDrawOffsetArray = dsARRAY_BOTTOM;
		for(i = 0; i < ItemBoxSize.x ; i++)
		{
			for(int j = 0; j< ItemBoxSize.y ; j++)
			{
				if(i == 0 && j == 0 ) //������� 
					dsDrawTexImage( MatItemInfoBox_TopLeft , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(j == 0 && i !=0 && i+1 < ItemBoxSize.x ) //���
					dsDrawTexImage( MatItemInfoBox_TopCenter , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(j == 0 && i+1 == ItemBoxSize.x) //�������
					dsDrawTexImage( MatItemInfoBox_TopRight , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(i == 0 && j != 0 && j+1 != ItemBoxSize.y) //���� �ٰŸ� 
					dsDrawTexImage( MatItemInfoBox_Left , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(i != 0 && j != 0 && i+1 !=ItemBoxSize.x && j+1 !=ItemBoxSize.y) //��� �丷
					dsDrawTexImage( MatItemInfoBox_Center , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(i+1 == ItemBoxSize.x && j != 0 && j+1 != ItemBoxSize.y) //���� �ٰŸ� 
					dsDrawTexImage( MatItemInfoBox_Right , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );				
				if(i == 0 && j+1 == ItemBoxSize.y) //�عٴ� ����
					dsDrawTexImage( MatItemInfoBox_BottomLeft , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(i != 0 && j+1 == ItemBoxSize.y && i+1 !=ItemBoxSize.x)//�عٴ� ���
					dsDrawTexImage( MatItemInfoBox_BottomCenter , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
				if(j+1 == ItemBoxSize.y && i+1 ==ItemBoxSize.x)//�عٴ� ������ 
					dsDrawTexImage( MatItemInfoBox_BottomRight , ItemBoxPosi.x+(i*16) , ItemBoxPosi.y+(j*16), 16, 16 , 255 );
			}
		}

		//�ڽ� ũ�� �׽�Ʈ
		//dsDrawTexImage( MatItemInfoBox_TopCenter , ItemBoxPosi.x , ItemBoxPosi.y, 158, 100 , 255 ); 
 
		if(tWeaponClass == 1)
			DrawSprite(tSetTextXposi , ItemBoxPosi.y+13 , cInvenTory.lpShowWeaponClass[0] ,0,0,18,16);

		if(tWeaponClass == 2)
			DrawSprite(tSetTextXposi , ItemBoxPosi.y+13  , cInvenTory.lpShowWeaponClass[1] ,0,0,18,16);

		if(tWeaponClass == 3)
			DrawSprite(tSetTextXposi , ItemBoxPosi.y+13 , cInvenTory.lpShowWeaponClass[2] ,0,0,18,16);

		if(tWeaponClass == 4)
			DrawSprite(tSetTextXposi , ItemBoxPosi.y+13  , cInvenTory.lpShowWeaponClass[3] ,0,0,18,16);

		if(AgingGageFlag)
		{
			if(AgingGageFlag == 1)
				DrawSprite(ItemBoxPosi.x+14 , ItemBoxPosi.y+30  , AgingBar ,0,0,130,19);
			if(AgingGageFlag ==2)
				DrawSprite(ItemBoxPosi.x+14+53 , ItemBoxPosi.y+30  , AgingBar2 ,0,0,23,19);
			if(AgingBarLenght)
				DrawSprite(ItemBoxPosi.x+16 , ItemBoxPosi.y+37  , AgingGage ,0,0,AgingBarLenght,4);
		}
	}
}
/*----------------------------------------------------------------------------*
*							     메인  
*-----------------------------------------------------------------------------*/	
void cITEM::Main()
{
	
	sinShowItemInfoFlag = 0; //������ ������ġ�ΰ����� �ʱ�ȭ���ش�  
	if(MouseItem.Flag)   //�������� ��ġ ����
	{
		if(!sinMessageBoxShowFlag)
		{
			MouseItem.x = pCursorPos.x-(MouseItem.w/2);
			MouseItem.y = pCursorPos.y -(MouseItem.h/2);
		}
	
	}
	if(cMyShop.OpenFlag)
	{
		if(MyShopMouseItem.Flag)
		{
			MyShopMouseItem.x = pCursorPos.x-(MyShopMouseItem.w/2);
			MyShopMouseItem.y = pCursorPos.y -(MyShopMouseItem.h/2);
		}
	}
	///////������ ���̺� ������ �����Ѵ� 10�ʿ� �ѹ� üũ 
	CheckItemTable();

}

void cITEM::GetMousePos(int *MouseX , int *MouseY)
{
	if(MouseItem.Flag){    //�������� ��ġ ���� 
		if(!sinMessageBoxShowFlag){
			*MouseX = pCursorPos.x-(MouseItem.w/2);
			*MouseY = pCursorPos.y -(MouseItem.h/2);
		}
	}
	if(cMyShop.OpenFlag){
		if(MyShopMouseItem.Flag){
			*MouseX = pCursorPos.x-(MyShopMouseItem.w/2);
			*MouseY = pCursorPos.y -(MyShopMouseItem.h/2);
		}
	}
	///////������ ���̺� ������ �����Ѵ� 10�ʿ� �ѹ� üũ 
}
/*----------------------------------------------------------------------------*
*							     종료 
*-----------------------------------------------------------------------------*/	
void cITEM::Close()
{

}
/*----------------------------------------------------------------------------*
*							   LButtonDown
*-----------------------------------------------------------------------------*/	
void cITEM::LButtonDown(int x , int y)
{
/*
	if(MouseItem.Flag){    //�������� ��ġ ���� 
		CursorClass = 0; //���콺 Ŀ���� ���ش� 
	}
	else{
		CursorClass = 1;

	}
*/
}
/*----------------------------------------------------------------------------*
*							   LButtonUp
*-----------------------------------------------------------------------------*/	
void cITEM::LButtonUp(int x , int y)
{

}
/*----------------------------------------------------------------------------*
*							   RButtonDown
*-----------------------------------------------------------------------------*/	
void cITEM::RButtonDown(int x , int y)
{
	if(!MouseItem.Flag)
		CursorClass = 1; //Default Ŀ���� �����Ѵ� 
}
/*----------------------------------------------------------------------------*
*							   RButtonUp
*-----------------------------------------------------------------------------*/	
void cITEM::RButtonUp(int x , int y)
{

}
/*----------------------------------------------------------------------------*
*							    KeyDown
*-----------------------------------------------------------------------------*/	
void cITEM::KeyDown()
{

}

int sinLineCount = 0;
int RedLine[10] = {0,0,0,0,0,0,0,0,0,0};
int SpecialItemLine = 0;
int CountSpecialName = 0;  //Ưȭ�� ���� ĳ���Ϳ� �ش�ɶ� ����Ѵ� 
int   ItemInfoCol=0; //�������� �ټ�
int UniFlag = 0; //����ũ �������� üũ�Ѵ� 
DWORD sinItemKindFlag = 0; //�������� ������ üũ�Ѵ�
sITEMINFO sInfo;
sITEMPRICE sinItemPrice;


int RequireLine[10] = {0,0,0,0,0,0,0,0,0};
int MixItemLine[10] = {0,0,0,0,0,0,0,0,0,0};
int AgingItemLine[10]={0,0,0,0,0,0,0,0,0,0};
int AgingLevel4 = 0;
int QuestItemLine = 0;
int MyShopItemPriceLine = 0;
//�������� ������ �����ش� 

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
	tWeaponClass = 0;
	AgingGageFlag = 0;
	AgingBarLenght = 0;
	AgingLevel4 = 0;
	QuestItemLine = 0;

	int AgingCnt = 0;

	UniFlag = 0; //����ũ �������� üũ�Ѵ� 
	sinItemKindFlag = 0;


	ItemInfoCol=0; //�������� �ټ�
	SpecialItemLine = 0; //Ưȭ ������ ���ν��� �� �ʱ�ȭ 

	if(pItem->Class == ITEM_CLASS_WEAPON_ONE )
		tWeaponClass = 1;

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO )
		tWeaponClass = 2;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA1 )
		tWeaponClass = 3;
	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinDA2 ) //�κ� 
		tWeaponClass = 4;

	if((pItem->sItemInfo.CODE & sinITEM_MASK2) == sinOM1 ) //���� 
		tWeaponClass = 4;

	
	for(int t=0;t<10;t++){ //�ʱ�ȭ 
		RedLine[t] = 0;
		RequireLine[t] = 0;
	}
	for ( int t = 0; t <10; t++ )
	{
		MixItemLine[t] = 0;
		AgingItemLine[t] = 0;

	}

	
	sRequire.rDexterity = 0;  //�䱸ġ �÷� �ʱ�ȭ 
	sRequire.rHealth    = 0;
	sRequire.rLevel     = 0;
	sRequire.rSpirit    = 0;
	sRequire.rStrength  = 0;
	sRequire.rTalent    = 0;

	memset(&szTemp,0,sizeof(szTemp));
	memset(&szTemp2,0,sizeof(szTemp2));
	memset(&szInfoBuff,0,sizeof(szInfoBuff));
	memset(&szInfoBuff2,0,sizeof(szInfoBuff2));

	if(pItem->Class == ITEM_CLASS_WEAPON_TWO && pItem->ItemPosition){ //���ڵ� ���� �ϰ�� 
		memcpy(&sInfo,&cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo,sizeof(sITEMINFO));

	}
	else
		memcpy(&sInfo,&pItem->sItemInfo,sizeof(sITEMINFO));

	
	#ifdef	_LANGUAGE_CHINESE //�ؿ� //�߱� 100�� ������ ǥ�� ����
	{
		if( sInfo.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[0]);
		}

		if( sInfo.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(sInfo.ItemName, ha100LVQuestItemName[1]);
		}

		if( sInfo.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(sInfo.ItemName, ha100LVQuestItemName[2]);
		}

		if( sInfo.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(sInfo.ItemName, ha100LVQuestItemName[7]);
		}

		if( sInfo.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[3]);
		}

		if( sInfo.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(sInfo.ItemName, ha100LVQuestItemName[4]);
		}
	
		if( sInfo.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(sInfo.ItemName, ha100LVQuestItemName[5]);
		}

		if( sInfo.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(sInfo.ItemName, ha100LVQuestItemName[6]);
		}

	}
	#endif
	#ifdef	_LANGUAGE_ENGLISH //�ؿ� //���� 100�� ������ ǥ�� ����
	{
		if( sInfo.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[0]);
		}

		if( sInfo.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(sInfo.ItemName, ha100LVQuestItemName[1]);
		}

		if( sInfo.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(sInfo.ItemName, ha100LVQuestItemName[2]);
		}

		if( sInfo.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(sInfo.ItemName, ha100LVQuestItemName[7]);
		}

		if( sInfo.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[3]);
		}

		if( sInfo.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(sInfo.ItemName,ha100LVQuestItemName[4]);
		}
	
		if( sInfo.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(sInfo.ItemName, ha100LVQuestItemName[5]);
		}

		if( sInfo.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(sInfo.ItemName, ha100LVQuestItemName[6]);
		}

		//DRZ_EDIT Add new class Quest Weapon here.

	}
	#endif
	#ifdef	_LANGUAGE_VEITNAM //�ؿ� //��Ʈ�� 100�� ������ ǥ�� ����
	{
		if( sInfo.CODE == (sinWA1|sin20) )
		{//Minotaur Axe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[0]);
		}

		if( sInfo.CODE == (sinWC1|sin20) )
		{//Extreme Talon
			strcpy(sInfo.ItemName, ha100LVQuestItemName[1]);
		}

		if( sInfo.CODE == (sinWH1|sin21) )
		{//Dragon Bone Hammer
			strcpy(sInfo.ItemName, ha100LVQuestItemName[2]);
		}

		if( sInfo.CODE == (sinWM1|sin21) )
		{//Gothic Staff
			strcpy(sInfo.ItemName, ha100LVQuestItemName[7]);
		}

		if( sInfo.CODE == (sinWP1|sin21) )
		{//Hellfire Scythe
			strcpy(sInfo.ItemName, ha100LVQuestItemName[3]);
		}

		if( sInfo.CODE == (sinWS1|sin22) )
		{//Revenge Bow
			strcpy(sInfo.ItemName, ha100LVQuestItemName[4]);
		}
	
		if( sInfo.CODE == (sinWS2|sin23) )
		{//Immortal Sword
			strcpy(sInfo.ItemName, ha100LVQuestItemName[5]);
		}

		if( sInfo.CODE == (sinWT1|sin21) )
		{//Salamander Javelin
			strcpy(sInfo.ItemName, ha100LVQuestItemName[6]);
		}

	}
	#endif

	if(sInfo.UniqueItem)
		UniFlag = 1; //����ũ ������ �÷� 
	if(sInfo.ItemKindCode)
		sinItemKindFlag = sInfo.ItemKindCode;

	//��� ������
	if(sInfo.CODE == (sinQT1|sin06)){
		sinItemKindFlag = 100;
	}


	//������ �̸�
	if(tWeaponClass) 
		wsprintf(szInfoBuff,"%s%s\r",sInfo.ItemName,"  "); //�׸��� �� ���� 
	else
		wsprintf(szInfoBuff,"%s\r",sInfo.ItemName);
	
	//���ָӴ��ϰ��
	if((sInfo.CODE & sinITEM_MASK2) == sinPZ1 || (sInfo.CODE & sinITEM_MASK2) == sinPZ2){
		if(sInfo.PotionCount <= 1){
			wsprintf(szInfoBuff,"%s\r",sinLuckyBox);

		}
	}


	lstrcpy(szInfoBuff2,"\r"); //��ĭ �ǳʶ� 
	ItemInfoCol++;
	
	//����¡ �������� ��� ������ ������ �ǳʶ� 
	if(sInfo.ItemKindCode == ITEM_KIND_AGING ){
		if(sInfo.ItemAgingCount[1]) AgingGageFlag = 1;
		else AgingGageFlag = 2;
		
		lstrcat(szInfoBuff,"\r\r");
		lstrcat(szInfoBuff2,"\r\r"); //��ĭ  �ǳʶ� 
		ItemInfoCol++;
		ItemInfoCol++;
		if(sInfo.ItemAgingCount[0]){
			AgingBarLenght = (int)((float)((float)125*(((float)sInfo.ItemAgingCount[0]/(float)sInfo.ItemAgingCount[1]))));


		}
		AgingLevel4 = sInfo.ItemAgingNum[0];

	}
	if(sInfo.ItemKindCode == ITEM_KIND_QUEST_WEAPON && sInfo.ItemAgingNum[0] < 4 &&
		(sInfo.CODE & sinITEM_MASK2) != sinOR2){     
		lstrcat(szInfoBuff,"\r");  
		lstrcat(szInfoBuff2,"\r"); //��ĭ
		ItemInfoCol++;

		wsprintf(szTemp,"%s:%d/%d  \r",QuestMonsterName[sInfo.ItemAgingNum[1]],sInfo.ItemAgingCount[1]-sInfo.ItemAgingCount[0],sInfo.ItemAgingCount[1]); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		QuestItemLine =  ItemInfoCol;

		lstrcat(szInfoBuff,"\r");
		lstrcat(szInfoBuff2,"\r"); //��ĭ
		ItemInfoCol++;


	}

	/////////////��ȯ ������ 
	
	if(pItem->CODE == (sinEC1|sin01)){ //�ʺ������� ���� 
		lstrcpy(szTemp,TownName[0]); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(pItem->CODE == (sinEC1|sin02)){ //�ʺ������� ���� 
		lstrcpy(szTemp,TownName[1]); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(pItem->CODE == (sinEC1|sin04)){ //���ο������
		lstrcpy(szTemp,TownName[2]); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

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
		lstrcat(szInfoBuff,szTemp);
        lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		for(cnt = 0; cnt <10; cnt++){
			if(!MixItemLine[cnt]){
				MixItemLine[cnt] = ItemInfoCol;
				break;
			}
		}
	}

	//��ũ�ھ� �̸����� ĳ���� �̸��� ���� 
	int len = lstrlen(pItem->sItemInfo.ItemName);   
	char szLinkName[24];
	if(pItem->CODE == (sinEC1|sin05)){ //��ũ�ھ�
		lstrcpy(szTemp,LinkCoreName); 
		lstrcat(szInfoBuff,szTemp);
        lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if(pItem->sItemInfo.ItemName[len+1] != NULL){ 
			//�������� ��ĭ�ǳʶ�
			lstrcat(szInfoBuff,"\r");
			lstrcat(szInfoBuff2,"\r"); //��ĭ  �ǳʶ� 
			ItemInfoCol++;

			lstrcpy(szLinkName,&pItem->sItemInfo.ItemName[len+1]);
			lstrcpy(szTemp,szLinkName);
			lstrcat(szInfoBuff,DesLinkCore); //���: �̶�� �ٿ��ش�
			lstrcat(szInfoBuff,szTemp);
            lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
			lstrcat(szInfoBuff,szTemp2); //�̸��ڿ� \r�� �����Ƿ� �ϳ��ٿ��ش�
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;

			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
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
	
	if(sInfo.Damage[0] || sInfo.Damage[1]){ //���ݷ�  ����ġ 
		lstrcpy(szTemp,sinAbilityName[0]); 
		wsprintf(szTemp2,"%d-%d\r",sInfo.Damage[0],sInfo.Damage[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_DAMAGE_MIN)!=0 || 
			(sInfo.ItemKindMask & SIN_ADD_DAMAGE_MAX)!=0 ){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}

			}
		}
		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWC1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWH1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWP1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS2 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWT1 )

				AgingItemLine[AgingCnt++] = ItemInfoCol;

		}
		
	}

	if(sInfo.Attack_Speed){  
		lstrcpy(szTemp,sinAbilityName[1]);
		if(CheckQuestItemDownFlag && sInfo.ItemKindCode == ITEM_KIND_QUEST_WEAPON){
			wsprintf(szTemp2,"%d\r",sInfo.Attack_Speed-2);
			RedLine[9] = ItemInfoCol+1;
		}
		else{
			wsprintf(szTemp2,"%d\r",sInfo.Attack_Speed);
		}
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_ATTACK_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}

			}
		}

	}

	if(sInfo.Shooting_Range){ 
		lstrcpy(szTemp,sinAbilityName[2]);
		wsprintf(szTemp2,"%d\r",sInfo.Shooting_Range);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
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
	if(sInfo.Critical_Hit){
		lstrcpy(szTemp,sinAbilityName[3]);
		wsprintf(szTemp2,"%d%s\r",sInfo.Critical_Hit,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_CRITICAL)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if(	(sInfo.CODE & sinITEM_MASK2)==sinWC1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWP1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWT1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS2 )
				AgingItemLine[AgingCnt++] = ItemInfoCol;

		}				
	}

	//��� ���� 
	if(sInfo.Defence){
		lstrcpy(szTemp,sinAbilityName[4]);
		wsprintf(szTemp2,"%d\r",sInfo.Defence);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_DEFENCE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if(	(sInfo.CODE & sinITEM_MASK2)==sinOM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA2 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(sInfo.CODE & sinITEM_MASK2)==sinDG1 || // ����� - ����¡ ������ �߰�(�尩)
				(sInfo.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				AgingItemLine[AgingCnt++] = ItemInfoCol;
			}

		}				

	}

	if(sInfo.Attack_Rating){
		lstrcpy(szTemp,sinAbilityName[5]);
		wsprintf(szTemp2,"%d\r",sInfo.Attack_Rating);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_ATTACK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWC1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWH1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWP1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS2 ||
				(sInfo.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				AgingItemLine[AgingCnt++] = ItemInfoCol;
			}
		}		
	}

	if(sInfo.fAbsorb){  
		//sinAbsorb = (int)(sInfo.fAbsorb*10.001f);
		sinAbsorb = (int)(GetItemAbsorb(&sInfo)*10.001f);
		sinRightSpot =  sinAbsorb %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[6]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_ABSORB)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}

		}
		if(sInfo.ItemAgingNum[0]){
			if(	(sInfo.CODE & sinITEM_MASK2)==sinOM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA2 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(sInfo.CODE & sinITEM_MASK2)==sinDG1 ){  // ����� - ����¡ ������ �߰�(�尩)
				AgingItemLine[AgingCnt++] = ItemInfoCol;
			}
		}				
	}

	if(sInfo.fBlock_Rating){
		BlockRate = (int)(sInfo.fBlock_Rating);
		lstrcpy(szTemp,sinAbilityName[7]);
		wsprintf(szTemp2,"%d%s\r",BlockRate,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	
		if((sInfo.ItemKindMask & SIN_ADD_BLOCK_RATE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}

			}
		}

		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if(	(sInfo.CODE & sinITEM_MASK2)==sinDS1)
				AgingItemLine[AgingCnt++] = ItemInfoCol;

		}				


	}

	//�̵� ���� 
	if(sInfo.fSpeed){
		sinSpeed  = (int)(sInfo.fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[8]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_MOVE_SPEED)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}

		}

	}

	if(sInfo.Durability[0] || sInfo.Durability[1]){ //������ ����ġ 
		lstrcpy(szTemp,sinAbilityName[9]); 		
		wsprintf(szTemp2,"%d/%d\r",sInfo.Durability[0],sInfo.Durability[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWH1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinOM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDA2 ||
				(sInfo.CODE & sinITEM_MASK2)==sinDB1 || // ����� - ����¡ ������ �߰�(����)
				(sInfo.CODE & sinITEM_MASK2)==sinDG1 || // ����� - ����¡ ������ �߰�(�尩)
				(sInfo.CODE & sinITEM_MASK2)==sinOA2 ){ // ����� - ����¡ ������ �߰�(�ϸ�)
				AgingItemLine[AgingCnt++] = ItemInfoCol;
			}

		}

	}

	//ȸ���� 
	if(sInfo.Mana[0] || sInfo.Mana[1]){
		lstrcpy(szTemp,sinAbilityName[10]);
		wsprintf(szTemp2,"%d-%d\r",sInfo.Mana[0],sInfo.Mana[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.Life[0] || sInfo.Life[1]){
		lstrcpy(szTemp,sinAbilityName[11]);
		wsprintf(szTemp2,"%d-%d\r",sInfo.Life[0],sInfo.Life[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.Stamina[0] || sInfo.Stamina[1]){
		lstrcpy(szTemp,sinAbilityName[12]);
		wsprintf(szTemp2,"%d-%d\r",sInfo.Stamina[0],sInfo.Stamina[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	//���׷� 
	if(sInfo.Resistance[0]){
		lstrcpy(szTemp,sinAbilityName[13]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[0]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_BIO)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
	}
	if(sInfo.Resistance[1]){
		lstrcpy(szTemp,sinAbilityName[14]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.Resistance[2]){
		lstrcpy(szTemp,sinAbilityName[15]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[2]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_FIRE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}

		}

	}

	if(sInfo.Resistance[3]){
		lstrcpy(szTemp,sinAbilityName[16]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[3]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_ICE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
	}
	if(sInfo.Resistance[4]){
		lstrcpy(szTemp,sinAbilityName[17]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[4]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_LIGHTNING)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
	}
	if(sInfo.Resistance[5]){
		lstrcpy(szTemp,sinAbilityName[18]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[5]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_POISON)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
	}
	if(sInfo.Resistance[6]){ 
		lstrcpy(szTemp,sinAbilityName[19]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[6]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.Resistance[7]){
		lstrcpy(szTemp,sinAbilityName[20]);
		wsprintf(szTemp2,"%d\r",sInfo.Resistance[7]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.fLife_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(sInfo.fLife_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[21]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_LIFEREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

	}

	if(sInfo.fMana_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(sInfo.fMana_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[22]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		if((sInfo.ItemKindMask & SIN_ADD_MANAREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

	}

	if(sInfo.fStamina_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinRegen = (int)(sInfo.fStamina_Regen*10.001f);
		sinRightSpot =  sinRegen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinRegen - sinRightSpot)/10;
		lstrcpy(szTemp,sinAbilityName[23]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_STAMINAREGEN)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

	}
	int AddState;
	if(sInfo.fIncrease_Life){
		AddState = (int)sInfo.fIncrease_Life;
		lstrcpy(szTemp,sinAbilityName[24]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_LIFE)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}
	}
	if(sInfo.fIncrease_Mana){
		AddState = (int)sInfo.fIncrease_Mana;
		lstrcpy(szTemp,sinAbilityName[25]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_MANA)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

		//����¡ ���� 
		if(sInfo.ItemAgingNum[0]){
			if((sInfo.CODE & sinITEM_MASK2)==sinWM1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWS1 ||
				(sInfo.CODE & sinITEM_MASK2)==sinWT1){
				AgingItemLine[AgingCnt++] = ItemInfoCol;
			}

		}

	}
	if(sInfo.fIncrease_Stamina){
		AddState = (int)sInfo.fIncrease_Stamina;
		lstrcpy(szTemp,sinAbilityName[26]); 		
		wsprintf(szTemp2,"%d\r",AddState);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		if((sInfo.ItemKindMask & SIN_ADD_STAMINA)!=0){
			for(cnt = 0; cnt <10; cnt++){
				if(!MixItemLine[cnt]){
					MixItemLine[cnt] = ItemInfoCol;
					break;
				}
			}
		}

	}
	if(sInfo.Potion_Space){
		lstrcpy(szTemp,sinAbilityName[27]); 		
		wsprintf(szTemp2,"%d\r",sInfo.Potion_Space);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	//�䱸ġ 
	int i = 0;
	if(sInfo.Level){  
		lstrcpy(szTemp,sinAbilityName[28]);
		if((sInfo.CODE & sinITEM_MASK2) == sinFO1){
			lstrcat(szInfoBuff,"\r");
			lstrcat(szInfoBuff2,"\r"); //��ĭ  �ǳʶ� 
			ItemInfoCol++;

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
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;
			RequireLine[0] = ItemInfoCol;
			if(sinChar->Level < ForceOrbUseLevel[i][0] ||
				sinChar->Level > ForceOrbUseLevel[i][1]){
				sRequire.rLevel = 1;
				RedLine[0]=ItemInfoCol;
			}

		}
		else{
			wsprintf(szTemp2,"%d\r",sInfo.Level);
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;
			RequireLine[0] = ItemInfoCol;
			if(sInfo.Level >sinChar->Level){
				sRequire.rLevel = 1;
				RedLine[0]=ItemInfoCol;
			}
		}
	}

	//��������
	if((sInfo.CODE & sinITEM_MASK2) == sinFO1){      
		for( i = 0; i < 12 ; i++){ // ����� : ��� ���� �߰��� ���� ���� 12�� ����
			if((pItem->CODE&sinITEM_MASK3)== SheltomCode2[i]){
				lstrcpy(szTemp,sinAddDamageItem); 		
				wsprintf(szTemp2,"%d\r",ForceOrbDamage[i]);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
				// ����� : ��� ���� �߰�
				if(i>5 && i<10){ // ����� : ��� ���� �߰�(��Ű, �����, �췹����, �̶��� ������ ��� ���ݷ� ���� 10%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",10,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}
				else if(i==10){ // ����� : ��� ���� �߰�(���丣�� ������ ��� ���ݷ� ���� 15%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",15,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}
				else if(i==11){ // ����� : ��� ���� �߰�(�̴ϱ׸� ������ ��� ���ݷ� ���� 20%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",20,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",ForceOrbUseTime[i],SecName);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
				break;
			}
			else if((pItem->CODE&sinITEM_MASK3)== MagicSheltomCode[i]) // ����� - ���� ���� �߰�
			{
				lstrcpy(szTemp,sinAddDamageItem); 		
				wsprintf(szTemp2,"%d\r",MagicForceOrbDamage[i]);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				// ����� - ���� ���� �߰�
				if(i>5 && i<10){ // ����� - ���� ���� �߰�(��Ű, �����, �췹����, �̶��� ������ ��� ���ݷ� ���� 10%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",10,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}
				else if(i==10){ // ����� - ���� ���� �߰�(���丣�� ������ ��� ���ݷ� ���� 15%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",15,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}
				else if(i==11){ // ����� - ���� ���� �߰�(�̴ϱ׸� ������ ��� ���ݷ� ���� 20%�� �� �ٿ��ش�) 
					lstrcpy(szTemp,AddPercentDamage3);
					wsprintf(szTemp2,"%d%s\r",20,"%");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
				}

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",MagicForceOrbUseTime[i],SecName);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
				break;	
			}
			else if((pItem->CODE&sinITEM_MASK3)== BillingMagicSheltomCode[i]) // ����� - ��� ���� ���� �߰�
			{
				// ����� - ��� ���� ���� �߰�(���ݷ� ���� 15%�� �� �ٿ��ش�) 
				lstrcpy(szTemp,AddPercentDamage3);
				wsprintf(szTemp2,"%d%s\r",15,"%");
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				lstrcpy(szTemp,sinContinueTimeItem); 		
				wsprintf(szTemp2,"%d%s\r",BillingMagicForceOrbUseTime[i],SecName);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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

		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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

		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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

		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
		
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;	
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
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;	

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
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;	
	}
	//�����̾� ����ȭ ������
	if((sInfo.CODE & sinITEM_MASK2) == sinBI1 ){	
		for(int i=0;i<7;i++){ 
			if(pItem->CODE==dwPremiumItemCode[i]){
				lstrcpy(szTemp,PremiumItemDoc[i][0]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				lstrcpy(szTemp,PremiumItemDoc[i][1]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
				break;
			}
		}
	}
	//haGoon �籸�� ������
	if((sInfo.CODE & sinITEM_MASK2) == sinSE1){
		for(int i=0;i<MAX_SEEL_COUNT;i++){  // ����� - ���̿��� �� �߰� (3���� -> 4����) ������ ���� ���
			if(pItem->CODE==sReconItem[i].dwCODE){
				lstrcpy(szTemp,sinAbilityName[28]); 		
				wsprintf(szTemp2,"%d-%d\r",sReconItem[i].iLevel[0],sReconItem[i].iLevel[1]);
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;
			}
		}
	}

	//haGoon ������ ������ 
	if((sInfo.CODE & sinITEM_MASK2) == sinBC1){
		for( i = 0; i < 16 ; i++){ 
			if((pItem->CODE&sinITEM_MASK3)== dwCastlItemCODE[i]){
				//������ ����
				if(i==5 || i==6 || i==7){
					lstrcpy(szTemp,CastlItemInfo[5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					lstrcpy(szTemp,CastlItemInfo2[5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
		
					wsprintf(szTemp,AttributeTower[3],60);
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					lstrcpy(szTemp,AttributeTower[i-5]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
					RedLine[1]=ItemInfoCol;
					
					break;
				}
				else if(i > 7){
					lstrcpy(szTemp,CastlItemInfo[6]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					lstrcpy(szTemp,CastlItemInfo2[6]);
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					wsprintf(szTemp,AttributeTower[3],60);
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					lstrcpy(szTemp,CharClassTarget[i-8]);
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;
					RedLine[1]=ItemInfoCol;

					break;
				}
				else{
					lstrcpy(szTemp,CastlItemInfo[i]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					lstrcpy(szTemp,CastlItemInfo2[i]); 		
					wsprintf(szTemp2,"\r");
					lstrcat(szInfoBuff,szTemp);
					lstrcat(szInfoBuff2,szTemp2);
					ItemInfoCol++;

					if(i<3){
						 		
						wsprintf(szTemp,AttributeTower[3],30);
						wsprintf(szTemp2,"\r");
						lstrcat(szInfoBuff,szTemp);
						lstrcat(szInfoBuff2,szTemp2);
						ItemInfoCol++;
					}
					break;
				}
			}
		}

	}

	// ����� - �ν��� ������(�����, ���, �ٷ�)
	if((sInfo.CODE & sinITEM_MASK2) == sinBC1)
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
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				lstrcpy(szTemp,BoosterItemInfo2[m]); 		
				wsprintf(szTemp2,"\r");
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				if(i==0 || i==3 || i==6) n=0; // 1�ð�
				if(i==1 || i==4 || i==7) n=1; // 3�ð�
				if(i==2 || i==5 || i==8) n=2; // 1��
				wsprintf(szTemp,AttributeTower[3],BoosterItem_UseTime[n]);
				wsprintf(szTemp2,"\r");
				lstrcat(szInfoBuff,szTemp);
				lstrcat(szInfoBuff2,szTemp2);
				ItemInfoCol++;

				break;
			}	

		}

	}

	if(sInfo.Strength){
		lstrcpy(szTemp,sinAbilityName[29]);
		wsprintf(szTemp2,"%d\r",sInfo.Strength);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RequireLine[1] = ItemInfoCol;
		if(sInfo.Strength >sinChar->Strength){
			sRequire.rStrength = 1;
			RedLine[1]=ItemInfoCol;

		}

	}

	if(sInfo.Spirit && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		lstrcpy(szTemp,sinAbilityName[30]);
		wsprintf(szTemp2,"%d\r",sInfo.Spirit);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RequireLine[2] = ItemInfoCol;
		if(sInfo.Spirit > sinChar->Spirit){
			sRequire.rSpirit = 1;
			RedLine[2]=ItemInfoCol;
			
		}

	}
	
	if(sInfo.Talent){
		lstrcpy(szTemp,sinAbilityName[31]);
		wsprintf(szTemp2,"%d\r",sInfo.Talent);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RequireLine[3] = ItemInfoCol;
		if(sInfo.Talent > sinChar->Talent ){
			sRequire.rTalent = 1;
			RedLine[3]=ItemInfoCol;

		}
	}

	if(sInfo.Dexterity){
		lstrcpy(szTemp,sinAbilityName[32]);
		wsprintf(szTemp2,"%d\r",sInfo.Dexterity);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RequireLine[4] = ItemInfoCol;
		if(sInfo.Dexterity > sinChar->Dexterity){
			sRequire.rDexterity =1;
			RedLine[4]=ItemInfoCol;

		}

	}
	if(sInfo.Health){
		lstrcpy(szTemp,sinAbilityName[33]);
		wsprintf(szTemp2,"%d\r",sInfo.Health);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RequireLine[5] = ItemInfoCol;
		if(sInfo.Health > sinChar->Health){
			sRequire.rHealth = 1;
			RedLine[5]=ItemInfoCol;
		}

	}

	ShowItemInfo2(pItem , Flag , Index);
	return TRUE;
}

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

	sRequire.rDexterity = 0;  //�䱸ġ �÷� �ʱ�ȭ 
	sRequire.rHealth    = 0;
	sRequire.rLevel     = 0;
	sRequire.rSpirit    = 0;
	sRequire.rStrength  = 0;
	sRequire.rTalent    = 0;
	
	memset(&szTemp,0,sizeof(szTemp));
	memset(&szTemp2,0,sizeof(szTemp2));

	
	//////////////////////////Ưȭ ������ 
	if(sInfo.JobCodeMask && (sInfo.CODE & sinITEM_MASK2) != sinFO1){ //ĳ���� Ưȭ �������̸�  
		SearchSpecialItemJob(sInfo.JobCodeMask); //��밡�� ĳ���� Name�� �˾ƿ´� (���� �񱳰� �߾ȵ�)
		
	}

	if(sInfo.JobItem.Add_Attack_Speed){ 
		lstrcpy(szTemp,sinSpecialName[0]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Attack_Speed);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Critical_Hit){ 
		lstrcpy(szTemp,sinSpecialName[1]);
		wsprintf(szTemp2,"%d%s\r",sInfo.JobItem.Add_Critical_Hit,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Defence){ 
		lstrcpy(szTemp,sinSpecialName[2]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Defence);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_fAbsorb){ 
		sinAbsorb = (int)(sInfo.JobItem.Add_fAbsorb*10.001f);
		sinRightSpot =  sinAbsorb %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinAbsorb - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[3]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_fBlock_Rating ){ 
		BlockRate = (int)(sInfo.JobItem.Add_fBlock_Rating);
		lstrcpy(szTemp,sinSpecialName[4]);
		wsprintf(szTemp2,"%d%s\r",BlockRate,"%");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	
	if(sInfo.JobItem.Add_fMagic_Mastery){ 
		sinMagic_Mastery = (int)(sInfo.JobItem.Add_fMagic_Mastery);
		lstrcpy(szTemp,sinSpecialName[5]);
		wsprintf(szTemp2,"%d\r",sinMagic_Mastery);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Add_fSpeed){ 
		sinSpeed  = (int)(sInfo.JobItem.Add_fSpeed *10.001f);
		sinRightSpot =  sinSpeed %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinSpeed - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[6]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot,sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Add_Resistance[0]){
		lstrcpy(szTemp,sinSpecialName[7]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[0]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}
	if(sInfo.JobItem.Add_Resistance[1]){
		lstrcpy(szTemp,sinSpecialName[8]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}

	if(sInfo.JobItem.Add_Resistance[2]){
		lstrcpy(szTemp,sinSpecialName[9]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[2]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Resistance[3]){
		lstrcpy(szTemp,sinSpecialName[10]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[3]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Resistance[4]){
		lstrcpy(szTemp,sinSpecialName[11]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[4]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Resistance[5]){
		lstrcpy(szTemp,sinSpecialName[12]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[5]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Resistance[6]){
		lstrcpy(szTemp,sinSpecialName[13]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[6]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Add_Resistance[7]){
		lstrcpy(szTemp,sinSpecialName[14]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Resistance[7]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Damage[1]){
		lstrcpy(szTemp,sinSpecialName[15]);
		wsprintf(szTemp2,"LV/%d\r",sInfo.JobItem.Lev_Damage[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Lev_Attack_Rating){
		lstrcpy(szTemp,sinSpecialName[16]);
		wsprintf(szTemp2,"LV/%d\r",sInfo.JobItem.Lev_Attack_Rating);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Add_Shooting_Range){
		lstrcpy(szTemp,sinSpecialName[17]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Add_Shooting_Range);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Lev_Attack_Resistance[0]){
		lstrcpy(szTemp,sinSpecialName[18]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[0]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Attack_Resistance[1]){
		lstrcpy(szTemp,sinSpecialName[19]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[1]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Attack_Resistance[2]){
		lstrcpy(szTemp,sinSpecialName[20]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[2]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Attack_Resistance[3]){
		lstrcpy(szTemp,sinSpecialName[21]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[3]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Attack_Resistance[4]){
		wsprintf(szTemp,sinSpecialName[22]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[4]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Lev_Attack_Resistance[5]){
		lstrcpy(szTemp,sinSpecialName[23]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[5]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;


	}
	if(sInfo.JobItem.Lev_Attack_Resistance[6]){
		lstrcpy(szTemp,sinSpecialName[24]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[6]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Attack_Resistance[7]){
		lstrcpy(szTemp,sinSpecialName[25]);
		wsprintf(szTemp2,"%d\r",sInfo.JobItem.Lev_Attack_Resistance[7]);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Life){
		lstrcpy(szTemp,sinSpecialName[26]);
		wsprintf(szTemp2,"LV/%d\r",sInfo.JobItem.Lev_Life);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Lev_Mana){
		lstrcpy(szTemp,sinSpecialName[27]);
		wsprintf(szTemp2,"LV/%d\r",sInfo.JobItem.Lev_Mana);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	int sinPer_Regen;
	if(sInfo.JobItem.Per_Life_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(sInfo.JobItem.Per_Life_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;

		lstrcpy(szTemp,sinSpecialName[28]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	if(sInfo.JobItem.Per_Mana_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(sInfo.JobItem.Per_Mana_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[29]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}

	if(sInfo.JobItem.Per_Stamina_Regen && (sInfo.CODE & sinITEM_MASK2) != sinFO1){
		sinPer_Regen  = (int)(sInfo.JobItem.Per_Stamina_Regen *10.001f);
		sinRightSpot =  sinPer_Regen %10; //�Ҽ��� ���ڸ���
		sinLeftSpot =  (sinPer_Regen - sinRightSpot)/10;
		lstrcpy(szTemp,sinSpecialName[30]);
		wsprintf(szTemp2,"%d.%d\r",sinLeftSpot , sinRightSpot);
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}
	
	char szTemp7[64];
	memset(szTemp7,0,sizeof(szTemp7)); 
	if(cShop.OpenFlag){  //������ ���������� ������ ǥ���Ѵ�   
		lstrcpy(szTemp,"\r");
		lstrcpy(szTemp2,"\r");
		lstrcat(szInfoBuff,szTemp);
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	
		if(sInfo.Price && pItem->CODE != (sinGF1|sin01) && pItem->CODE != (sinGF1|sin02)){ //���������� ������ ǥ�������ʴ´�       
			if(Flag == 2){ //�κ��丮 
				sinItemPrice = 	cInvenTory.GetInvenItemPrice(pItem);
				pItem->SellPrice = sinItemPrice.SellPrice; //�ȸ� ������ �����Ѵ� 
				lstrcpy(szTemp,sinSpecialName[31]);
//				wsprintf(szTemp2,"%d\r",pItem->SellPrice);
				NumLineComa(pItem->SellPrice, szTemp7);
				lstrcpy(szTemp2,szTemp7);
				lstrcat(szTemp2,"\r");

			}
			if(Flag == 1){ //���� 
				lstrcpy(szTemp,sinSpecialName[32]);
				//--------------------------------------------------------------------------//
				#ifdef HASIEGE_MODE
					//<ha>������ �������� ���������� ����ǥ��
					NumLineComa(cShop.haShopItemPrice(sInfo.Price), szTemp7);
				#else
					NumLineComa(sInfo.Price, szTemp7);
				#endif
				//---------------------------------------------------------------------------//
				
				lstrcpy(szTemp2,szTemp7);
				lstrcat(szTemp2,"\r");

				//wsprintf(szTemp2,"%d\r",sInfo.Price);
				

			}
				
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;
		}

	}
	MyShopItemPriceLine = 0;
	if(cMyShop.OpenFlag || cCharShop.OpenFlag){  
		if(Flag == 3){ //���λ��� 
			lstrcpy(szTemp,"\r");
			lstrcpy(szTemp2,"\r");
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;

			lstrcpy(szTemp,MyShopItemSell5);
			NumLineComa(MyShopItemSellMoney2, szTemp7);
			lstrcpy(szTemp2,szTemp7);
			lstrcat(szTemp2,"    \r");

			//wsprintf(szTemp2,"%d\r",MyShopItemSellMoney2);
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;
			MyShopItemPriceLine = ItemInfoCol;

		}
	}
	if(pItem->CODE == (sinGF1|sin01) ){        
		lstrcat(szInfoBuff,"\r");
		lstrcat(szInfoBuff2,"\r"); //��ĭ �ǳʶ�
		ItemInfoCol++;

		wsprintf(szTemp,sinGold,sInfo.Price); 
		lstrcat(szTemp,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
	}

	//������ �������̳� ����������� ǥ���Ѵ� 
	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_COPY_ITEM){
		lstrcat(szInfoBuff,"\r");
		lstrcat(szInfoBuff2,"\r"); //��ĭ �ǳʶ�
		ItemInfoCol++;

		lstrcpy(szTemp,sinCopyItem5); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RedLine[6] = ItemInfoCol;

	}

	if(pItem->sItemInfo.SpecialItemFlag[0] == CHECK_GIVE_ITEM ){
		lstrcat(szInfoBuff,"\r");
		lstrcat(szInfoBuff2,"\r"); //��ĭ �ǳʶ�
		ItemInfoCol++;

		lstrcpy(szTemp,sinGiveItem5); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RedLine[7] = ItemInfoCol;

	}
	////////��������� ǥ���Ѵ�
	if ( cItem.GetItemLimitTime( pItem )==FALSE ) {
	//if(pItem->LimitTimeFlag){
		lstrcat(szInfoBuff,"\r");
		lstrcat(szInfoBuff2,"\r"); //��ĭ �ǳʶ�
		ItemInfoCol++;

		lstrcpy(szTemp,sinItemLimitTimeOverMsg); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;
		RedLine[8] = ItemInfoCol;

	}
	///////�Ǹ������� �˷��ش�
	if(MyShopItemIndex[Index]){ 
		if(Flag == 2){
			lstrcat(szInfoBuff,"\r"); 
			lstrcat(szInfoBuff2,"\r"); //��ĭ �ǳʶ�
			ItemInfoCol++;

			wsprintf(szTemp,"%s",NowMyShopSell); 
			lstrcat(szInfoBuff,szTemp);
			lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;

			RedLine[9] = ItemInfoCol;
		}
	}

	if(smConfig.DebugMode && VRKeyBuff[VK_CONTROL] ){ //������ �϶��� �ø����� �����ش� 
		
		wsprintf(szTemp,"%d\r",pItem->sItemInfo.ItemHeader.dwChkSum); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

		wsprintf(szTemp,"%d\r",pItem->sItemInfo.ItemHeader.Head); 
		lstrcat(szInfoBuff,szTemp);
		lstrcpy(szTemp2,"\r"); //��ĭ �ǳʶ� 
		lstrcat(szInfoBuff2,szTemp2);
		ItemInfoCol++;

	}


	GetInfoBoxSize(pItem , ItemInfoCol);

	sinLineCount = ItemInfoCol;

	return TRUE;

}

//�ڽ��� ũ�⸦ ���Ѵ� 
int cITEM::GetInfoBoxSize(sITEM *pItem , int Col)
{
	// Measure the two text streams with the same fonts used by DrawItemText.
	// The original 160-pixel box is too narrow for longer English item stats.
	int widest = 0;
	HDC hdc = 0;
	if(renderDevice.backSurface->GetDC(&hdc) == S_OK)
	{
		const char *left = szInfoBuff;
		const char *right = szInfoBuff2;
		for(int line = 0; line < Col && (*left || *right); ++line)
		{
			const char *leftEnd = strchr(left, '\r');
			const char *rightEnd = strchr(right, '\r');
			if(!leftEnd) leftEnd = left + lstrlen(left);
			if(!rightEnd) rightEnd = right + lstrlen(right);
			SelectObject(hdc, line == 0 ? sinBoldFont : sinFont);
			SIZE leftSize = {}, rightSize = {};
			GetTextExtentPoint32(hdc, left, static_cast<int>(leftEnd - left), &leftSize);
			GetTextExtentPoint32(hdc, right, static_cast<int>(rightEnd - right), &rightSize);
			const int lineWidth = leftSize.cx + rightSize.cx +
			(line == 0 && tWeaponClass ? 22 : 0);
			if(lineWidth > widest) widest = lineWidth;
			left = *leftEnd ? leftEnd + 1 : leftEnd;
			right = *rightEnd ? rightEnd + 1 : rightEnd;
		}
		renderDevice.backSurface->ReleaseDC(hdc);
	}

	ItemBoxSize.x = (widest + 28 + 15) / 16;
	if(ItemBoxSize.x < 10) ItemBoxSize.x = 10;
	if(ItemBoxSize.x > 49) ItemBoxSize.x = 49;
	ItemBoxSize.y = Col + 1;

	const int boxWidth = ItemBoxSize.x * 16;
	const int boxHeight = ItemBoxSize.y * 16;
	ItemBoxPosi.x = pItem->x + pItem->w / 2 - boxWidth / 2;
	ItemBoxPosi.y = pItem->y - boxHeight;

	// Item coordinates use the original 800x600 HUD space. The bottom draw
	// offset is applied later, so clamp in that same coordinate system.
	if(ItemBoxPosi.x < 8) ItemBoxPosi.x = 8;
	if(ItemBoxPosi.x + boxWidth > 792) ItemBoxPosi.x = 792 - boxWidth;
	if(ItemBoxPosi.y < 0) ItemBoxPosi.y = 0;
	if(ItemBoxPosi.y + boxHeight > 600) ItemBoxPosi.y = 600 - boxHeight;
	if(ItemBoxPosi.y < 0) ItemBoxPosi.y = 0;
	return TRUE;
}

int cITEM::DrawItemText() //������ ���� �ؽ�Ʈ 
{

	if(!sinShowItemInfoFlag)return FALSE;
	if(sinShowItemInfoFlag == 1)dsDrawOffsetArray = dsARRAY_TOP;
	else dsDrawOffsetArray = dsARRAY_BOTTOM;
	HDC	hdc;
	//char *Test ="�ڻ󿭸�������������������";

	int i , Count=0;
	int len,len2;

	int TempLen = 0;
	int TempLen2 = 0;

	int Templen = 0; //�ӽ÷� �ٰ����� ���ؼ� �־��ش� 
	int TemplenNum = 0 ; 

	int ImsiLen = 0;
	

	int Textlen = 0;
	int Textlen2 = 0;

	int SetTextXposi=0;
	int SetTextXposi2=0;

	
	int CutLen = 0;
	int CutLen2 = 0;

	int j;


	char *pItemInfo[40];
	char *pItemInfo2[40];


	/////////////��ġ�� �÷� 
	int  BlodCheckFlag =0;

	
	renderDevice.backSurface->GetDC(&hdc);
	SelectObject( hdc, sinFont);
    SetBkMode( hdc, TRANSPARENT );


	len = lstrlen(szInfoBuff);
	len2 = lstrlen(szInfoBuff2);


/*
	SetTextColor( hdc, RGB(255,180,100) );
	dsTextLineOut(hdc,SetTextXposi,ItemBoxPosi.y, "testtest" , 8 );

	SelectObject( hdc, sinFont);
	SetBkMode( hdc, TRANSPARENT );

	SetTextColor( hdc, RGB(255,180,100) );
	dsTextLineOut(hdc,SetTextXposi,ItemBoxPosi.y+32, "testtest" , 8 );


    backSurface->ReleaseDC( hdc );
	return TRUE;
*/

	char szInfoBuffBack[5000];
	char szInfoBuff2Back[5000];
	char szAgingNum[32];

	int  TempLen3 = 0; //���λ������� �߲ٳ��°��� �����

	lstrcpy( szInfoBuffBack , szInfoBuff ); 
	lstrcpy( szInfoBuff2Back , szInfoBuff2 );

	for( i = 0 ; i < len ; i++){
		for( j=0 ; j < len2 ; j++){
			if(szInfoBuffBack[i] == '\r'){
				if(szInfoBuff2Back[j] == '\r'){
					pItemInfo[Count] = &szInfoBuffBack[TempLen];     
					pItemInfo2[Count] = &szInfoBuff2Back[TempLen2]; 

					szInfoBuffBack[i] = 0;
					szInfoBuff2Back[j] = 0;

					TempLen = i+1;
					TempLen2 = j+1;
				
					Textlen = lstrlen(pItemInfo[Count]);        
					Textlen2 = lstrlen(pItemInfo2[Count]);
					
					SetTextXposi = (ItemBoxPosi.x + ((ItemBoxSize.x*16)/2)) - (Textlen*6);
					SetTextXposi2 = (ItemBoxPosi.x + ((ItemBoxSize.x*16)/2));

					//��ġ����

					SetTextXposi += 20;
					SetTextXposi2 += 17;

					//Ưȭ                          //�̸�
					if(*pItemInfo2[Count] == ' ' || Textlen2 < 1){
						SetTextXposi  = (ItemBoxPosi.x + ((ItemBoxSize.x*16)/2)) - (Textlen*3);
					}

#ifdef	_LANGUAGE_VEITNAM
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef	_LANGUAGE_THAI
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef _LANGUAGE_BRAZIL
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif
//�Ƹ���Ƽ��
#ifdef _LANGUAGE_ARGENTINA
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif
//�߱�
#ifdef	_LANGUAGE_CHINESE
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef	_LANGUAGE_ENGLISH
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = ItemBoxPosi.x+(((ItemBoxSize.x*16)-sizecheck.cx)/2);
#endif

					SetTextColor( hdc, RGB(255,255,255) );
					
					if(Count+1 == 1){ 
						if(UniFlag)
							SetTextColor( hdc, RGB(128,255,128) );
						else{
							SetTextColor( hdc, RGB(222,231,255) );
							if(sinItemKindFlag){
								switch(sinItemKindFlag){
									case ITEM_KIND_CRAFT:
										//SetTextColor( hdc, RGB(132,240,254) );
										SetTextColor( hdc, RGB(150,255,255) );
									break;
									case ITEM_KIND_AGING:
										SetTextColor( hdc, RGB(255,250,0) ); //����¡ ������ 
									break;
									case ITEM_KIND_QUEST_WEAPON:
										SetTextColor( hdc, RGB(132,50,254) ); //����Ʈ������
									break;
									case 100: //��� ������
										SetTextColor( hdc, RGB(255,100,29) ); //����Ʈ������
									break;

								}

							}
							
						}
						
						SelectObject( hdc, sinBoldFont);
						SetBkMode( hdc, TRANSPARENT );

						const ItemTitleLayout title = LayoutItemTitle(hdc, pItemInfo[Count],
							ItemBoxPosi.x, ItemBoxSize.x * 16, tWeaponClass != 0);
						dsTextLineOut(hdc, title.textX, ItemBoxPosi.y+27+((Count-1)*14),
							pItemInfo[Count], title.textLength);
						BlodCheckFlag = 1;

					}
					if(AgingGageFlag){
						SetTextColor( hdc, RGB(0,0,0) ); //����¡ ������ 
						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						wsprintf(szAgingNum,"+%d",AgingLevel4);
						if(AgingLevel4 <10)
							dsTextLineOut(hdc,ItemBoxPosi.x+(ItemBoxSize.x*16)/2-8,ItemBoxPosi.y+34, szAgingNum , lstrlen(szAgingNum));
						else
							dsTextLineOut(hdc,ItemBoxPosi.x+(ItemBoxSize.x*16)/2-11,ItemBoxPosi.y+34, szAgingNum , lstrlen(szAgingNum));

					}
					SetTextColor( hdc, RGB(255,255,255) ); //�⺻��  
					for(j = 0 ; j < 10 ; j++){
						if(Count+1 == MixItemLine[j])
							SetTextColor( hdc, RGB(110,165,250) ); //�ͽ��ľ����� 
						if(AgingGageFlag){
							if(Count+1 ==  AgingItemLine[j])
								SetTextColor( hdc, RGB(119,200,254) );
								//SetTextColor( hdc, RGB(110,165,250) ); //�ͽ��ľ����� 
								//SetTextColor( hdc, RGB(255,220,100) ); //����¡ ������1
						}

					}

					if(SpecialItemLine){ //Ưȭ�������϶�
						if(SpecialItemLine <= Count+2){
							SetTextColor( hdc, RGB(164,199,41) ); //Ưȭ ������ 

						}
						if(SpecialItemLine == Count+2 || (SpecialItemLine +(CountSpecialName-1)) == Count+2)
							SetTextColor( hdc, RGB(255,220,0) ); //Ưȭ ���� 

					}
					for( j = 0 ; j < 10 ; j ++){
						if(Count+1 == RequireLine[j])
							SetTextColor( hdc, RGB(255,180,100) );

						if(Count+1 == RedLine[j])
							SetTextColor( hdc, RGB(255,0,0) );

					}

					if(cShop.OpenFlag){  //������ ���������� ������ ǥ���Ѵ� 			
						if(Count == sinLineCount-1)
							SetTextColor( hdc, RGB(247,243,193) ); //���� 
					}
					
					SelectObject( hdc, sinFont);
					SetBkMode( hdc, TRANSPARENT );

					if( Count+1 == QuestItemLine){
						SelectObject( hdc, sinBoldFont);
						SetBkMode( hdc, TRANSPARENT );
						SetTextColor( hdc, RGB(125,180,175) ); //����Ʈ������ 

					}//

					if( Count+1 == MyShopItemPriceLine){ 
						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						SetTextColor( hdc, RGB(65,177,255) ); //������ �Ǹ�

					}
						
#ifdef	_LANGUAGE_VEITNAM
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef	_LANGUAGE_THAI
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef _LANGUAGE_BRAZIL
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
//�Ƹ���Ƽ��
#ifdef _LANGUAGE_ARGENTINA
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
//�߱�
#ifdef	_LANGUAGE_CHINESE
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef	_LANGUAGE_ENGLISH
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
					if(!BlodCheckFlag)
					{  
						//if(Count==3) SetTextXposi2=50;
						dsTextLineOut(hdc,SetTextXposi-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), pItemInfo[Count] , Textlen );
						dsTextLineOut(hdc,SetTextXposi2-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), pItemInfo2[Count] , Textlen2 );
						dsTextLineOut(hdc,SetTextXposi2+1-TempLen3,ItemBoxPosi.y+28+((Count-1)*14), pItemInfo2[Count] , Textlen2 );
					}
#endif
#endif
#endif
#endif
#endif
#endif	
					BlodCheckFlag = 0;

					Count++;
					break;
				}
			}
	
		}
	}

//	len = lstrlen(Test); 
//	dsTextLineOut(hdc,ItemBoxPosi.x,ItemBoxPosi.y,Test,len);

	renderDevice.backSurface->ReleaseDC(hdc);
	return TRUE;

}

//Ưȭ ������ ã�´� 
int cITEM::SearchSpecialItemJob(DWORD SpecialJob_CODE) //Ưȭ ĳ���� ���� ������  
{

//  WS201 WS202 WS203
	int cnt;

	char	szTemp[64];
	char    szTemp2[64];
	CountSpecialName = 0;

	cnt = 0;
	while(1) {
		if ( JobDataBase[cnt].JobBitCode ==0 )break;
		if ( JobDataBase[cnt].JobBitCode & SpecialJob_CODE ) {
			wsprintf(szTemp,SpecialName3,JobDataBase[cnt].szName2);
			lstrcpy(szTemp2,"  \r");
			lstrcat(szInfoBuff,szTemp);
			lstrcat(szInfoBuff2,szTemp2);
			ItemInfoCol++;
			SpecialItemLine = ItemInfoCol+1;
			CountSpecialName++;
			SpecialItemLine -= (CountSpecialName-1);

		}
		cnt++;
	}
	return FALSE;
}

int ItemTableCheckDelayTime = 0;
/////////������ ���̺� ������ ���´� 
int cITEM::CheckItemTable()
{
	ItemTableCheckDelayTime++;
	if(ItemTableCheckDelayTime < 70*10)return FALSE;
	ItemTableCheckDelayTime = 0;

	
	DWORD CheckSumItemDataADD = 0;
	
	for(int j=0 ;  j <INVENTORY_MAX_POS  ; j++)
	{
		if(sInven[j].Position)
		{
			CheckSumItemDataADD += sInven[j].Position * j;
		}
	}

	for(int i=0 ;  i < MAX_ITEM  ; i++)
	{   
		if(sItem[i].CODE)
		{	
			CheckSumItemDataADD += sItem[i].CODE * i;
			CheckSumItemDataADD += sItem[i].h * i;
			CheckSumItemDataADD += sItem[i].w * i;
			CheckSumItemDataADD += sItem[i].Class * i;
			CheckSumItemDataADD += sItem[i].ItemPosition * i;
		}
	}
	const DWORD CheckSumItemData = 3977515816;


	//������ �߰��� üũ�� ������  //kyle

	//DRZ_EDIT
	/*
	if( CheckSumItemData != CheckSumItemDataADD){              
		SendSetHackUser(101); //��ŷ�� �Ϸ����ߴ� ���� ������ ��� TRUE ���� ����  
//		SendSetHackUser2(4100,88); //��ŷ�� ������ �Ű��Ѵ� 
//		CheckSumItemData = CheckSumItemDataADD; //��ġ�� ���� ~~~

	}
	*/
	return TRUE; 
}

//////// ����Ⱓ�� �ִ� �������� �Ⱓ�� ���ؿ´� 
int cITEM::GetItemLimitTime(sITEM *pItem)
{
	/* ������� ���ش�
	/////////���� �ð��� ���Ѵ� ��а�
	DWORD Time=0;
	Time = 60*60*24*7;
	if((pItem->sItemInfo.CODE & sinITEM_MASK2)==sinSP1 || (pItem->sItemInfo.CODE & sinITEM_MASK2)==sinCH1)
	{
		if( (pItem->sItemInfo.CODE & sinITEM_MASK3)==sin15 ) // ����� - ���� ��ƿ��� �̺�Ʈ
			return TRUE;

		if(sinItemTime > (pItem->sItemInfo.dwCreateTime+Time) )
		{
			//pItem->LimitTimeFlag = 1;
			return FALSE;
		}
	}
	*/

	return TRUE;
}
/*
//�����̾� ����ȭ ������
void cITEM::SetItemInfo(char *Buff)
{	
	int len = lstrlen(Buff);
	int cnt=0,j=0;
	for(int i=0;i<len;i++,j++){
		if(Buff[i]!='/')
			//PremiumItemInfo.PremiumItemInfo[cnt][j] = Buff[i];
		else
			cnt++,j=0;
	}
}
*/
