/*----------------------------------------------------------------------------*
*	파일명 :  sinSkill.h
*	하는일 :  아이템 관리 
*	작성일 :  최종업데이트 12월 
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	
#define SIN_MAX_SKILL			256			//넓게 잡아놓는다 
#include "game/skills/SkillSlots.h"

#define SIN_MAX_USE_SKILL		(SKILL_SLOT_COUNT+1)	// the normal attack and the tier slots
#define SIN_MAX_SKILLBOX		SIN_MAX_USE_SKILL
#define	sinSKILL_MASK1	0xFF000000			//마스크 
#define	sinSKILL_MASK2	0xFFFF0000
#define	sinSKILL_MASK3	0x0000FFFF

#define SKILL_ALL_WEAPON_USE	0x11000000  //모든 무기 사용가능 코드 
 
#include "game/skills/SkillCodes.h"

/*----------------------------------------------------------------------------*
*								스킬 구조체 
*-----------------------------------------------------------------------------*/
//스킬 세부정보 구조체 

struct sSKILL_INFO{
	char SkillName[64];			//스킬 이름 
	char SkillDoc[150];			//스킬 설명 
	int  RequireLevel;			//사용할수 있는 레벨 
	int  UseStamina[2];			//0 사용되는 근력 1 증가치 
	int	 RequireMastery[2];	    //요구 숙련도 최소 최대 	
	int  Element[3];			//스킬 원소 속성 
	DWORD UseWeaponCode[8];		//스킬사용가능한 무기 최대8
	int (*FuncPointer)();       //(sUSESKILL *pSkill);	//함수 포인터  
	DWORD	CODE;				//코드 
	DWORD   USECODE;			//사용가능한 위치 
	
	///////////위에 꺼는 파일에서 읽어와 셋팅 /////////////// 건들지 마시오!!!
	int     SkillNum;			//몇번째 스킬인지를 저장한다 
	

};

//////////////스킬 박스 구조체 
struct sSKILLBOX{ 
	RECT BoxRect;  //스킬 박스의 좌표 
	RECT GageRect;  //스킬 박스의 좌표 

};	

/////////////스킬 테이블 구조체 
struct sSKILL{  
	char	sSkillName[32];			//스킬 이름 
	DWORD	CODE;					//스킬 코드 
	char    FileName[32];			//스킬 파일 이름 
	char    IconName[32];			//유지형 스킬파일 
	int     Flag;					//사용가능 플랙 
	int     Use;					//포인트 할당가능 플랙 
	int     Point;					//스킬에 할당된 포인트 
	int     ShortKey;				//펑션 키 
	int     MousePosi;				//스킬 마우스 포지션 
	int     Position;				
	int     UseTime;				//사용 시간 
	int     CheckTime;				//사용시간을 체크한다 
	int     GageLength;				//마스터리 게이지 길이   /* 딜레이 값*/
	int     GageLength2;			//마스터리 게이지 길이   /* 딜레이 값*/
	int     Mastery;				//마스터리 증가 수치 
	int     UseSKillIncreCount;		//스킬 사용시 카운트 증가 
	int     UseSkillCount;			//스킬사용 수치 
	int 	UseSkillMastery;		//사용시 올라가는 수치 
	int     UseSkillMasteryGage;	//사용시 올라가는 게이지 
	int     UseSkillFlag;			//1은 사용 0의 사용불가 
	int     PlusState[5];			//플러스 
	int		Time[2];				//0 스킬 시작타임 1 맥스타임
	int		PartyFlag;				//파티원에적용되는 플렉
	int     ElementIndex;			//어떤 속성이 적용중인다 
	int     MatIcon;
	
	//유지형 아이콘 부분
	int     IconAlpha;
	int     IconPosiX;
	int     IconTime;
	int     IconFlag;

	DWORD   SkillTaget_CODE;  //0 자기자신 아닌경우 다른캐릭
	int     SummonFlag;

	sSKILL_INFO Skill_Info;
};

/////////////현재 사용되고있는 스킬 구조체 
struct sUSESKILL{
	sSKILL UseSkill[SIN_MAX_USE_SKILL]; //사용할수있는 스킬 
	sSKILLBOX SkillBox[SIN_MAX_USE_SKILL];
	sSKILL *pLeftSkill;		//마우스 왼쪽 버튼에 할당된 스킬				
	sSKILL *pRightSkill;	//마우스 오른쪽에 할당된 스킬 
	int   SkillPoint;
	int   SkillPoint4;

};

struct sPASSIVE_INFO{
	int Flag; //사용여부 
	float DamagePercent;		//데미지 증가 
	DWORD UseWeaponCode[8];	//사용 가능 무기 
	DWORD CODE;


};

///////////// 패시브로 저장되는 캐릭터 능력치 
struct sSKILLPASSIVE{
	sPASSIVE_INFO sPassive_Info[10];
	int Resistance[8];

};


/*----------------------------------------------------------------------------*
*								스킬 클래스 
*-----------------------------------------------------------------------------*/
class cSKILL{

public:

	int OpenFlag;		//현재 인벤토리가 열려있나 아닌가에 대한 플랙 
	
	int MatSkill[4];	//스킬 메인 
	DWORD UseSkillBox;    //현재 사용하는 스킬 박스 

	int CheckMasteryData[SIN_MAX_USE_SKILL]; //0번은 사용되고있지않다
	int CheckSkillPointData[SIN_MAX_USE_SKILL]; //0번은 사용되고있지않다
	int CheckSkillMasteyData[SIN_MAX_USE_SKILL]; //0번은 사용되고있지않다

	UiImageHandle	lpSkillGage[2];		//0은 통짜 1은 꼭따리
	UiImageHandle	lpSkillGage2[2];	//0은 통짜 1은 꼭따리
	UiImageHandle	lpSkillGage3;		//
	UiImageHandle	lpSkillGage4;		//
	UiImageHandle	lpSkillGage5;		//
	UiImageHandle	lpSkillTitle[SKILL_TIER_COUNT];	//직업 타이틀
	UiImageHandle    lpSkillButton_Gray[SIN_MAX_USE_SKILL];	//버튼 비활성화 이미지
	UiImageHandle    lpSkillButton[SIN_MAX_USE_SKILL];	//버튼 이미지
	UiImageHandle    lpSelectSkill;		//버튼 선택
	UiImageHandle    lpShortKey[8];		//펑션키
	UiImageHandle    lpSkillBoxBack;		//스킬 이미지없을때 배경
	UiImageHandle    lpWeaponIcon[10];	//무기 아이콘
	UiImageHandle    lpMasteryInfo;		//숙련도 표시 박스
	UiImageHandle    lpSkillDown;        //스킬 다운 버튼표시

public:
	cSKILL();
	~cSKILL();

	void Init();
	void Load();
	void Release();
	void Close();
	void Draw();
	void Main();
	void LButtonDown(int x , int y);
	void LButtonUp(int x , int y);
	void RButtonDown(int x , int y);
	void RButtonUp(int x, int y);
	void KeyDown(); 
	void LoadUseSkillImage();	//사용될 스킬 이미지를 로드한다 

	int SearchUseSkill();		//사용할 스킬창을 찾는다 
	
	void DrawSkillText();		//텍스트를 찍어준다 	

	///////////////////// 스킬 세부사항 함수 
	void CheckingNowSkillState(); //현재의 스킬상태를 체크한다 

	//마스터리를 체크한다 
	void CheckSkillMastery();

	//스킬의 정보를 보여준다 
	int ShowSkillInfo(sSKILL *pSkill , sSKILLBOX *pSkillBox , int Icon = 0);

	//박스의 크기와 사이즈를 구한다 
	int GetInfoBoxSize(sSKILLBOX *pSkillBox, int Col , int Icon = 0);

	//스킬의 숙련도를 표시한다 
	int GetSkillMastery(sSKILL *pSkill , sSKILLBOX *pSkillBox);

	//스킬을 사용할수있는 지를 체크한다  
	int CheckUseSkillState(sSKILL *pSkill);

	///////////해킹에 대비해서 스킬 데이타를 체크하다 
	int CheckSkillPoints();

	//스킬포이트 초기화 
	int InitSkillPoint(int kind=0);


	//////////////////////////////// 스킬 포인트 초기화 함수 ///////
	int SearchClearSkillPoint(DWORD CODE); //초기화 될 스킬 포인트가 있는지 찾는다 
 
	int ShowClearSkillPointButton(int x , int y); //초기화 버튼을 보여준다 

	int ClearSkillPointSection(); //스킬 포인트를 초기화한다 

	//캐릭터별 SkillInfo를 체크한다
	int ReFormCharSkillInfo();
	int CheckCharSkillInfo();

	//Skill 마스터리관련 정보를 체크한다
	//int CheckSkillMasteryForm(int Index);
	int CheckSkillMasteryForm(sSKILL *pSkill=0 , int Index=0);
	int ReformSkillMasteryForm(sSKILL *pSkill=0 , int Index=0);

	//스킬 포인트를 체크한다 
	int CheckSkillPointForm(sSKILL *pSkill);
	int ReformSkillPointForm(sSKILL *pSkill);
	int InitReformSkillPointForm(); //처음포인트를 저장해놓는다


	//스킬 포인트를 구해온다
	int GetSkillPoint(DWORD CODE);

	//현재사용중인 유지형 스킬을 찾아서 포인트를 리턴한다
	int SearchContiueSkill(DWORD CODE);

	//버추얼라이프 셋팅함수
	int SetVirtualLife(int Time , int Point);

	// 박재원 - 부스터 아이템
	int UseBoosterItem(sITEM *pItem);

	// 박재원 - 부스터 아이템
	int SetBoosterItem(DWORD ItemCODE , int Time);

	//트라이엄프 오브 벨헬라
	int SetT_Of_Valhalla( int Point , int LV);

	int SetEnchant_Weapon(int Time , int Point);

	//지속 스킬체크 
	int CheckContinueIcon();

	//원그리기 
	int SkillBarDraw(sSKILL *pSkill , int x , int y , int Alpha);

	//스킬 내용을 찾는다
	int SearchSkillDoc(sSKILL *pSkill);

	//지속스킬을 취소한다
	int CancelContinueSkill(DWORD CODE);

	//윗단 Draw를 분리한다
	void DrawUp();

	//스킬 숏키초기화
	int SkillShortKeyInit();

	//리제러레이션 필드
	int Regeneration_Field(int Time , int Point , int Party=0 );

	//포스오브 네이쳐
	int ForeceOfNature(int Time , int Point , int Party=0 );

	//헬오브 발할라
	int HellOfValhalla(int Time , int Point,int TVPoint , int LV , int Party=0);

	//사용중인 코드의 스킬 인덱스를찾아 리턴한다
	int SearchContiueSkillIndex(DWORD CODE);

	//사용중인 코드를 리턴한다.
	int SearchContiueSkillCODE(DWORD CODE);

	// 박재원 - 스킬 마스터(전직별로 스킬의 숙련 여부를 체크한다.)
	int CheckMaturedSkill(int ChangeJob);

	// 장별 - 스킬 딜레이
	int UseSkillDelayItem(sITEM *pItem);
	int SetSkillDelayItem(DWORD ItemCODE , int Time);
	
	

};

extern cSKILL	cSkill;
extern sUSESKILL sinSkill;
extern sSKILL_INFO sSkill_Info[SIN_MAX_SKILL];
extern sSKILLBOX sLeftRightSkill[2];
extern sSKILL  *pUseSkill; //사용하기전에 값을 셋팅해준다 

extern sSKILL  ContinueSkill[10];	//지속적으로 사용되는 스킬 
// The class's skill in a usable slot (1..SKILL_SLOT_COUNT): its rows of sSkill in table order.
const sSKILL *FindClassSlotSkill( int jobCode , int slot );
// The slot (1..SKILL_SLOT_COUNT) the skill window and the save give a class skill: its place among its class's
// skills in sSkill, not its code's number (Poison Attribute, SKILL_4, is the Mechanician's slot 3). 0 for none.
int FindClassSkillSlot( DWORD code );
const sSKILL_INFO *FindSkillInfo( DWORD code );
// A running new-class buff to advertise in the play data: its SKILL_PLAY byte and the time left.
bool KeptClassSkill( const sSKILL &skill , DWORD &play , int &remainingMs );
// The table value, by skill point, of a running buff; 0 when it is not running.
int ContinueSkillValue( DWORD code , const int *table );
// Starts a running buff granted by another player's party skill; flag 2 marks a party member's share.
void GrantContinueSkill( DWORD code , int seconds , int point , int flag = TRUE );
extern sSKILLPASSIVE sSkillPassive; //캐릭터에 저장되는 패시브 스킬 

extern sSKILL sSkill[SIN_MAX_SKILL];

extern int SelectInterSkill;

////////스킬 정보 보여주기 관련 
extern int     SkillInfoShowFlag;
extern POINT	SkillInfoBoxPosi;
extern POINT   SkillInfoTextPosi;
extern POINT   SkillBoxSize;
extern char    szSkillInfoBuff[5000];

extern int     SkillDocLineCnt[6];
extern int     NextSkillLevelLine;


////////스킬 습득 
extern sSKILL *pMasterSkill;  //스킬 습득 포인터 
extern int  SkillMasterFlag;  //1 스킬 2 전업 3 종료   

extern int ShowSkillUpInfo; //메세지 박스와 함께 스킬정보를 보여준다 

extern int  SkillMasterOkFlag[2];

extern JOB_DATA_CODE *sinJobList; //직업 리스트

// A class's skill group and its folder under Image\SinImage\Skill.
struct CLASS_SKILL_SET
{
	int		JobCode;
	DWORD	Group;
	const char *Folder;
};
const CLASS_SKILL_SET *FindClassSkillSet( int jobCode );

///////스킬 아이콘 
extern int   SkillIconIndex[10];
extern POINT SkillIconPosi;
extern int   SkillInconCnt;
 

///// 
extern int ChangeJobSkillPlus;

extern POINT SkillUpInfo;
extern POINT SkillUpInfoPosi;

extern int ShowSkillClose;

extern DWORD ClearSkillCODE; //초기화될 스킬이 있나없나 

extern int ContinueSkillCancelFlag;

extern int SetT_Of_ValhallaFlag;
extern int SetT_Of_ValhallaFlag2;
extern int SetT_Of_ValhallaLV;    //시전자의 레벨
extern int SetH_Of_ValhallaLV;
extern int SetT_Of_ValhallaPOINT;


//버추얼 라이프
extern int AddVirtualLife[2];
extern int sinVirtualLifeTime;
extern int sinVirtualLifePercent;

// 박재원 - 부스터 아이템(생명력)
extern int AddBoosterLife;
extern int BoosterLifeTime;
extern int BoosterLifePercent;
extern int LifeFlag;
extern short tempLife[];

// 박재원 - 부스터 아이템(기력)
extern int AddVirtualMana[2];
extern int sinVirtualManaTime;
extern int sinVirtualManaPercent;
extern int ManaFlag;
extern short tempMana[];

// 박재원 - 부스터 아이템(근력)
extern int AddVirtualStamina[2];
extern int sinVirtualStaminaTime;
extern int sinVirtualStaminaPercent;
extern int StaminaFlag;
extern short tempStamina[];

// 박재원 - 부스터 아이템
extern int Mat_BoosterItem[];

extern int MatForceOrb[];
extern int MatQuestTimer;

// 박재원 - 빌링 매직 포스
extern int MatBillingMagicForceOrb[];

extern int SkillButtonIndex;
extern int Skill4ButtonIndex;


//유지형스킬 마우스아이콘인덱스
extern int ContinueSkillMouseIndex;
extern sSKILL  TempContinueSkill[10]; 

// 장별 - 스킬 딜레이
extern int nMat_SkillDelayItem[];
extern int sinAddSkillDelay;
extern int sinSkillDelayTime; 
extern int SkillDelayFlag;