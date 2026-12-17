#pragma once

#include "render/bridge/GameRenderDevice.h"
#include "ItemConstants.h"

struct	sITEM_CREATE {
	DWORD	Head;			//Header
	DWORD	dwVersion;		//Generated version
	DWORD	dwTime;			//Creation Time
	DWORD	dwChkSum;		//Items checksum
};

struct sITEM_SPECIAL {

	float	Add_fAbsorb;			//Add Absorb 
  	int     Add_Defence;			//Add Defence 
	float   Add_fSpeed;				//Add Speed 
	float   Add_fBlock_Rating;		//Add BlockRating
	int     Add_Attack_Speed;		//Add AttackSpeed
	int     Add_Critical_Hit;		//Add CriticalHit
	int     Add_Shooting_Range;		//Shooting Range 
	float   Add_fMagic_Mastery;     //Magic Mastery
	short	Add_Resistance[8];		//Resistance

	////////////////////////////////////////////////

	short	Lev_Attack_Resistance[8];	//원소에대한 공격력
	int		Lev_Mana;				//마나회복(최소)(최대)
	int		Lev_Life;				//라이프회복(최소)(최대) 
	int     Lev_Attack_Rating;		//명중력 
	short	Lev_Damage[2];			//공격력

	float	Per_Mana_Regen;			//마나 재생 6
	float	Per_Life_Regen;			//라이프 재생 
	float	Per_Stamina_Regen;		//스테미나 재생

	//////////////////////////////////////////////////

	DWORD	dwTemp[32];
};

struct sITEMINFO{

	DWORD	dwSize;						//아이템 구조 크기
	
	sITEM_CREATE	ItemHeader;			//아이템 생성 정보

	short	Durability[2];				//내구력

	//////// 실제 아이템 데이타정보가 들어갑니다 /////////

	/*-------------------------*
	*		 아이템 정보	
	*--------------------------*/
	DWORD	CODE;				//아이템 코드 	
	char	ItemName[32];		//아이템 이름 	

	/*-------------------------*
	*		공통 사항 	
	*--------------------------*/
	int     Weight;				//무게 		
	int     Price;				//가격

	/////////////////////////////////////////
	int		Index;				//인덱스
	int		PotionCount;		//포션카운터
	////////////////////////////////////////

	/**원소**/
	short	Resistance[8];		//원소에대한 저항력 
	/********/

	int		Sight;				//시야

	DWORD	Temp0;

	/*-------------------------*
	*		 공격성능 
	*--------------------------*/
	short	Damage[2];			//공격력 
	int     Shooting_Range;		//사정거리 
	int     Attack_Speed;		//공격속도 
	int     Attack_Rating;		//명중력 
	int     Critical_Hit;		//1.5배 데미지확율  

	/*-------------------------*
	*		 방어성능 
	*--------------------------*/

	float	fAbsorb;			//흡수력 
  	int     Defence;			//방어력 
	float   fBlock_Rating;		//(방패)블럭율 

	/*-------------------------*
	*		 이동성능 
	*--------------------------*/
	float     fSpeed;				//이동 속도 

	/*-------------------------*
	*		 팔찌 성능 
	*--------------------------*/

	int		Potion_Space;		//소켓 공간 할당 
	
	/**특수능력**/
	float   fMagic_Mastery;     //마법숙련도 
	float   fMana_Regen;		//마나 재생 
	float   fLife_Regen;		//라이프 재생 
	float   fStamina_Regen;	    //스테미나 재생 
	float   fIncrease_Life;     //라이프 최대치상승 
	float   fIncrease_Mana;     //마나 최대치상승
	float   fIncrease_Stamina;  //스테미나 최대치상승

	/************/

	/*-------------------------*
	*		요구특성 
	*--------------------------*/
	int     Level;				//레벨 
	int     Strength;			//힘 	
	int     Spirit;				//정신력 
	int     Talent;				//재능 
	int     Dexterity;			//민첩성 
	int     Health;				//건강 

	/*-------------------------*
	*		 회복약 
	*--------------------------*/
	short   Mana[2];            //마나회복(최소)(최대)
	short   Life[2];            //라이프회복(최소)(최대) 
	short   Stamina[2];         //스테미너회복(최소)(최대)
	
	/*-------------------------*
	*		 .....
	*--------------------------*/
	int		Money;				//보유한 돈
	int     NotUseFlag;         //사용불가능 플랙

	DWORD	BackUpKey;			//백업헤더
	DWORD	BackUpChkSum;		//백업 아이템 체크섬

	short   ScaleBlink[2];		//스케일 변경 
	DWORD	UniqueItem;			//유니크
	short	EffectBlink[2];		//색상표시 주기 (0) 이펙트 첵크섬(1)
	short	EffectColor[4];		//색상표시모드

	DWORD	DispEffect;			//아이템 표시 이펙트 (예정)


	/*-------------------------*
	*		캐릭터 특화아이템    (현재 미설정)
	*--------------------------*/

	DWORD			JobCodeMask;		//특화 직업	(직업별 비트 마스크)
	sITEM_SPECIAL	JobItem;			//특화 아이템 성능

	DWORD   ItemKindCode;		//아이템 종류 0이면 노멀 아이템 
	DWORD   ItemKindMask; 

	short   ItemAgingNum[2];	//0은 에이징+몇 1은 에이징이 되고있나 아닌가?
	short   ItemAgingCount[2];	//0아이템 숙련 카운트 1숙련치 최대 
	short   ItemAgingProtect[2];//에이징 보호 

	short   SpecialItemFlag[2];   //0은 저주아이템 플렉 1 은 퀘스트같은 곳에 사용되는 특수아이템

	DWORD	dwCreateTime;		//생성 시간
	DWORD	dwTemp[9];			//예비

};

/*----------------------------------------------------------------------------*
*						    struct  Item
*-----------------------------------------------------------------------------*/
struct sITEM
{
	DWORD	CODE;
	char	ItemNameIndex[32];	//Item Name	

	/*-------------------------*
	*	The set during initialization
	*--------------------------*/
	char	LastCategory[16];   //The final category	
	int		w;
	int     h;			        //Item size
	char	ItemFilePath[64];   //Items loaded when a file path
	DWORD	Class;		        //The type of item
	char    DorpItem[64];       //When the item drops
	DWORD   SetModelPosi;		//Position the item to be set
	int		SoundIndex;			//Sound item
	int     WeaponClass;		//Recognize that the close-launched type
	
	
	//--------------------------

	int Flag;			        //Flags items
	int x,y;			        //The item is drawn coordinates
	int SetX,SetY;				//Gives the item is set to be put in place

	UiImageHandle	lpItem; //Pointer required to load the picture
	int		ItemPosition;       //This item gives a position on the presence of inventory (right hand, left hand, both hands, gapot ...)

	int     PotionCount;		//Only when the potion counts
	int     NotUseFlag;			//It gives the flag when the required value is not satisfied
	int     SellPrice;			//Items sold price

	int     OldX,OldY;          //Doetdeon coordinates the item is set in the past
	UiImageHandle	lpTempItem; //Pointer required to load the picture
	//int		LimitTimeFlag;		    //Shelf Life

	sITEMINFO sItemInfo;

};

// An item's UI images belong to the process that loaded them: clear them before an item leaves the process (a
// packet, a save) and after one arrives, so no address crosses the boundary and none from elsewhere is drawn.
inline void ClearItemImages( sITEM &item )
{
	item.lpItem = nullptr;
	item.lpTempItem = nullptr;
}

template <int N> inline void ClearItemImages( sITEM (&items)[N] )
{
	for ( sITEM &item : items ) ClearItemImages( item );
}

struct sITEMPRICE
{
	int PureSellPrice;
	int SellPrice;
	int RepairCost;
};

//Items requirement flag
struct sITEMREQUIRE
{
	int     rLevel;				//Level
	int     rStrength;			//Strength 	
	int     rSpirit;			//Spirit
	int     rTalent;			//Talent 
	int     rDexterity;			//Dexterity
	int     rHealth;			//Health 
};

/*----------------------------------------------------------------------------*
*						    class   아이템
*-----------------------------------------------------------------------------*/
