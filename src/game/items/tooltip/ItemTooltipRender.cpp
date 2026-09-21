#include "app/sinLinkHeader.h"
#include "Language/language.h"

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
	const char *titleEnd = strchr(tooltip_.leftText, '\r');
	if(titleEnd)
	{
		const std::size_t titleLength = std::min<std::size_t>(
			static_cast<std::size_t>(titleEnd - tooltip_.leftText), sizeof(TempBuff) - 1);
		memcpy(TempBuff, tooltip_.leftText, titleLength);
	}
	if(tooltip_.weaponClass && tooltip_.displayMode) {
		HDC titleDC = 0;
		const bool hasDC = renderDevice.backSurface->GetDC(&titleDC) == S_OK;
		tSetTextXposi = LayoutItemTitle(hasDC ? titleDC : 0, TempBuff,
			tooltip_.boxPosition.x, tooltip_.boxSize.x * 16, true).iconX;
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

	if(tooltip_.displayMode)
	{ 
		if(tooltip_.displayMode == 1)dsDrawOffsetArray = dsARRAY_TOP;
		else dsDrawOffsetArray = dsARRAY_BOTTOM;
		for(i = 0; i < tooltip_.boxSize.x ; i++)
		{
			for(int j = 0; j< tooltip_.boxSize.y ; j++)
			{
				if(i == 0 && j == 0 ) //������� 
					dsDrawTexImage( MatItemInfoBox_TopLeft , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(j == 0 && i !=0 && i+1 < tooltip_.boxSize.x ) //���
					dsDrawTexImage( MatItemInfoBox_TopCenter , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(j == 0 && i+1 == tooltip_.boxSize.x) //�������
					dsDrawTexImage( MatItemInfoBox_TopRight , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(i == 0 && j != 0 && j+1 != tooltip_.boxSize.y) //���� �ٰŸ� 
					dsDrawTexImage( MatItemInfoBox_Left , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(i != 0 && j != 0 && i+1 !=tooltip_.boxSize.x && j+1 !=tooltip_.boxSize.y) //��� �丷
					dsDrawTexImage( MatItemInfoBox_Center , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(i+1 == tooltip_.boxSize.x && j != 0 && j+1 != tooltip_.boxSize.y) //���� �ٰŸ� 
					dsDrawTexImage( MatItemInfoBox_Right , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );				
				if(i == 0 && j+1 == tooltip_.boxSize.y) //�عٴ� ����
					dsDrawTexImage( MatItemInfoBox_BottomLeft , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(i != 0 && j+1 == tooltip_.boxSize.y && i+1 !=tooltip_.boxSize.x)//�عٴ� ���
					dsDrawTexImage( MatItemInfoBox_BottomCenter , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
				if(j+1 == tooltip_.boxSize.y && i+1 ==tooltip_.boxSize.x)//�عٴ� ������ 
					dsDrawTexImage( MatItemInfoBox_BottomRight , tooltip_.boxPosition.x+(i*16) , tooltip_.boxPosition.y+(j*16), 16, 16 , 255 );
			}
		}

		//�ڽ� ũ�� �׽�Ʈ
		//dsDrawTexImage( MatItemInfoBox_TopCenter , ItemBoxPosi.x , ItemBoxPosi.y, 158, 100 , 255 ); 
 
		if(tooltip_.weaponClass == 1)
			DrawSprite(tSetTextXposi , tooltip_.boxPosition.y+13 , cInvenTory.lpShowWeaponClass[0] ,0,0,18,16);

		if(tooltip_.weaponClass == 2)
			DrawSprite(tSetTextXposi , tooltip_.boxPosition.y+13  , cInvenTory.lpShowWeaponClass[1] ,0,0,18,16);

		if(tooltip_.weaponClass == 3)
			DrawSprite(tSetTextXposi , tooltip_.boxPosition.y+13 , cInvenTory.lpShowWeaponClass[2] ,0,0,18,16);

		if(tooltip_.weaponClass == 4)
			DrawSprite(tSetTextXposi , tooltip_.boxPosition.y+13  , cInvenTory.lpShowWeaponClass[3] ,0,0,18,16);

		if(tooltip_.agingGauge)
		{
			if(tooltip_.agingGauge == 1)
				DrawSprite(tooltip_.boxPosition.x+14 , tooltip_.boxPosition.y+30  , AgingBar ,0,0,130,19);
			if(tooltip_.agingGauge ==2)
				DrawSprite(tooltip_.boxPosition.x+14+53 , tooltip_.boxPosition.y+30  , AgingBar2 ,0,0,23,19);
			if(tooltip_.agingBarLength)
				DrawSprite(tooltip_.boxPosition.x+16 , tooltip_.boxPosition.y+37  , AgingGage ,0,0,tooltip_.agingBarLength,4);
		}
	}
}
/*----------------------------------------------------------------------------*
*							     메인  
*-----------------------------------------------------------------------------*/	
int cITEM::GetInfoBoxSize(sITEM *pItem , int Col)
{
	// Measure the two text streams with the same fonts used by DrawItemText.
	// The original 160-pixel box is too narrow for longer English item stats.
	int widest = 0;
	HDC hdc = 0;
	if(renderDevice.backSurface->GetDC(&hdc) == S_OK)
	{
		const char *left = tooltip_.leftText;
		const char *right = tooltip_.rightText;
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
			(line == 0 && tooltip_.weaponClass ? 22 : 0);
			if(lineWidth > widest) widest = lineWidth;
			left = *leftEnd ? leftEnd + 1 : leftEnd;
			right = *rightEnd ? rightEnd + 1 : rightEnd;
		}
		renderDevice.backSurface->ReleaseDC(hdc);
	}

	tooltip_.boxSize.x = (widest + 28 + 15) / 16;
	if(tooltip_.boxSize.x < 10) tooltip_.boxSize.x = 10;
	if(tooltip_.boxSize.x > 49) tooltip_.boxSize.x = 49;
	tooltip_.boxSize.y = Col + 1;

	const int boxWidth = tooltip_.boxSize.x * 16;
	const int boxHeight = tooltip_.boxSize.y * 16;
	tooltip_.boxPosition.x = pItem->x + pItem->w / 2 - boxWidth / 2;
	tooltip_.boxPosition.y = pItem->y - boxHeight;

	// Item coordinates use the original 800x600 HUD space. The bottom draw
	// offset is applied later, so clamp in that same coordinate system.
	if(tooltip_.boxPosition.x < 8) tooltip_.boxPosition.x = 8;
	if(tooltip_.boxPosition.x + boxWidth > 792) tooltip_.boxPosition.x = 792 - boxWidth;
	if(tooltip_.boxPosition.y < 0) tooltip_.boxPosition.y = 0;
	if(tooltip_.boxPosition.y + boxHeight > 600) tooltip_.boxPosition.y = 600 - boxHeight;
	if(tooltip_.boxPosition.y < 0) tooltip_.boxPosition.y = 0;
	return TRUE;
}

int cITEM::DrawItemText() //������ ���� �ؽ�Ʈ 
{

	if(!tooltip_.displayMode)return FALSE;
	if(tooltip_.displayMode == 1)dsDrawOffsetArray = dsARRAY_TOP;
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


	len = lstrlen(tooltip_.leftText);
	len2 = lstrlen(tooltip_.rightText);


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

	lstrcpy( szInfoBuffBack , tooltip_.leftText ); 
	lstrcpy( szInfoBuff2Back , tooltip_.rightText );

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
					
					SetTextXposi = (tooltip_.boxPosition.x + ((tooltip_.boxSize.x*16)/2)) - (Textlen*6);
					SetTextXposi2 = (tooltip_.boxPosition.x + ((tooltip_.boxSize.x*16)/2));

					//��ġ����

					SetTextXposi += 20;
					SetTextXposi2 += 17;

					//Ưȭ                          //�̸�
					if(*pItemInfo2[Count] == ' ' || Textlen2 < 1){
						SetTextXposi  = (tooltip_.boxPosition.x + ((tooltip_.boxSize.x*16)/2)) - (Textlen*3);
					}

#ifdef	_LANGUAGE_VEITNAM
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef	_LANGUAGE_THAI
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef _LANGUAGE_BRAZIL
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif
//�Ƹ���Ƽ��
#ifdef _LANGUAGE_ARGENTINA
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif
//�߱�
#ifdef	_LANGUAGE_CHINESE
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif
#ifdef	_LANGUAGE_ENGLISH
					char	test[1024];
  					ZeroMemory(test,sizeof(char)*1024);
					strcat(test,pItemInfo[Count]);
					strcat(test,pItemInfo2[Count]);

					SIZE sizecheck;
					GetTextExtentPoint32(hdc,test,lstrlen(test),&sizecheck);
					SetTextXposi = tooltip_.boxPosition.x+(((tooltip_.boxSize.x*16)-sizecheck.cx)/2);
#endif

					SetTextColor( hdc, RGB(255,255,255) );
					
					if(Count+1 == 1){ 
						if(tooltip_.unique)
							SetTextColor( hdc, RGB(128,255,128) );
						else{
							SetTextColor( hdc, RGB(222,231,255) );
							if(tooltip_.kindFlag){
								switch(tooltip_.kindFlag){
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
							tooltip_.boxPosition.x, tooltip_.boxSize.x * 16, tooltip_.weaponClass != 0);
						dsTextLineOut(hdc, title.textX, tooltip_.boxPosition.y+27+((Count-1)*14),
							pItemInfo[Count], title.textLength);
						BlodCheckFlag = 1;

					}
					if(tooltip_.agingGauge){
						SetTextColor( hdc, RGB(0,0,0) ); //����¡ ������ 
						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						wsprintf(szAgingNum,"+%d",tooltip_.agingLevel4);
						if(tooltip_.agingLevel4 <10)
							dsTextLineOut(hdc,tooltip_.boxPosition.x+(tooltip_.boxSize.x*16)/2-8,tooltip_.boxPosition.y+34, szAgingNum , lstrlen(szAgingNum));
						else
							dsTextLineOut(hdc,tooltip_.boxPosition.x+(tooltip_.boxSize.x*16)/2-11,tooltip_.boxPosition.y+34, szAgingNum , lstrlen(szAgingNum));

					}
					SetTextColor( hdc, RGB(255,255,255) ); //�⺻��  
					for(j = 0 ; j < 10 ; j++){
						if(Count+1 == tooltip_.mixLines[j])
							SetTextColor( hdc, RGB(110,165,250) ); //�ͽ��ľ����� 
						if(tooltip_.agingGauge){
							if(Count+1 ==  tooltip_.agingLines[j])
								SetTextColor( hdc, RGB(119,200,254) );
								//SetTextColor( hdc, RGB(110,165,250) ); //�ͽ��ľ����� 
								//SetTextColor( hdc, RGB(255,220,100) ); //����¡ ������1
						}

					}

					if(tooltip_.specialItemLine){ //Ưȭ�������϶�
						if(tooltip_.specialItemLine <= Count+2){
							SetTextColor( hdc, RGB(164,199,41) ); //Ưȭ ������ 

						}
						if(tooltip_.specialItemLine == Count+2 || (tooltip_.specialItemLine +(tooltip_.specialNameCount-1)) == Count+2)
							SetTextColor( hdc, RGB(255,220,0) ); //Ưȭ ���� 

					}
					for( j = 0 ; j < 10 ; j ++){
						if(Count+1 == tooltip_.requiredLines[j])
							SetTextColor( hdc, RGB(255,180,100) );

						if(Count+1 == tooltip_.redLines[j])
							SetTextColor( hdc, RGB(255,0,0) );

					}

					if(cShop.OpenFlag){  //������ ���������� ������ ǥ���Ѵ� 			
						if(Count == tooltip_.lineCount-1)
							SetTextColor( hdc, RGB(247,243,193) ); //���� 
					}
					
					SelectObject( hdc, sinFont);
					SetBkMode( hdc, TRANSPARENT );

					if( Count+1 == tooltip_.questLine){
						SelectObject( hdc, sinBoldFont);
						SetBkMode( hdc, TRANSPARENT );
						SetTextColor( hdc, RGB(125,180,175) ); //����Ʈ������ 

					}//

					if( Count+1 == tooltip_.shopPriceLine){ 
						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						SetTextColor( hdc, RGB(65,177,255) ); //������ �Ǹ�

					}
						
#ifdef	_LANGUAGE_VEITNAM
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef	_LANGUAGE_THAI
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef _LANGUAGE_BRAZIL
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
//�Ƹ���Ƽ��
#ifdef _LANGUAGE_ARGENTINA
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
//�߱�
#ifdef	_LANGUAGE_CHINESE
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
#ifdef	_LANGUAGE_ENGLISH
					if(!BlodCheckFlag){  
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), test , Textlen+Textlen2 );
					}
#else
					if(!BlodCheckFlag)
					{  
						//if(Count==3) SetTextXposi2=50;
						dsTextLineOut(hdc,SetTextXposi-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), pItemInfo[Count] , Textlen );
						dsTextLineOut(hdc,SetTextXposi2-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), pItemInfo2[Count] , Textlen2 );
						dsTextLineOut(hdc,SetTextXposi2+1-TempLen3,tooltip_.boxPosition.y+28+((Count-1)*14), pItemInfo2[Count] , Textlen2 );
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
