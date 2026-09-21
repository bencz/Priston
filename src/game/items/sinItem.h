/*----------------------------------------------------------------------------*
*	File name: sinItem.h
*	That day: Manage
*	Date: Last updated December
*	Aptitude By: baksangyeol
*-----------------------------------------------------------------------------*/	
#ifndef	_SINITEM_HEADER_

#define _SINITEM_HEADER_

// Public item facade. Item data types and constants retain their existing contracts.
#include "ItemConstants.h"
#include "ItemTypes.h"
#include "ItemController.h"
#include "ItemTable.h"

extern cITEM cItem;	 
extern sITEM sItem[MAX_ITEM];

extern sITEM TempItem;      //While items to be stored structure variable
extern sITEM MouseItem;	    //Items be transferred to the mouse

extern DWORD sinItemTime;   //Items shelf life

extern int NotSell_Item_CODECnt;
extern int NotSell_Item_MASKCnt;
extern int NotSell_Item_KINDCnt;

extern int NotDrow_Item_CODECnt;
extern int NotDrow_Item_MASKCnt;
extern int NotDrow_Item_KINDCnt;

extern int NotSet_Item_CODECnt;
extern int NotSet_Item_MASKCnt;
extern int NotSet_Item_KINDCnt;

extern DWORD NotSell_Item_CODE[];
extern DWORD NotSell_Item_MASK[];
extern DWORD NotSell_Item_KIND[];

extern DWORD NotDrow_Item_CODE[];
extern DWORD NotDrow_Item_MASK[];
extern DWORD NotDrow_Item_KIND[];

extern DWORD NotSet_Item_CODE[];
extern DWORD NotSet_Item_MASK[];
extern DWORD NotSet_Item_KIND[];

//프리미엄 아이템 관련 
//파티복 추가 돼는 아머 코드
//DWORD   dwPremiumItemArmorCODE[] ={
//	(sinDA1|sin31) , (sinDA1|sin32) , (sinDA1|sin33) , (sinDA1|sin34) , (sinDA1|sin35) ,
//};

#endif