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
void cITEM::Main()
{
	
	tooltip_.displayMode = 0; //������ ������ġ�ΰ����� �ʱ�ȭ���ش�  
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
