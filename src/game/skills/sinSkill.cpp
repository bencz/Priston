#include "core/text/BoundedText.h"
#include <cstdio>
/*----------------------------------------------------------------------------*
*	파일명 :  sinSkill.cpp
*	하는일 :  아이템 관리 
*	작성일 :  최종업데이트 12월 
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	

#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <cstring>

#include "app/sinLinkHeader.h"
#include "game/skills/SkillSub.h"
#include "game/world/field.h" // 박재원 - 부스터 아이템 사용장소를 설정하기 위해
namespace
{
constexpr int SkillTooltipPadding = 16;
constexpr int SkillTooltipValueGap = 8;

int SkillTextWidth(HDC dc, const char* text, int length)
{
    SIZE size{};
    GetTextExtentPoint32(dc, text, length, &size);
    return static_cast<int>(size.cx);
}

int SkillTooltipContentWidth(HDC dc, const char* labels, const char* values)
{
    int width = 0;
    int row = 0;
    while (*labels && *values)
    {
        const char* labelEnd = std::strchr(labels, '\r');
        const char* valueEnd = std::strchr(values, '\r');
        if (!labelEnd || !valueEnd) break;
        SelectObject(dc, row == 0 ? sinBoldFont : sinFont);
        int rowWidth = SkillTextWidth(dc, labels, static_cast<int>(labelEnd - labels));
        if (valueEnd != values)
            rowWidth += SkillTooltipValueGap + 1 +
                SkillTextWidth(dc, values, static_cast<int>(valueEnd - values));
        width = std::max(width, rowWidth);
        labels = labelEnd + 1;
        values = valueEnd + 1;
        ++row;
    }
    return width;
}
}

/*----------------------------------------------------------------------------*
*								전역변수 			
*-----------------------------------------------------------------------------*/	

cSKILL	cSkill;
sUSESKILL sinSkill;
sSKILL  *pUseSkill;			//사용하기전에 값을 셋팅해준다 
sSKILL  ContinueSkill[10];	//지속적으로 사용되는 스킬 
sSKILL  TempContinueSkill[10];	//지속적으로 사용되는 스킬 
int SkillCountTime2[SIN_MAX_USE_SKILL] = {};
int ContinueSkillMouseIndex = 0;

JOB_DATA_CODE *sinJobList;

sSKILL *pMasterSkill;  //스킬 습득 포인터 

sSKILLPASSIVE sSkillPassive; //캐릭터에 저장되는 패시브 스킬 

/////////////
int ShowSkillUpInfo = 0;     //메세지 박스와 함께 스킬정보를 보여준다 
int  SkillMasterOkFlag[2] = {0,0};
int  SkillMasterFlag = 0;    //NPC한테 스킬 을 배우고자 한다 

int SkillMasteryShowFlag = 0;		//숙련도를 표시한다 
char szUseSkillMastery[32];			//스킬 숙련도 
POINT UseSkillMasteryPosi = {0,0};	//숙련도 표시 포지션 

int MatForceOrb[12] = {0};

// 박재원 - 빌링 매직 포스
int MatBillingMagicForceOrb[3] = {0};

// 박재원 - 부스터 아이템
int Mat_BoosterItem[9] = {0};

// 장별 - 스킬 딜레이
int nMat_SkillDelayItem[3] = {0};

int MatQuestTimer = 0;

/////////////스킬 정보  보여주기 

POINT SkillUpInfo = { 13,21};       //스킬 정보 보여주기 
POINT SkillUpInfoPosi= { 90,100};

////////////
int     SkillInfoLineCnt = 0;

int     SkillInfoShowFlag = 0;
POINT	SkillInfoBoxPosi  = {0,0};
POINT   SkillInfoTextPosi = {0,0};
POINT   SkillBoxSize = {0,0};


char    szSkillInfoBuff[5000];
char    szSkillMasterInfoBuff[5000];

char    szSkillInfoBuff2[5000];
char    szSkillMasterInfoBuff2[5000];


int     SkillDocLineCnt[6] = {0,0,0,0,0,0};
int     SkillUseWeaponClass = 0;
int     NextSkillLevelLine = 0;
/////////////

int ShowSkillClose = 0; //닫기 버튼 플랙 
int SkillButtonIndex = 0;
int Skill4ButtonIndex = 0;

int DownButtonUseShorKey = 0 ; //단축키를 설정했을때는 스킬을 정션하지 않는다 

int DownButtonIndex  = 0;  //버튼을 누르는 효과를 주기위한 인덱스 
int LDownButtonIndex = 0;  //왼쪽 버튼 
int RDownButtonIndex = 0;  //오른쪽 버튼 

DWORD sinSkillBoxColor = RGBA_MAKE( 0,0,132,128 ); 

int ChangeJobSkillPlus = 0;
int UseSkillIndex[2] = {0,0}; //왼쪽 오른쪽 

int SelectInterSkill = 0;

/////////////////미니 Define
#define	NORMAL_SKILL_INDEX		14

#define SIN_MOUSE_POSI_LEFT		1
#define SIN_MOUSE_POSI_RIGHT	2

/////////////////

///////////////// 스킬 아이콘 
int   SkillIconIndex[10] = {0,0,0,0,0,0,0,0,0,0};
POINT SkillIconPosi = {0,0};
int   SkillInconCnt = 0;



DWORD ClearSkillCODE = 0; //초기화될 스킬이 있나없나 
POINT ClearSkillButtonPosi = {0,0}; //스킬 초기화 버튼 위치 

int SetT_Of_ValhallaFlag = 0;
int SetT_Of_ValhallaFlag2 = 0; //순서때문에 플렉하나를 더둔다
int SetT_Of_ValhallaLV = 0;    //시전자의 레벨

int SetH_Of_ValhallaLV = 0;    //시전자의 레벨
int SetT_Of_ValhallaPOINT = 0; //시전자의 트라이엄프 오브 발할라포인트
 
int MatCircleIcon = 0;

sSKILL_INFO sSkill_Info[SIN_MAX_SKILL] = {

#include "game/skills/sinSkill_Info.h"
#include "game/economy/Fees.h"

};

//스킬 세부사항 
sSKILL sSkill[SIN_MAX_SKILL] = {
	
	//스킬 이름            스킬 코드          요구레벨   버튼 파일네임 
	{"노멀어택 "		,SKILL_NORMAL_ATTACK	,"Skill_Normal",},	 		

	//////////////메카닉 계열
	{"익스트림쉴드"		,SKILL_EXTREME_SHIELD	,"TM10 Ex_shield","Mc1_E_SHIELD.tga"},	 	
	{"메카닉범"			,SKILL_MECHANIC_BOMB	,"TM12 M_bomb"},
	{"포이즌 어트리뷰트",SKILL_POISON_ATTRIBUTE ,"TM14 P_attribute"},
	{"피지컬 업솝"		,SKILL_PHYSICAL_ABSORB	,"TM17 Ph_absorb","Mc1_P_ABSORB.tga"},

	{"라운드 임펙트"	,SKILL_GREAT_SMASH		,"TM20 G_Smash"},
	{"맥시마이즈 "		,SKILL_MAXIMIZE			,"TM23 Maximize","Mc2_MAXIMIZE.tga"},
	{"오토메이션"		,SKILL_AUTOMATION		,"TM26 Automation","Mc2_AUTOMATION.tga"},
	{"스파크"			,SKILL_SPARK			,"TM30 Spark"},

	{"메탈 아머"		,SKILL_METAL_ARMOR		,"TM40 M_Armor","Mc3_M_ARMOR.tga"},
	{"그랜드 스메쉬"	,SKILL_GRAND_SMASH		,"TM43 Grand_Smash"},
	{"메카닉 웨펀"		,SKILL_MECHANIC_WEAPON	,"TM44 M_Weapon"},
	{"스파트 쉴드"		,SKILL_SPARK_SHIELD		,"TM50 S_Shield","Mc3_S_SHIELD.tga"},

	//4차 스킬
	{"임플레이션"		,SKILL_IMPULSION		,"TM60 Impulsion"},
	{"컴플레이션"		,SKILL_COMPULSION		,"TM63 Compulsion","Mc4_COMPULSION.tga"},
	{"메네틱 피어"		,SKILL_MAGNETIC_SPHERE	,"TM66 M_Sphere","Mc4_M_SPHERE.tga"},
	{"메탈 골렘"		,SKILL_METAL_GOLEM		,"TM70 M_Golem","Mc4_M_GOLEM.tga"},
	{"Land Mining"		,SKILL_LAND_MINING	,"TM80 landminning"},
	{"Hyper Sonic"		,SKILL_HYPER_SONIC	,"TM83 H_Sonic","Me5_H_Sonic.tga"},
	{"Rolling Smash"		,SKILL_ROLLING_SMASH	,"TM86 R_Smash"},
	{"Power Enhancement"		,SKILL_POWER_ENHANCEMENT	,"TM90 P_Enhence","Me5_P_Enhence.tga"},

	////////////// 파이터 계열
	{"배틀 마스터리"	,SKILL_MELEE_MASTERY	,"TF10 M_mastery"},
	{"파이터 어트리뷰트",SKILL_FIRE_ATTRIBUTE	,"TF12 F_attribute"},
	{"레이빙"			,SKILL_RAVING			,"TF14 raving"},
	{"임팩트"			,SKILL_IMPACT			,"TF17 impact"},

	{"트리플 임팩트"	,SKILL_TRIPLE_IMPACT	,"TF20 T_Impact"},
	{"부루틀 스윙"		,SKILL_BRUTAL_SWING		,"TF23 B_Swing"},
	{"로어"				,SKILL_ROAR				,"TF26 Roar"},
	{"레이지오브 제크람",SKILL_RAGE_OF_ZECRAM	,"TF30 R_Zecram"},

	{"컨센트레이션"		,SKILL_CONCENTRATION	,"TF40 Concentration","Ft3_CONCENTRATION.tga"},
	{"어벤징 크래쉬"	,SKILL_AVANGING_CRASH	,"TF43 A_Crash"},
	{"스위프엑스"		,SKILL_SWIFT_AXE		,"TF46 S_Axe","Ft3_S_AXE.tga"},
	{"본 크래쉬"		,SKILL_BONE_CRASH		,"TF50 B_Crash"},

	//4차 스킬
	{"디스토리어"		,SKILL_DETORYER		    ,"TF60 Destoryer"},
	{"버서커"		    ,SKILL_BERSERKER		,"TF63 Berserker","Ft4_BERSERKER.tga"},
	{"싸이클론 스파이크",SKILL_CYCLONE_STRIKE	,"TF66 C_Strike"},
	{"부스트 헬스"		,SKILL_BOOST_HEALTH		,"TF70 B_Health"},
	{"Down Hit"		,SKILL_DOWN_HIT	,"TF80 D_Hit"},
	{"Power Dash"		,SKILL_POWER_DASH	,"TF83 P_Dash"},
	{"Mortal Blow"		,SKILL_MORTAL_BLOW	,"TF86 M_Blow"},
	{"Bloody Berserker"		,SKILL_BLOODY_BERSERKER	,"TF90 B_Berserker","Ft5_B_Berserker.tga"},

	////////////// 파이크맨 계열 
	{"파이크윈드"   	,SKILL_PIKE_WIND		,"TP10 P_wind"},
	{"아이스 어트리뷰트",SKILL_ICE_ATTRIBUTE	,"TP12 I_attribute"},
	{"크리티컬 힛"		,SKILL_CRITICAL_HIT		,"TP14 Cri_hit"},
	{"점핑크래쉬"		,SKILL_JUMPING_CRASH	,"TP17 J_Crash"},

	{"그라운드파이크"	,SKILL_GROUND_PIKE		,"TP20 G_Pike"},
	{"토네이도"			,SKILL_TORNADO			,"TP23 Tornado"},
	{"웨펀디펜스마스터리",SKILL_WEAPONE_DEFENCE_MASTERY	,"TP26 W_D_Mastery"},
	{"익스펜션" 		,SKILL_EXPANSION		,"TP30 Expasion"},

	{"베놈 스피어"		,SKILL_VENOM_SPEAR		,"TP40 V_Spear"},
	{"블레이드오브블레이즈",SKILL_VANISH        ,"TP43 Vanish","Pk3_VANISH.tga"},
	{"샤프마스터리"		,SKILL_CRITICAL_MASTERY	,"TP46 C_Mastery"},
	{"체인랜스" 		,SKILL_CHAIN_LANCE		,"TP50 C_Lance"},

	//4차 스킬
	{"어쌔신 아이"		,SKILL_ASSASSIN_EYE		,"TP60 A_Eye","Pk4_A_EYE.tga"},
	{"차징 스트라이크"	,SKILL_CHARGING_STRIKE	,"TP63 C_Strike"},
	{"베이그"           ,SKILL_VAGUE	        ,"TP66 Vague","Pk4_VAGUE.tga"},
	{"새됴우 마스터"	,SKILL_SHADOW_MASTER	,"TP70 S_Master"},
	{"Dancing Reaper"		,SKILL_DANCING_REAPER	,"TP80 D_Reaper"},
	{"Final Spear"		,SKILL_FINAL_SPEAR	,"TP83 F_Spear"},
	{"Amplified"		,SKILL_AMPLIFIED	,"TP86 Amplified","Pk5_Amplified.tga"},
	{"Side Spin Attack"		,SKILL_SIDE_SPIN_ATTACK	,"TP90 SS_Attack"},

	////////////// 아처 계열 
	{"스카웃 호크"		,SKILL_SCOUT_HAWK		,"TA10 S_hawk","Ac1_S_HAWK.tga"},
	{"슈팅 마스터리"	,SKILL_SHOOTING_MASTERY	,"TA12 S_mastery"},
	{"윈드 애로우"		,SKILL_WIND_ARROW		,"TA14 W_arrow"},
	{"퍼펙트 에임"		,SKILL_PERFECT_AIM		,"TA17 P_aim"},

	{"디온스 아이"		,SKILL_DIONS_EYE		,"TA20 D_Eye"},
	{"팔콘"				,SKILL_FALCON			,"TA23 Falcon","Ac2_FALCON.tga"},
	{"애로우 오브레이지",SKILL_ARROW_OF_RAGE	,"TA26 A_Rage"},
	{"아발란체"			,SKILL_AVALANCHE		,"TA30 Avalanchie"},

	{"엘레멘탈샷"		,SKILL_ELEMENTAL_SHOT	,"TA40 E_Shot"},
	{"골든팔콘"			,SKILL_GOLDEN_FALCON	,"TA43 G_Falcon","Ac3_G_FALCON.tga"},
	{"범 샷"			,SKILL_BOMB_SHOT		,"TA46 B_Shot"},
	{"퍼포레이션"		,SKILL_PERFORATION		,"TA50 Perforation"},

	//4차 스킬
	{"리콜 울버린"		  ,SKILL_RECALL_WOLVERIN	,"TA60 R_Wolverin","Ac4_R_WOLVERIN.tga"},
	{"이베이션 마스터리"  ,SKILL_EVASION_MASTERY	,"TA63 E_Mastery"},
	{"피닉스 샷"          ,SKILL_PHOENIX_SHOT	    ,"TA66 P_Shot"},
	{"포스 오브 내츄럴"	  ,SKILL_FORCE_OF_NATURE	,"TA70 F_O_Nature","Ac4_F_O_NATURE.tga"},
	{"Evade Shot"		,SKILL_EVADE_SHOT	,"TA80 E_Shot"},
	{"Thunder Roop"		,SKILL_THUNDER_ROOP	,"TA83 S_Rope"},
	{"Nature Splash"		,SKILL_NATURE_SPLASH	,"TA86 N_Splash"},
	{"Circle Trap"		,SKILL_CIRCLE_TRAP	,"TA90 C_Trap"},


	///////////////// 나이트
	{"스워스블레스트"	,SKILL_SWORD_BLAST	    ,"MN10 S_Blast"},
	{"홀리 바디"		,SKILL_HOLY_BODY		,"MN12 H_Body","Kt1_H_BODY.tga"},
	{"피지컬트레이닝"	,SKILL_PHYSICAL_TRANING ,"MN14 P_Traning"},
	{"떠블 크래쉬"   	,SKILL_DOUBLE_CRASH     ,"MN17 D_Crash"},

	{"홀리 밸러"	    ,SKILL_HOLY_VALOR       ,"MN20 H_Valor","Kt2_H_VALOR.tga"},
	{"브랜디쉬"	        ,SKILL_BRANDISH         ,"MN23 Brandish"},
	{"피어싱"	        ,SKILL_PIERCING         ,"MN26 Piercing"},
	{"드레스틱 스피릿"	,SKILL_DRASTIC_SPIRIT   ,"MN30 D_Spirit","Kt2_D_SPIRIT.tga"},

	{"프레임 브랜디쉬"	,SKILL_SWORD_MASTERY   ,"MN40 S_Mastery"},
	{"디바인인홀레이션" ,SKILL_DIVINE_INHALATION,"MN43 D_Inhalation","Kt3_D_INHALATION.tga"},
	{"홀리인캔테이션"	,SKILL_HOLY_INCANTATION ,"MN46 H_Incantation"},
	{"그랜드 크로스"	,SKILL_GRAND_CROSS		,"MN50 G_Cross"},

	//4차 스킬
	{"스워드 오브 저스틱스"	,SKILL_SWORD_OF_JUSTICE	,"MN60 S_O_Justice"},
	{"갓들리 쉴드"			,SKILL_GODLY_SHIELD		,"MN63 G_Shield","Kt4_G_SHIELD.tga"},
	{"갓 블레스"            ,SKILL_GOD_BLESS	    ,"MN66 G_Bless","Kt4_G_BLESS.tga"},
	{"디바인 피어싱"		,SKILL_DIVINE_PIERCING	,"MN70 D_Piercing"},
	{"Soul Breaker"		,SKILL_SOUL_BREAKER	,"MN80 S_Breaker"},
	{"Crescent Moon"		,SKILL_CRESCENT_MOON	,"MN83 C_Moon"},
	{"Saint Blade"		,SKILL_SAINT_BLADE	,"MN86 S_Blade"},
	{"Holy Benedic"		,SKILL_HOLY_BENEDIC	,"MN90 H_Benedic","Kn5_H_Benedic.tga"},
	


	///////////////// 아틀란타
	{"쉴드 스트라이크"	,SKILL_SHIELD_STRIKE	,"MA10 S_Strike"},
	{"파리나 "			,SKILL_FARINA			,"MA12 Farina"},
	{"드로잉마스터리"	,SKILL_THROWING_MASTERY ,"MA14 T_Mastery"},
	{"비거 스피어"	    ,SKILL_VIGOR_SPEAR      ,"MA17 V_Spear"},

	{"윈디"	            ,SKILL_WINDY            ,"MA20 Windy","At2_WINDY.tga"},
	{"트위스트 재블린"	,SKILL_TWIST_JAVELIN    ,"MA23 T_Javelin"},
	{"소울 썩커"	    ,SKILL_SOUL_SUCKER      ,"MA26 S_Sucker"},
	{"파이어 재블린"	,SKILL_FIRE_JAVELIN     ,"MA30 F_Javelin"},

	{"스플릿 자벨린"	,SKILL_SPLIT_JAVELIN         ,"MA40 Split_Javelin"},
	{"트라이엄프오브발할라",SKILL_TRIUMPH_OF_VALHALLA,"MA43 T_Of_Valhalla","At3_T_O_VALHALLA.tga"},
	{"라이트닝재블린"	,SKILL_LIGHTNING_JAVELIN     ,"MA46 L_Javelin"},
	{"스톰 재블린"		,SKILL_STORM_JAVELIN         ,"MA50 Storm_Javelin"},

	//4차 스킬
	{"헬 오브 발할라"		,SKILL_HALL_OF_VALHALLA ,"MA60 H_O_Valhalla","At4_H_O_VALHALLA.tga"},
	{"엑스 라지"			,SKILL_X_RAGE		    ,"MA63 X_Rage"},
	{"프로스트 재블린"      ,SKILL_FROST_JAVELIN	,"MA66 F_Javelin","At4_F_JAVELIN.tga"},
	{"벤첸"					,SKILL_VENGEANCE		,"MA70 Vengeance"},
	{"Talaria"		,SKILL_TALARIA	,"MA80 Talaria","At5_Talaria.tga"},
	{"Galaxy Coup"		,SKILL_GALAXY_COUP	,"MA83 G_Coup"},
	{"Summon Arcuda"		,SKILL_SUMMON_ARCUDA	,"MA86 S_Arcuda","At5_S_Arcuda.tga"},
	{"Snippy Fear"		,SKILL_SNIPPY_FEAR	,"MA90 S_Fear"},


	///////////////// 프리스티스
	{"힐링"				,SKILL_HEALING			,"MP10 Healing"},
	{"홀리볼트 "		,SKILL_HOLY_BOLT		,"MP12 HolyBolt"},
	{"멀티스파크"		,SKILL_MULTISPARK		,"MP14 M_Spark"},
	{"홀리마인드"	    ,SKILL_HOLY_MIND	    ,"MP17 HolyMind"},

	{"메디테이션"	    ,SKILL_MEDITATION	    ,"MP20 Meditation"},
	{"디바인라이트닝"	,SKILL_DIVINE_LIGHTNING ,"MP23 D_Lightning"},
	{"홀리 리플렉션"	,SKILL_HOLY_REFLECTION	,"MP26 H_Reflection","Pr2_H_REFLECTION.tga"},
	{"그레이트 힐링"	,SKILL_GRAND_HEALING	,"MP30 G_Healing"},

	{"비거 볼"		    ,SKILL_VIGOR_BALL	    ,"MP40 V_Ball"},
	{"리저렉션"			,SKILL_RESURRECTION		,"MP43 Resurrection"},
	{"익스팅션"			,SKILL_EXTINCTION		,"MP46 Extinction"},
	{"버츄얼 라이프"	,SKILL_VIRTUAL_LIFE		,"MP50 V_Life","Pr3_V_LIFE.tga"},

	//4차 스킬
	{"글래셔 스파이크"	 ,SKILL_GLACIAL_SPIKE	  ,"MP60 G_Spike"},
	{"리제너레이션 필드" ,SKILL_REGENERATION_FIELD,"MP63 R_Field","Pr4_R_FIELD.tga"},
	{"체인 라이트닝"     ,SKILL_CHAIN_LIGHTNING	  ,"MP66 C_Lightning"},
	{"서몬 뮤스펠"		 ,SKILL_SUMMON_MUSPELL	  ,"MP70 S_Muspell","Pr4_S_MUSPELL.tga"},
	{"Spirit Impact"		,SKILL_SPIRIT_IMPACT	,"MP80 S_Impact"},
	{"Piercing Ice"		,SKILL_PIERCING_ICE	,"MP83 P_Ice"},
	{"Summon Ramiel"		,SKILL_SUMMON_RAMIEL	,"MP86 S_Ramiel","Pr5_S_Ramiel.tga"},
	{"Blessing Krishna"		,SKILL_BLESSING_KRISHNA	,"MP90 B_Krishna","Pr5_B_Krishna.tga"},



	///////////////// 메지션
	{"어고니"			,SKILL_AGONY			,"MM10 Agony"},
	{"파이어볼트 "		,SKILL_FIRE_BOLT		,"MM12 FireBolt"},
	{"제니쓰"			,SKILL_ZENITH			,"MM14 Zenith","Mg1_ZENITH.tga"},
	{"파이어볼"			,SKILL_FIRE_BALL	    ,"MM17 FireBall"},

	{"맨탈 마스터리"	,SKILL_MENTAL_MASTERY   ,"MM20 M_Mastery"},
	{"콜룸오브워터"		,SKILL_WATORNADO	    ,"MM23 Watornado"},
	{"인챈트 웨폰"		,SKILL_ENCHANT_WEAPON	,"MM26 E_Weapon","Mg2_E_WEAPON.tga"},
	{"데드레이"			,SKILL_DEAD_RAY  	    ,"MM30 D_Ray"},

	{"에너지 쉴드"		,SKILL_ENERGY_SHIELD    ,"MM40 E_Shield","Mg3_E_SHIELD.tga"},
	{"다이아스트로피즘"	,SKILL_DIASTROPHISM	    ,"MM43 Diastrophism"},
	{"스피릿 엘레멘탈"	,SKILL_SPIRIT_ELEMENTAL	,"MM46 S_Elemental","Mg3_S_ELEMENTAL.tga"},
	{"댄싱스워드"		,SKILL_DANCING_SWORD  	,"MM50 D_Sword","Mg3_D_SWORD.tga"},

	//4차 스킬
	{"파이어 엘레멘탈"	,SKILL_FIRE_ELEMENTAL	,"MM60 F_Elemental","Mg4_F_ELEMENTAL.tga"},
	{"플라임 웨이브"    ,SKILL_FLAME_WAVE		,"MM63 F_Wave"},
	{"디스트록션"       ,SKILL_DISTORTION	    ,"MM66 Distortion","Mg4_DISTORTION.tga"},
	{"메테오"		    ,SKILL_M_METEO		    ,"MM70 Meteo"},
	{"Silraphim"		,SKILL_SILRAPHIM	,"MM80 Silraphim"},
	{"Vis Tenus"		,SKILL_VIS_TENUS	,"MM83 V_Tenus"},
	{"Prima Ignis"		,SKILL_PRIMA_IGNIS	,"MM86 P_Ignis"},
	{"Third Anima"		,SKILL_THIRD_ANIMA	,"MM90 T_Anima","Ma5_T_Anima.tga"},

	// Assassin
	{"Stinger"		,SKILL_STINGER	,"TA10 Stingger"},
	{"Running Hit"		,SKILL_RUNNING_HIT	,"TA12 R_Hit"},
	{"Dagger Mastery"		,SKILL_DAGGER_MASTERY	,"TA14 D_Mastery"},
	{"Wisp"		,SKILL_WISP	,"TA17 Wisp","As1_WISP.tga"},
	{"Venom Talon"		,SKILL_VENOM_TALON	,"TA20 V_Throne"},
	{"Alas"		,SKILL_ALAS	,"TA23 Alas","As2_ALAS.tga"},
	{"Soul Shock"		,SKILL_SOUL_SHOCK	,"TA26 S_Shock"},
	{"Attack Mastery"		,SKILL_ATTACK_MASTERY	,"TA30 A_Mastery"},
	{"Sore Sword"		,SKILL_SORE_SWORD	,"TA40 S_Sword"},
	{"Beat Up"		,SKILL_BEAT_UP	,"TA43 B_Up"},
	{"Inpes"		,SKILL_INPES	,"TA46 Inpes","As3_INPES.tga"},
	{"Blind"		,SKILL_BLIND	,"TA50 Blind","As3_BLIND.tga"},
	{"Frost Wind"		,SKILL_FROST_WIND	,"TA60 F_Wind"},
	{"Fatal Mastery"		,SKILL_FATAL_MASTERY	,"TA63 F_Mastery"},
	{"Pollution"		,SKILL_POLLUTION	,"TA66 Polluted"},
	{"Pasting Shadow"		,SKILL_PASTING_SHADOW	,"TA70 P_Shadow"},
	{"Shadow Bomb"		,SKILL_SHADOW_BOMB	,"TS80 J_Bomb"},
	{"Rising Slash"		,SKILL_RISING_SLASH	,"TS83 R_Slash"},
	{"Violent Stab"		,SKILL_VIOLENT_STAB	,"TS86 V_Stab"},
	{"Storm"		,SKILL_STORM	,"TS90 Storm"},

	// Shaman
	{"Dark Bolt"		,SKILL_DARK_BOLT	,"MS10 Darkbolt"},
	{"Dark Wave"		,SKILL_DARK_WAVE	,"MS12 Darkwave"},
	{"Curse Lazy"		,SKILL_CURSE_LAZY	,"MS14 Curselazy"},
	{"Inner Peace"		,SKILL_INNER_PEACE	,"MS17 I_peace"},
	{"Spiritual Flare"		,SKILL_SPIRITUAL_FLARE	,"MS20 S_Flare"},
	{"Soul Manacle"		,SKILL_SOUL_MANACLE	,"MS23 S_Manacle"},
	{"Chasing Hunt"		,SKILL_CHASING_HUNT	,"MS26 C_Hunt"},
	{"Advent Migal"		,SKILL_ADVENT_MIGAL	,"MS30 A_Migal","Sh2_A_MIGAL.tga"},
	{"Rain Maker"		,SKILL_RAIN_MAKER	,"MS40 R_Maker","Sh3_R_MAKER.tga"},
	{"Land Of Ghost"		,SKILL_LAND_OF_GHOST	,"MS43 L_Ghost"},
	{"Haunt"		,SKILL_HAUNT	,"MS46 Haunt"},
	{"Scratch"		,SKILL_SCRATCH	,"MS50 Scratch"},
	{"Recall BloodyKnight"		,SKILL_RECALL_BLOODYKNIGHT	,"MS60 R_Knight","Sh4_R_KNIGHT.tga"},
	{"Judgement"		,SKILL_JUDGEMENT	,"MS63 Judge"},
	{"Advent Midranda"		,SKILL_ADVENT_MIDRANDA	,"MS66 A_Midranda","Sh4_A_MIDRANDA.tga"},
	{"Mourning Of Pray"		,SKILL_MOURNING_OF_PRAY	,"MS70 M_pray"},
	{"Creed"		,SKILL_CREED	,"MS80 Creed","Sh5_CREED.tga"},
	{"Press Of Deity"		,SKILL_PRESS_OF_DEITY	,"MS83 P_Deity"},
	{"Ghostly Nail"		,SKILL_GHOSTLY_NAIL	,"MS86 G_Nail"},
	{"High Regeneration"		,SKILL_HIGH_REGENERATION	,"MS90 H_Regene"},

	// Martial Artist
	{"Low Kick"		,SKILL_LOW_KICK	,"TMA10 Lowkick"},
	{"Strength Mastery"		,SKILL_STRENGTH_MASTERY	,"TMA12 S_Mastery"},
	{"Double Backspin Blow"		,SKILL_DOUBLE_BACKSPIN_BLOW	,"TMA14 DBBlow"},
	{"Hyper Punch"		,SKILL_HYPER_PUNCH	,"TMA17 H_Straight"},
	{"Rage"		,SKILL_RAGE	,"TMA20 Rage Up","Ma2_RAGEUP.tga"},
	{"Twister Kick"		,SKILL_TWISTER_KICK	,"TMA23 Patriot"},
	{"Elbow Rush"		,SKILL_ELBOW_RUSH	,"TMA26 R_Elbow"},
	{"Stamina Mastery"		,SKILL_STAMINA_MASTERY	,"TMA30 S_Mastery"},
	{"Deep Breath"		,SKILL_DEEP_BREATH	,"TMA40 I_Bulkup","Ma3_InstantBulkUp.tga"},
	{"Tiger Cannon"		,SKILL_TIGER_CANNON	,"TMA43 T_Cannon"},
	{"War Cry"		,SKILL_WAR_CRY	,"TMA46 War Cry"},
	{"Leap Smash"		,SKILL_LEAP_SMASH	,"TMA50 J_Heelkick"},
	{"Barrage"		,SKILL_BARRAGE	,"TMA60 Combination"},
	{"Nerves of Steel"		,SKILL_NERVES_OF_STEEL	,"TMA63 Steelers","Ma4_Steelers.tga"},
	{"Shoulder Charge"		,SKILL_SHOULDER_CHARGE	,"TMA66 B_Check"},
	{"Typhoon Kick"		,SKILL_TYPHOON_KICK	,"TMA70 Typhoon"},
	{"Defense Mastery"		,SKILL_DEFENSE_MASTERY	,"TMA80 D_Mastery"},
	{"Hunting Hawk"		,SKILL_HUNTING_HAWK	,"TMA83 H_Hawk"},
	{"Line Break"		,SKILL_LINE_BREAK	,"TMA86 L_Breaking"},
	{"Hard Training"		,SKILL_HARD_TRAINING	,"TMA90 H_Training","Ma5_HardTraining.tga"},

	//공성전 클랜 스킬
	{"흡수력 상승"	    ,CLANSKILL_ABSORB	 ,"","wa1-1.tga"},
	{"공격력 상승"      ,CLANSKILL_ATTACK	 ,"","wa1-3.tga"},
	{"회피율 상승"      ,CLANSKILL_EVASION	 ,"","wa1-2.tga"},

	//공성전 아이템 스킬
	{"아타나시아"			 ,SCROLL_INVULNERABILITY	 ,"","S_Ath.tga"},
	{"데들리 에지"			 ,SCROLL_CRITICAL            ,"","S_Dea.tga"},
	{"어베일 오브 이베이드"	 ,SCROLL_EVASION	         ,"","S_Eva.tga"},
	{"디파이언스 스톤"		 ,STONE_R_FIRECRYTAL	     ,"","F_C_M.tga"},
	{"디파이언스 스톤"		 ,STONE_R_ICECRYTAL	         ,"","I_C_M.tga"},
	{"디파이언스 스톤"	     ,STONE_R_LINGHTINGCRYTAL    ,"","L_C_M.tga"},
	{"마이트 스톤"			 ,STONE_A_FIGHTER		     ,"","Ft_R.tga"},
	{"마이트 스톤"			 ,STONE_A_MECHANICIAN	     ,"","Mc_R.tga"},
	{"마이트 스톤"			 ,STONE_A_PIKEMAN		     ,"","Pk_R.tga"},
	{"마이트 스톤"	         ,STONE_A_ARCHER			 ,"","Ac_R.tga"},
	{"마이트 스톤"           ,STONE_A_KNIGHT			 ,"","Kt_R.tga"},
	{"마이트 스톤"           ,STONE_A_ATALANTA		     ,"","At_R.tga"},
	{"마이트 스톤"           ,STONE_A_MAGICIAN		     ,"","Mg_R.tga"},
	{"마이트 스톤"           ,STONE_A_PRIESTESS		     ,"","Pt_R.tga"},

	{"이터널 라이프"	     ,SCROLL_P_INVULNERABILITY	 ,"","S_Ath.tga"},
	{"페이틀 에지"			 ,SCROLL_P_CRITICAL          ,"","S_Dea.tga"},
	{"어버트 스크롤"	     ,SCROLL_P_EVASION	         ,"","S_Eva.tga"},

	// 박재원 - 부스터 아이템(생명력, 기력, 근력)
	{"생명력 부스터",		BOOSTER_ITEM_LIFE,			"",		"Booster_01.tga"},
	{"기력 부스터",			BOOSTER_ITEM_MANA,			"",		"Booster_02.tga"},
	{"근력 부스터",			BOOSTER_ITEM_STAMINA,		"",		"Booster_03.tga"},

	// 장별 - 스킬 딜레이
	{"스킬 딜레이",			SKILLDELAY_ITEM_LIFE,			"",		"Booster_01.tga"},

};


//스킬 창 박스 위치 정보 
sSKILLBOX	sSkillBox[SIN_MAX_SKILLBOX] = {
	{{142,537,142+49,537+46}},							//노말 

	{{27-10,502,27+49-10,502+46},{27+47-10,502+5,27+47+5-10,502+40}},		//1단계
	{{67-10,546,67+49-10,546+46},{67+47-10,546+5,67+47+5-10,546+40}},
	{{77-10,466,77+49-10,466+46},{77+47-10,466+5,77+47+5-10,466+40}},
	{{137-10,476,137+49-10,476+46},{137+47-10,476+5,137+47+5-10,476+40}},

	{{212-15,466,212+49-15,466+46},{212+47-15,466+5,212+47+5-15,466+40}},	//2단계
	{{232-15,516,232+49-15,516+46},{232+47-15,516+5,232+47+5-15,516+40}},
	{{272-15,466,272+49-15,466+46},{272+47-15,466+5,272+47+5-15,466+40}},
	{{332,466,332+49,466+46},{332+47,466+5,332+47+5,466+40}},

	{{402,476,402+49, 476+46},{402+47,476+5,402+47+5,476+40}},	//3단계
	{{472,456,472+49, 456+46},{472+47,456+5,472+47+5,456+40}},
	{{512,506,512+49, 506+46},{512+47,506+5,512+47+5,506+40}},
	{{532,456,532+49, 456+46},{532+47,456+5,532+47+5,456+40}},

	{{602,481,602+49, 481+46},{602+47,481+5,602+47+5,481+40}},	//4단계
	{{662,511,662+49, 511+46},{662+47,511+5,662+47+5,511+40}},
	{{681,461,681+49, 461+46},{681+47,461+5,681+47+5,461+40}},
	{{722,511,722+49, 511+46},{722+47,511+5,722+47+5,511+40}},
	{{27-10,502,27+49-10,502+46},{27+47-10,502+5,27+47+5-10,502+40}},	//5th tier (page 2)
	{{67-10,546,67+49-10,546+46},{67+47-10,546+5,67+47+5-10,546+40}},
	{{77-10,466,77+49-10,466+46},{77+47-10,466+5,77+47+5-10,466+40}},
	{{137-10,476,137+49-10,476+46},{137+47-10,476+5,137+47+5-10,476+40}},
};

sSKILLBOX sLeftRightSkill[2] = {
	{{349,541,349+49,541+46},{349,558,349+5,558+35}},  //스킬 왼쪽 
	{{401+2,541,401+49,541+46},{446,558,446+5,558+35}},  //스킬 오른쪽 

};

int SkillTitle[SKILL_TIER_COUNT][2] = {
	{85,438-4},
	{280,438-4},
	{470,438-9},
	{675,438-4},
	{85,438-4},

};
//스킬 메인=======================================
UiImageHandle	lpSkillMain;
UiImageHandle	lpSkillMain2; //스킬 메인2
//스킬 메인버튼
UiImageHandle    lpSkillMainLeftB;
UiImageHandle    lpSkillMainRightB;

int SkillMain2OpenFlag   = 0;        //스킬 메인 flag
int SkillMain2ButtonFlag[2] = {0,0};

// Page 2 of the skill window holds the fifth tier; page 1 tiers 1-4. Both show the normal attack.
static bool IsSkillSlotOnShownPage( int slot )
{
	return slot==0 || ( slot>=TIER5_SKILL_FIRST_SLOT )==( SkillMain2OpenFlag!=0 );
}
//================================================


//4차 스킬 마스터flag
int Skill4MasterFlag=0;




int MonsterDamageLine = 0;
int ChainDamageLine   = 0;
int MatSkillIconBackGround   = 0;
/*----------------------------------------------------------------------------*
*							클래스 초기, 종료 
*-----------------------------------------------------------------------------*/	
cSKILL::cSKILL()
{
	memset(&ContinueSkill,0,sizeof(sSKILL)*10); //지속 사용스킬 초기화 

}
cSKILL::~cSKILL()
{

}
/*----------------------------------------------------------------------------*
*							     초기화 
*-----------------------------------------------------------------------------*/	
void cSKILL::Init()
{
	
	char *FilePath = "Image\\SinImage\\skill\\keep\\";
	char szFilePath[128];
	for(int j = 0 ; j < SIN_MAX_SKILL; j++){
		if(sSkill[j].IconName){
			std::snprintf(szFilePath, Priston::Text::Capacity(szFilePath),"%s%s",FilePath,sSkill[j].IconName); 
			sSkill[j].MatIcon =  CreateTextureMaterial( szFilePath , 0, 0, 0,0, SMMAT_BLEND_ALPHA );

		}
	}


	//MatSkill[0] =  CreateTextureMaterial( "Image\\SinImage\\Skill\\Skill-1.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	//MatSkill[1] =  CreateTextureMaterial( "Image\\SinImage\\Skill\\Skill-2.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	//MatSkill[2] =  CreateTextureMaterial( "Image\\SinImage\\Skill\\Skill-3.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	//MatSkill[3] =  CreateTextureMaterial( "Image\\SinImage\\Skill\\Skill-4.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );

	MatCircleIcon = CreateTextureMaterial( "Image\\SinImage\\Skill\\keep\\GA_Mon.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );;
	MatSkillIconBackGround = CreateTextureMaterial( "Image\\SinImage\\Skill\\keep\\GA_.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );;

	SearchUseSkill(); //현재 사용할수 있는 캐릭터의 스킬을 찾는다 
	Load();

	//기본공격을 셋팅한다 
	sinSkill.pLeftSkill = &sinSkill.UseSkill[0];
	sinSkill.UseSkill[0].MousePosi = 1;
	sinSkill.pLeftSkill->Position = 1;

	
	
}
/*----------------------------------------------------------------------------*
*						    Bmp파일을 로드한다 
*-----------------------------------------------------------------------------*/	
void cSKILL::Load()
{
	char ShortKeyDirPath[128];
	char WeaponIconPath[128];
	
	lpSkillDown    = LoadUiImage("Image\\SinImage\\skill\\skilldown.bmp");

	//스킬 메인2=========================================================================== 
	lpSkillMain    = LoadUiImage("Image\\SinImage\\skill\\Skil24.bmp");
	//lpSkillMain2   = LoadUiImage("Image\\SinImage\\skill\\Skil25.bmp");

	//스킬 메인 버튼
	lpSkillMainLeftB  = LoadUiImage("Image\\SinImage\\skill\\LeftArrow.bmp");
	lpSkillMainRightB = LoadUiImage("Image\\SinImage\\skill\\RightArrow.bmp");
	//======================================================================================



	lpSkillGage[0] = LoadUiImage("Image\\SinImage\\skill\\Gage.bmp");
	lpSkillGage[1] = LoadUiImage("Image\\SinImage\\skill\\Gage2.bmp");
	lpSkillGage2[0] = LoadUiImage("Image\\SinImage\\skill\\Gage-2.bmp");
	lpSkillGage2[1] = LoadUiImage("Image\\SinImage\\skill\\Gage-22.bmp");
	lpSkillGage3 = LoadUiImage("Image\\SinImage\\skill\\Gage-3.bmp");
	lpSkillGage4 = LoadUiImage("Image\\SinImage\\skill\\Gage-4.bmp");
	lpSkillGage5 = LoadUiImage("Image\\SinImage\\skill\\Gage-5.bmp");

	lpMasteryInfo = LoadUiImage("Image\\SinImage\\skill\\MasteryInfo.bmp");

	lpSelectSkill  = LoadUiImage("Image\\SinImage\\skill\\SelectSkill.bmp");
	lpSkillBoxBack = LoadUiImage("Image\\SinImage\\skill\\BOX4040.bmp");

	for(int i=0;i < 8; i++){
		std::snprintf(ShortKeyDirPath, Priston::Text::Capacity(ShortKeyDirPath),"Image\\SinImage\\skill\\ShortKey\\f%d.bmp",i+1);
		lpShortKey[i]= LoadUiImage(ShortKeyDirPath);//펑션키

	}
	for ( int i = 0; i < 10; i++ )
	{
		std::snprintf(WeaponIconPath, Priston::Text::Capacity(WeaponIconPath),"Image\\SinImage\\skill\\WeaponIcon\\%d.bmp",i+1);
		lpWeaponIcon[i]= LoadUiImage(WeaponIconPath);//무기 아이콘

	}
	
}

const CLASS_SKILL_SET *FindClassSkillSet( int jobCode )
{
	static const CLASS_SKILL_SET sets[] = {
		{ JOBCODE_FIGHTER , GROUP_FIGHTER , "Fighter" },
		{ JOBCODE_MECHANICIAN , GROUP_MECHANICIAN , "Mecha" },
		{ JOBCODE_ARCHER , GROUP_ARCHER , "Archer" },
		{ JOBCODE_PIKEMAN , GROUP_PIKEMAN , "Pikeman" },
		{ JOBCODE_ATALANTA , GROUP_ATALANTA , "Atalanta" },
		{ JOBCODE_KNIGHT , GROUP_KNIGHT , "Knight" },
		{ JOBCODE_MAGICIAN , GROUP_MAGICIAN , "Magician" },
		{ JOBCODE_PRIESTESS , GROUP_PRIESTESS , "Priestess" },
		{ JOBCODE_ASSASSIN , GROUP_ASSASSIN , "Assassin" },
		{ JOBCODE_SHAMAN , GROUP_SHAMAN , "Shaman" },
		{ JOBCODE_MARTIALARTIST , GROUP_MARTIALARTIST , "Martial" },
	};
	for ( const auto &set : sets )
		if ( set.JobCode==jobCode ) return &set;
	return nullptr;
}

//스킬이미지를 로드한다 
void cSKILL::LoadUseSkillImage()
{
	int i=0;
	char TempDirPath[128];
	char TempTitleDirPath[128];
	char ButtonImageDirPath[128];

	TempDirPath[0] = 0;
	const CLASS_SKILL_SET *skillSet = FindClassSkillSet( sinChar->JOB_CODE );
	if ( skillSet && skillSet->Group==UseSkillBox )
		std::snprintf( TempDirPath , Priston::Text::Capacity(TempDirPath), "Image\\SinImage\\Skill\\%s\\" , skillSet->Folder );
	if(!TempDirPath[0]) //경로명을 찾지못하면 리턴한다 
		return;


	lpSkillButton[0] = LoadUiImage("Image\\SinImage\\Skill\\Skill_Normal.bmp"); //노멀 어택
	lpSkillButton_Gray[0] = LoadUiImage("Image\\SinImage\\Skill\\Skill_Normal.bmp"); //노멀 어택
	for(i = 0 ; i < SKILL_TIER_COUNT ; i++){
		std::snprintf(TempTitleDirPath, Priston::Text::Capacity(TempTitleDirPath),"%s%s%d%s",TempDirPath,"JobTitle\\",i+1,".bmp");
		lpSkillTitle[i] = LoadUiImage(TempTitleDirPath);

	}

	/////////////////버튼 이미지 로딩 
	for(i = 1 ; i < SIN_MAX_USE_SKILL ; i++){ //노멀 어택 이미지를 뺀 나머지 스킬 이미지 
		if(sinSkill.UseSkill[i].Flag){
			if(sinSkill.UseSkill[i].FileName[0]){
				std::snprintf(ButtonImageDirPath, Priston::Text::Capacity(ButtonImageDirPath),"%s%s%s%s",TempDirPath,"Button\\",sinSkill.UseSkill[i].FileName,".bmp");
				lpSkillButton[i] = 	LoadUiImage(ButtonImageDirPath);
				std::snprintf(ButtonImageDirPath, Priston::Text::Capacity(ButtonImageDirPath),"%s%s%s%s%s",TempDirPath,"Button\\",sinSkill.UseSkill[i].FileName,"_",".bmp");
				lpSkillButton_Gray[i] = 	LoadUiImage(ButtonImageDirPath);
			}
		}
	}

}

/*----------------------------------------------------------------------------*
*						     Release
*-----------------------------------------------------------------------------*/	
void cSKILL::Release()
{
	int i = 0;
	if(lpSkillGage[0]){
		lpSkillGage[0]->Release();
		lpSkillGage[0] = 0;
	}
	if(lpSkillGage[1]){
		lpSkillGage[1]->Release();
		lpSkillGage[1] = 0;


	}
	if(lpSelectSkill){
		lpSelectSkill->Release();
		lpSelectSkill = 0;

	}
	for(i = 0 ; i < SKILL_TIER_COUNT ; i++){
		if(lpSkillTitle[i]){
			lpSkillTitle[i]->Release();
			lpSkillTitle[i] = 0;
		}
	}
	for(i = 0 ; i < SIN_MAX_USE_SKILL ; i ++){
		if(lpSkillButton[i]){
			lpSkillButton[i]->Release();
			lpSkillButton[i] = 0;


		}
		if(lpSkillButton_Gray[i]){
			lpSkillButton_Gray[i]->Release();
			lpSkillButton_Gray[i] = 0;

		}
	}
	for(i=0; i <  8 ; i++){
		if(lpShortKey[i]){
			lpShortKey[i]->Release();
			lpShortKey[i] = 0;
			
		}
	}
	for(i=0; i <  10 ; i++){
		if(lpWeaponIcon[i]){
			lpWeaponIcon[i]->Release();
			lpWeaponIcon[i] = 0;
		}
	}

}
/*----------------------------------------------------------------------------*
*							     그리기  
*-----------------------------------------------------------------------------*/	
int CheckVirtualLifeTime = 0;
int CheckBoosterLifeTime = 0; // 박재원 - 부스터 아이템(생명력)
int CheckVirtualManaTime = 0; // 박재원 - 부스터 아이템(기력)
int CheckVirtualStaminaTime = 0; // 박재원 - 부스터 아이템(근력)
int CheckSkillDelayTime = 0; // 장별 - 스킬 딜레이
void cSKILL::DrawUp()
{
	int i=0;
	//지속 스킬을 그린다
	for(i = 0 ; i < MAX_CONTINUE_SKILL ; i++){     
		if(TempContinueSkill[i].Flag){
			if(TempContinueSkill[i].MatIcon){
				if(!TempContinueSkill[i].IconFlag){
					dsDrawTexImage(MatSkillIconBackGround , 10+TempContinueSkill[i].IconPosiX, 10, 32, 32 , TempContinueSkill[i].IconAlpha );       
					SkillBarDraw(&TempContinueSkill[i],10+16+TempContinueSkill[i].IconPosiX,10+16,TempContinueSkill[i].IconAlpha);  
					dsDrawTexImage(TempContinueSkill[i].MatIcon , 10+TempContinueSkill[i].IconPosiX, 10, 32, 32 , TempContinueSkill[i].IconAlpha );       
				}
			}
		}
	}

}
void cSKILL::Draw()
{
	int i=0;

	/*
	//지속 스킬을 그린다
	for(i = 0 ; i < MAX_CONTINUE_SKILL ; i++){     
		if(TempContinueSkill[i].Flag){
			if(TempContinueSkill[i].MatIcon){
				if(!TempContinueSkill[i].IconFlag){
					dsDrawTexImage(MatSkillIconBackGround , 10+TempContinueSkill[i].IconPosiX, 10, 32, 32 , TempContinueSkill[i].IconAlpha );       
					SkillBarDraw(&TempContinueSkill[i],10+16+TempContinueSkill[i].IconPosiX,10+16,TempContinueSkill[i].IconAlpha);  
					dsDrawTexImage(TempContinueSkill[i].MatIcon , 10+TempContinueSkill[i].IconPosiX, 10, 32, 32 , TempContinueSkill[i].IconAlpha );       
				}
			}
		}
	}
	*/

	/////////////이미지 테스트 
/*
	for(i=0; i <  9 ; i++){
		if(lpWeaponIcon[i]){
			DrawSprite(100+(i*20),100,lpWeaponIcon[i],0,0,18,24);
			
		} 
	}
*/
	/////////////////스킬 박스 
	//dsDrawTexImage( MatSkill[0] , 0, 600-sinMoveKindInter[SIN_SKILL], 256, 256 , 255 );       
	//dsDrawTexImage( MatSkill[1] , 256, 600-sinMoveKindInter[SIN_SKILL], 256, 256 , 255 );   
	//dsDrawTexImage( MatSkill[2] , 256+256, 600-sinMoveKindInter[SIN_SKILL], 256, 256 , 255 );       
	//dsDrawTexImage( MatSkill[3] , 256+256+256, 600-sinMoveKindInter[SIN_SKILL], 32, 256 , 255 );   

	//DrawSprite(0,0,lpSkillMain,0,0,800,200);
	
	//스킬 메인2=====================================================================================
	if(SkillMain2OpenFlag){
		DrawSprite(0,600-sinMoveKindInter[SIN_SKILL]+56,lpSkillMain2,0,0,800,200);
		//왼쪽
		if(SkillMain2ButtonFlag[0]){
			DrawSprite(13,600+83-sinMoveKindInter[SIN_SKILL]+56,lpSkillMainLeftB,0,0,20,20);
		}
	}

	if(!SkillMain2OpenFlag){
		DrawSprite(0,600-sinMoveKindInter[SIN_SKILL]+56,lpSkillMain,0,0,800,200);
		//오른쪽
		if(SkillMain2ButtonFlag[1]){
			DrawSprite(766,600+83-sinMoveKindInter[SIN_SKILL]+56,lpSkillMainRightB,0,0,20,20);
		}
	}
	//===========================================================================================
	if(OpenFlag){
		const int reachedTier = std::clamp( static_cast<int>(sinChar->ChangeJob) , 0 , CHANGE_JOB_MAX );
		const int firstTitle = SkillMain2OpenFlag ? CHANGE_JOB_MAX : 0;
		const int lastTitle = SkillMain2OpenFlag ? reachedTier : std::min( reachedTier , CHANGE_JOB_MAX-1 );
		for(i = firstTitle ; i <= lastTitle ; i++){ //타이틀 
			DrawSprite(SkillTitle[i][0],SkillTitle[i][1]+(256-sinMoveKindInter[SIN_SKILL]),lpSkillTitle[i],0,0,100,20);
		}
		////////////////////스킬 버튼 
		for(i = 1 ; i < ChangeJobSkillPlus ; i++){ //노멀 어택을 빼준다 
			if(!IsSkillSlotOnShownPage(i)) continue;
			if(sinSkill.UseSkill[i].Flag && sinSkill.UseSkill[i].Use && SkillMasterFlag){//활성화
				if(lpSkillButton[i]){  
					DrawSprite(sinSkill.SkillBox[i].BoxRect.left , sinSkill.SkillBox[i].BoxRect.top +(256-sinMoveKindInter[SIN_SKILL]) ,
							lpSkillButton[i],0,0,49,46);
				}
			}
			if(sinSkill.UseSkill[i].Flag && !sinSkill.UseSkill[i].Use  && SkillMasterFlag ){
				if(lpSkillButton_Gray[i]){
					DrawSprite(sinSkill.SkillBox[i].BoxRect.left , sinSkill.SkillBox[i].BoxRect.top +(256-sinMoveKindInter[SIN_SKILL]) ,
							lpSkillButton_Gray[i],0,0,49,46);
				}
			}
			if(sinSkill.UseSkill[i].Flag &&  SkillMasterFlag && sinSkill.UseSkill[i].Point >= 10){//비활성화
				if(lpSkillButton_Gray[i]){
					DrawSprite(sinSkill.SkillBox[i].BoxRect.left , sinSkill.SkillBox[i].BoxRect.top +(256-sinMoveKindInter[SIN_SKILL]) ,
							lpSkillButton_Gray[i],0,0,49,46);
				}
			}
			if(!SkillMasterFlag){ //사용할수있는 스킬을 표시해준다 
				if(sinSkill.UseSkill[i].Flag && sinSkill.UseSkill[i].Point){//활성화
					if(lpSkillButton[i]){  
						DrawSprite(sinSkill.SkillBox[i].BoxRect.left , sinSkill.SkillBox[i].BoxRect.top +(256-sinMoveKindInter[SIN_SKILL]) ,
								lpSkillButton[i],0,0,49,46);
						
					}
				}
				if(sinSkill.UseSkill[i].Flag && !sinSkill.UseSkill[i].Point){//비활성화
					if(lpSkillButton_Gray[i]){
						DrawSprite(sinSkill.SkillBox[i].BoxRect.left , sinSkill.SkillBox[i].BoxRect.top +(256-sinMoveKindInter[SIN_SKILL]) ,
								lpSkillButton_Gray[i],0,0,49,46);
					}
				}
			}
			//숙련도 게이지를 그려준다
			if(sinSkill.UseSkill[i].Flag && sinSkill.UseSkill[i].Skill_Info.USECODE == SIN_SKILL_USE_NOT){
				DrawSprite(sinSkill.SkillBox[i].GageRect.left ,sinSkill.SkillBox[i].GageRect.top+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage4 , 0,0,5,35);
			} 

			if(sinSkill.UseSkill[i].Flag && (sinSkill.UseSkill[i].Skill_Info.USECODE != SIN_SKILL_USE_NOT || sinSkill.UseSkill[i].Skill_Info.Element[0])){
				DrawSprite(sinSkill.SkillBox[i].GageRect.left ,sinSkill.SkillBox[i].GageRect.top+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage3 , 0,0,5,35);
				DrawSprite(sinSkill.SkillBox[i].GageRect.left ,sinSkill.SkillBox[i].GageRect.top+(35-sinSkill.UseSkill[i].UseSkillMasteryGage)+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage2[0] , 0,35-sinSkill.UseSkill[i].UseSkillMasteryGage,5,35);
				if(sinSkill.UseSkill[i].UseSkillMasteryGage >=3)
					DrawSprite(sinSkill.SkillBox[i].GageRect.left ,sinSkill.SkillBox[i].GageRect.top+(35-sinSkill.UseSkill[i].UseSkillMasteryGage)+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage2[1] , 0,0,5,3);

			}
			if(sinSkill.UseSkill[i].Flag){
				DrawSprite(sinSkill.SkillBox[i].GageRect.right+1,sinSkill.SkillBox[i].GageRect.top+(35-sinSkill.UseSkill[i].GageLength)+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage[0] , 0,35-sinSkill.UseSkill[i].GageLength,5,35);
				if(sinSkill.UseSkill[i].GageLength >=3)
					DrawSprite(sinSkill.SkillBox[i].GageRect.right+1 ,sinSkill.SkillBox[i].GageRect.top+(35-sinSkill.UseSkill[i].GageLength)+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage[0] , 0,0,5,3);

			}
			//딜레이없는 4차스킬게이지
			if(sinSkill.UseSkill[i].Flag && sinSkill.UseSkill[i].Skill_Info.Element[0]){
				DrawSprite(sinSkill.SkillBox[i].GageRect.left ,sinSkill.SkillBox[i].GageRect.top+(256-sinMoveKindInter[SIN_SKILL]) , lpSkillGage5 , 0,0,5,35);
			} 


		}
		if(DownButtonIndex){  //버튼 다운 액션  
			DrawSprite(sinSkill.SkillBox[DownButtonIndex-1].BoxRect.left+1 , sinSkill.SkillBox[DownButtonIndex-1].BoxRect.top+1 +(256-sinMoveKindInter[SIN_SKILL]) ,
					lpSkillButton[DownButtonIndex-1],0,0,49,46); //픽셀을 옆으로이동 

		}
		if(SkillButtonIndex){
			if(sinSkill.UseSkill[SkillButtonIndex-1].Flag){ 
				if(DownButtonIndex){
					DrawSprite(sinSkill.SkillBox[SkillButtonIndex-1].BoxRect.left+1,
						sinSkill.SkillBox[SkillButtonIndex-1].BoxRect.top+1+(256-sinMoveKindInter[SIN_SKILL]),
						lpSelectSkill,0,0,49,46);

				}
				else{
					DrawSprite(sinSkill.SkillBox[SkillButtonIndex-1].BoxRect.left,
						sinSkill.SkillBox[SkillButtonIndex-1].BoxRect.top+(256-sinMoveKindInter[SIN_SKILL]),
						lpSelectSkill,0,0,49,46);
				}
			}

		}

		//////////////////// ShorKey 
		for(i = 0 ; i < ChangeJobSkillPlus ; i++){
			if(sinSkill.UseSkill[i].Flag && IsSkillSlotOnShownPage(i)){
				if(sinSkill.UseSkill[i].ShortKey){
					DrawSprite(sinSkill.SkillBox[i].BoxRect.left+9 , sinSkill.SkillBox[i].BoxRect.top-6+(256-sinMoveKindInter[SIN_SKILL]) ,
							lpShortKey[sinSkill.UseSkill[i].ShortKey-1],0,0,16,16);

				}
			}
		}
	}
			//숙련도 표시 
	if(SkillMasteryShowFlag){
		DrawSprite(UseSkillMasteryPosi.x,UseSkillMasteryPosi.y+(256-sinMoveKindInter[SIN_SKILL]) , lpMasteryInfo , 0,0,39,27);
	}
	
	/////스킬 게이지는 인터페이스에서 그린다 
	if(sinSkill.pLeftSkill){		 //왼쪽 스킬 
		if(sinSkill.pLeftSkill->UseSkillFlag)
			DrawSprite(sLeftRightSkill[0].BoxRect.left , sLeftRightSkill[0].BoxRect.top , //버튼 
					lpSkillButton[sinSkill.pLeftSkill->Position-1],0,0,49,46);
		else
			DrawSprite(sLeftRightSkill[0].BoxRect.left , sLeftRightSkill[0].BoxRect.top , //버튼 
					lpSkillButton_Gray[sinSkill.pLeftSkill->Position-1],0,0,49,46);


	}
	else{ //스킬 추가가 되지않았을때 이미지 
		DrawSprite(sLeftRightSkill[0].BoxRect.left , sLeftRightSkill[0].BoxRect.top , //버튼 
				lpSkillBoxBack,0,0,49,46);

	}
	if(sinSkill.pRightSkill){		//오른쪽 스킬  
		if(sinSkill.pRightSkill->UseSkillFlag) //사용가능 
			DrawSprite(sLeftRightSkill[1].BoxRect.left , sLeftRightSkill[1].BoxRect.top , //버튼 
					lpSkillButton[sinSkill.pRightSkill->Position-1],0,0,49,46);
		else	//사용 불가능 
			DrawSprite(sLeftRightSkill[1].BoxRect.left , sLeftRightSkill[1].BoxRect.top , //버튼 
					lpSkillButton_Gray[sinSkill.pRightSkill->Position-1],0,0,49,46);


	}
	else{ //스킬 추가가되지않았을때 이미지 
		DrawSprite(sLeftRightSkill[1].BoxRect.left , sLeftRightSkill[1].BoxRect.top , //버튼 
				lpSkillBoxBack,0,0,49,46);

	}
	/*  인터페이스에 가리는 관계로 이동한다 
	if(ShowSkillClose){ //닫기 버튼 
		DrawSprite(269,571+(256-sinMoveKindInter[SIN_SKILL]),cShop.lpExit,0,0,20,20);
		DrawSprite(269,571-27+(256-sinMoveKindInter[SIN_SKILL]),cInvenTory.lpExitInfo,0 ,0 , 47,27);
	}
	*/

}
/*----------------------------------------------------------------------------*
*							     메인  
*-----------------------------------------------------------------------------*/	
void cSKILL::Main()
{

	int i = 0 , j = 0;
	int k = 0 , Num = 0;

	sSKILL  TempSkillData;
	CheckContinueIcon(); //스킬아이콘을 체크한다
	memset(TempContinueSkill,0,sizeof(sSKILL)*10);

	for(k = 0 ; k < MAX_CONTINUE_SKILL ; k++){      
		if(ContinueSkill[k].Flag){ 
			if(ContinueSkill[k].MatIcon){
				if(Num*32 > ContinueSkill[k].IconPosiX){
					ContinueSkill[k].IconPosiX +=2;
				}
				else if( Num*32 < ContinueSkill[k].IconPosiX){
					ContinueSkill[k].IconPosiX -=2;

				}
				if( ContinueSkill[k].CheckTime < 255){
					ContinueSkill[k].IconAlpha++;
				}
				if( ContinueSkill[k].CheckTime >= 255){ //로딩시
					ContinueSkill[k].IconAlpha = 255;

				}
				if(((ContinueSkill[k].UseTime*70) - ContinueSkill[k].CheckTime) < 180){
					ContinueSkill[k].IconAlpha--;
				}
				if(ContinueSkill[k].IconAlpha > 255)ContinueSkill[k].IconAlpha = 255;
				if(ContinueSkill[k].IconAlpha < 0 )ContinueSkill[k].IconAlpha = 0;

				if(ContinueSkill[k].CheckTime > (ContinueSkill[k].UseTime-4)*70 ){ 
					ContinueSkill[k].IconTime++;
					if(ContinueSkill[k].IconTime > 30){
						ContinueSkill[k].IconTime = 0;
						ContinueSkill[k].IconFlag ^=1;
					}
				}

				memcpy(&TempContinueSkill[Num],&ContinueSkill[k],sizeof(sSKILL));
				Num++;
				
			}
		} 
	}

	//소팅 
	int TempXPosi = 0;
	for(i = Num; i > 0; i--)    
	{
 		for(j = 0; j < i; j++)
		{
			if(TempContinueSkill[j].CheckTime < TempContinueSkill[j+1].CheckTime)
			{
				if(TempContinueSkill[j].CheckTime!=0){
					TempSkillData = TempContinueSkill[j+1];
					TempXPosi = TempContinueSkill[j+1].IconPosiX;
					TempContinueSkill[j+1] = TempContinueSkill[j];
					TempContinueSkill[j+1].IconPosiX = TempXPosi;
					TempXPosi = TempContinueSkill[j].IconPosiX;
					TempContinueSkill[j] = TempSkillData;
					TempContinueSkill[j].IconPosiX = TempXPosi;
				}
			}
		}
	}


	//버추얼라이프 시간을 체크한다
	if(AddVirtualLife[1]){ 
		CheckVirtualLifeTime++;
		if(CheckVirtualLifeTime >= sinVirtualLifeTime*70){
			CheckVirtualLifeTime = 0; //전부 초기화 
			AddVirtualLife[0] = 0;
			AddVirtualLife[1] = 0;
			sinVirtualLifePercent = 0;
		}
	}

	// 박재원 - 부스터 아이템(생명력)
	if(AddBoosterLife){ 
		CheckBoosterLifeTime++;
		if(CheckBoosterLifeTime >= BoosterLifeTime*70){
			CheckBoosterLifeTime = 0; 
			AddBoosterLife = 0;
			BoosterLifePercent = 0;
			tempLife[0] = 0;
			LifeFlag = 0;
		}
	}

	// 박재원 - 부스터 아이템(생명력)
	// 부스터 아이템(생명력)과 버추얼 라이프(프티 스킬) 중복 사용중 부스터 아이템 유지시간이 먼저 종료될 때
	if(AddVirtualLife[1] && !AddBoosterLife)
	{
		for( i=0 ; i < 10 ; i++)
		{
			if(ContinueSkill[i].Flag)
			{
				if(ContinueSkill[i].CODE == SKILL_VIRTUAL_LIFE)
				{
					AddVirtualLife[1]  = ((int)sinChar->Life[1] * SkillLevels<SKILL_VIRTUAL_LIFE, SkillColumn::Percent>()[ContinueSkill[i].Point-1])/100;
				}
			}
		}
	}

	// 박재원 - 부스터 아이템(기력)
	if(AddVirtualMana[1]){ 
		CheckVirtualManaTime++;
		if(CheckVirtualManaTime >= sinVirtualManaTime*70){
			CheckVirtualManaTime = 0; //전부 초기화 
			AddVirtualMana[0] = 0;
			AddVirtualMana[1] = 0;
			sinVirtualManaPercent = 0;
			tempMana[0] = 0;
			ManaFlag = 0;
		}
	}

	// 박재원 - 부스터 아이템(근력)
	if(AddVirtualStamina[1]){ 
		CheckVirtualStaminaTime++;
		if(CheckVirtualStaminaTime >= sinVirtualStaminaTime*70){
			CheckVirtualStaminaTime = 0; //전부 초기화 
			AddVirtualStamina[0] = 0;
			AddVirtualStamina[1] = 0;
			sinVirtualStaminaPercent = 0;
			tempStamina[0] = 0;
			StaminaFlag = 0;
		}
	}

	// 장별 - 스킬 딜레이
	if( sinAddSkillDelay )
	{
		CheckSkillDelayTime++;
		if( CheckSkillDelayTime >= sinSkillDelayTime*70 )
		{
			CheckSkillDelayTime = 0;
			sinAddSkillDelay = 0;
			sinSkillDelayTime = 0;
			SkillDelayFlag = 0;
		}
	}

	sinCheckContinueSkill(); //계속적으로 사용되는 스킬의 시간을 체크한다   
	CheckSkillPoints(); //스킬 데이타를 확인해서 나쁜놈을 척살한다 음하하하하 
	if( !ClearSkillCODE || !cSkill.OpenFlag || pCursorPos.y < 400){ //캐릭하나마다 한가지 스킬만 초기화할수있다
		ClearSkillCODE = 0;
		SkillInfoShowFlag = 0;
		
	}

	SkillMasteryShowFlag = 0;
	SelectInterSkill = 0;
	CheckingNowSkillState(); //현재 스킬상태를 검사한다  
	//CheckSkillMastery(); //마스터리를 체크한다 
	
	sinCheckChageJob(); //전업을 할수있는 지를 구해온다 
	
	ShowSkillClose = 0;    //닫기 버튼 플랙 
	SkillButtonIndex = 0;  //스킬 버튼 인덱스 

	int Space = 0;
	sSKILLBOX TempSkillBox;
	ContinueSkillMouseIndex = 0;
	for(i = 0 ; i < MAX_CONTINUE_SKILL ; i++){      
		if(TempContinueSkill[i].Flag){
			if(TempContinueSkill[i].MatIcon){
				if(10+(Space*32) < pCursorPos.x && 10+(Space*32)+32 > pCursorPos.x &&
					10 < pCursorPos.y && 10+32 > pCursorPos.y ){ 
						TempSkillBox.BoxRect.left = 10+(Space*32); 
						TempSkillBox.BoxRect.top = 10+32;
						SkillInfoShowFlag = 2;
						ContinueSkillMouseIndex = i+1;
						ShowSkillInfo(&TempContinueSkill[i],&TempSkillBox,1); //스킬의 정보를 보여준다
					}
				Space++; 
			}
		}
	}


	if ( 269 < pCursorPos.x  && 287 > pCursorPos.x  &&  571 < pCursorPos.y  && 590 > pCursorPos.y  )
		ShowSkillClose = 1;

	if(OpenFlag){
		for(int i = 0; i < ChangeJobSkillPlus ; i++){
			if(sinSkill.UseSkill[i].Flag && IsSkillSlotOnShownPage(i)){
				if(sinSkill.SkillBox[i].BoxRect.left < pCursorPos.x && sinSkill.SkillBox[i].BoxRect.right > pCursorPos.x &&
					sinSkill.SkillBox[i].BoxRect.top < pCursorPos.y && sinSkill.SkillBox[i].BoxRect.bottom > pCursorPos.y ){
					SkillButtonIndex = i+1; 
					
					sinSkill.UseSkill[i].Position = i+1;
					ShowSkillInfo(&sinSkill.UseSkill[i],&sinSkill.SkillBox[i]); //스킬의 정보를 보여준다
					SkillInfoShowFlag = 1;
					///////초기화될 스킬을 찾는다 
					if(sinSkill.UseSkill[i].Point && SkillMasterFlag)
						SearchClearSkillPoint(sinSkill.UseSkill[i].CODE);
					//전업버튼을 비활성화한다
					//sinChangeJobButtonShow  = 0;
					//sinChangeJobButtonShow2 = 0;
					//sinChangeJobButtonShow3 = 0;

				}
				if(sinSkill.SkillBox[i].GageRect.left < pCursorPos.x && sinSkill.SkillBox[i].GageRect.right > pCursorPos.x &&
					sinSkill.SkillBox[i].GageRect.top < pCursorPos.y && sinSkill.SkillBox[i].GageRect.bottom > pCursorPos.y ){
					if(sinSkill.UseSkill[i].Skill_Info.USECODE != SIN_SKILL_USE_NOT){
						GetSkillMastery(&sinSkill.UseSkill[i],&sinSkill.SkillBox[i]); //스킬의 정보를 보여준다
						SkillMasteryShowFlag = 1;
					}
				}
			}
		}
	}
	for(i=0 ; i < 2 ; i ++){
		if(sLeftRightSkill[i].BoxRect.left < pCursorPos.x && sLeftRightSkill[i].BoxRect.right > pCursorPos.x &&
			sLeftRightSkill[i].BoxRect.top < pCursorPos.y && sLeftRightSkill[i].BoxRect.bottom > pCursorPos.y ){
			if(i == 0 && sinSkill.pLeftSkill){
				cHelpPet.PetMessage("*LeftSkill",0);
				ShowSkillInfo(sinSkill.pLeftSkill,&sLeftRightSkill[i]); //스킬의 정보를 보여준다
				SkillInfoShowFlag = 1;
				SelectInterSkill = 1;
			}
			if(i == 1 && sinSkill.pRightSkill){
				cHelpPet.PetMessage("*RightSkill",0);
				ShowSkillInfo(sinSkill.pRightSkill,&sLeftRightSkill[i]); //스킬의 정보를 보여준다
				SkillInfoShowFlag = 1;
				SelectInterSkill = 2;
			}

		}
	}
	//스킬 메인2==============================================================
	if(OpenFlag&&SkillMain2OpenFlag){
		//왼쪽
		if(12 < pCursorPos.x && 12+20 > pCursorPos.x &&
		   482 < pCursorPos.y && 482+20 > pCursorPos.y ){
				SkillMain2ButtonFlag[0] = 1;
		}
		else{
			    SkillMain2ButtonFlag[0] = 0;
		}

	}
	if(OpenFlag&&!SkillMain2OpenFlag){
		//오른쪽
		if(765 < pCursorPos.x && 765+20 > pCursorPos.x &&
		   482 < pCursorPos.y && 482+20 > pCursorPos.y ){
				SkillMain2ButtonFlag[1] = 1;
		}
		else{
				SkillMain2ButtonFlag[1] = 0;
		}
	}
	//============================================================================
}
/*----------------------------------------------------------------------------*
*							     종료 
*-----------------------------------------------------------------------------*/	
void cSKILL::Close()
{

}
/*----------------------------------------------------------------------------*
*							   LButtonDown
*-----------------------------------------------------------------------------*/	
void cSKILL::LButtonDown(int x , int y)
{

	for(int i=0 ; i < 2 ; i ++){
		if(sLeftRightSkill[i].BoxRect.left < pCursorPos.x && sLeftRightSkill[i].BoxRect.right > pCursorPos.x &&
			sLeftRightSkill[i].BoxRect.top < pCursorPos.y && sLeftRightSkill[i].BoxRect.bottom > pCursorPos.y ){
			if(i == 0 && sinSkill.pLeftSkill){
				cHelpPet.PetMessage("*LeftSkill",1);
			}
			if(i == 1 && sinSkill.pRightSkill){
				cHelpPet.PetMessage("*RightSkill",1);
			}

		}
	}

	//스킬 포인트를 내린다 
	if ( ClearSkillButtonPosi.x  < pCursorPos.x  && ClearSkillButtonPosi.x + 45 > pCursorPos.x  && 
		 ClearSkillButtonPosi.y <  pCursorPos.y  && ClearSkillButtonPosi.y + 45 > pCursorPos.y  ){
			 ClearSkillPointSection();

	}


	DownButtonUseShorKey = 0;
	LDownButtonIndex = 0;  //눌려진 버튼 인덱스 
	if(ShowSkillClose){    //스킬창 닫기 버튼 
		OpenFlag = 0;
	}

	if(SkillButtonIndex){
		if(sinSkill.UseSkill[SkillButtonIndex-1].Flag ){
			LDownButtonIndex = SkillButtonIndex;
		}
	}

	DownButtonIndex = 0;  //눌려진 버튼 인덱스 
	if(ShowSkillClose){    //스킬창 닫기 
		OpenFlag = 0;
	}
	if(!IsEliteSkillSlot(SkillButtonIndex-1) && SkillMasterFlag == 1  && sinSkill.SkillPoint){
		if(sinSkill.UseSkill[SkillButtonIndex-1].Flag && sinSkill.UseSkill[SkillButtonIndex-1].Use && sinSkill.UseSkill[SkillButtonIndex-1].Point < 10){
			DownButtonIndex = SkillButtonIndex;
			Skill4ButtonIndex = SkillButtonIndex;
		}
	}
	if(IsEliteSkillSlot(SkillButtonIndex-1) && SkillMasterFlag == 1  && sinSkill.SkillPoint4){
		if(sinSkill.UseSkill[SkillButtonIndex-1].Flag && sinSkill.UseSkill[SkillButtonIndex-1].Use && sinSkill.UseSkill[SkillButtonIndex-1].Point < 10){
			DownButtonIndex = SkillButtonIndex;
			Skill4ButtonIndex = SkillButtonIndex;
		}
	}
	
	//====================================================================================================
	if(SelectInterSkill){
		if(cSkill.OpenFlag == SIN_CLOSE)cSkill.OpenFlag = SIN_OPEN;
		else cSkill.OpenFlag = SIN_CLOSE;
		cInterFace.CheckAllBox(SIN_SKILL); //창을 하나만 띄운다 
		if(cSkill.OpenFlag){
			if(!sinFireShow){
				StartMenuFlame(0,350);
				sinPlaySound( 0 );
			}
			else
				sinPlaySound(SIN_SOUND_SHOW_INTER);
				sinFireShow = 1;
		}
	}

	//스킬 메인===============================================
	//오른쪽
	if(SkillMain2ButtonFlag[1]){
		SkillMain2ButtonFlag[1] = 0;
		SkillMain2OpenFlag=1;
		if(!lpSkillMain2)
			lpSkillMain2  = LoadUiImage("Image\\SinImage\\skill\\Skil25.bmp");
	}
	//왼쪽
	if(SkillMain2ButtonFlag[0]){
		SkillMain2ButtonFlag[0] = 0;
		SkillMain2OpenFlag=0;
	}
	//========================================================

}
/*----------------------------------------------------------------------------*
*							   LButtonUp
*-----------------------------------------------------------------------------*/	
void cSKILL::LButtonUp(int x , int y)
{

	DownButtonIndex  = 0;
	LDownButtonIndex = 0; //버튼 이미지 정상화 
	if(SkillButtonIndex  && !DownButtonUseShorKey){
		if((sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_LEFT ||
			sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_ALL) && !SkillMasterFlag
			&&sinSkill.UseSkill[SkillButtonIndex-1].Point )
			sinSkill.pLeftSkill = &sinSkill.UseSkill[SkillButtonIndex-1];
	
	}
//	if(SkillButtonIndex == 1 )  //노멀 공격 이면 
//		sinSkill.pLeftSkill = &sinSkill.UseSkill[SkillButtonIndex-1];

	//스킬을 분배한다 
	if(SkillButtonIndex != 1  && SkillMasterFlag == 1  ){
		//4차 스킬 
		if(IsEliteSkillSlot(SkillButtonIndex-1) && sinSkill.SkillPoint4 >0){
			if(sinSkill.UseSkill[SkillButtonIndex-1].Flag && sinSkill.UseSkill[SkillButtonIndex-1].Use){
				if(sinSkill.UseSkill[SkillButtonIndex-1].Point < SKILL_POINT_MAX){ //최대 스킬 포인트 치를 못넘는다 
					///////////////여기서 메세지 박스를 띄워주고 돈을 지불하고 스킬을 올려준다 

					pMasterSkill = &sinSkill.UseSkill[SkillButtonIndex-1];
					cMessageBox.ShowMessage3(MESSAGE_MASTER_SKILL,sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.SkillName);
					ShowSkillUpInfo = 1;

				}
			}
		}
		//1.2.3차 스킬
		if(!IsEliteSkillSlot(SkillButtonIndex-1) && sinSkill.SkillPoint > 0){
			if(sinSkill.UseSkill[SkillButtonIndex-1].Flag && sinSkill.UseSkill[SkillButtonIndex-1].Use){
				if(sinSkill.UseSkill[SkillButtonIndex-1].Point < SKILL_POINT_MAX){ //최대 스킬 포인트 치를 못넘는다 
					///////////////여기서 메세지 박스를 띄워주고 돈을 지불하고 스킬을 올려준다 

					pMasterSkill = &sinSkill.UseSkill[SkillButtonIndex-1];
					cMessageBox.ShowMessage3(MESSAGE_MASTER_SKILL,sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.SkillName);
					ShowSkillUpInfo = 1;

				}
			}
		}
	}
}
/*----------------------------------------------------------------------------*
*							   RButtonDown
*-----------------------------------------------------------------------------*/	
void cSKILL::RButtonDown(int x , int y)
{
	for(int i=0 ; i < 2 ; i ++){
		if(sLeftRightSkill[i].BoxRect.left < pCursorPos.x && sLeftRightSkill[i].BoxRect.right > pCursorPos.x &&
			sLeftRightSkill[i].BoxRect.top < pCursorPos.y && sLeftRightSkill[i].BoxRect.bottom > pCursorPos.y ){
			if(i == 0 && sinSkill.pLeftSkill){
				cHelpPet.PetMessage("*LeftSkill",2);
			}
			if(i == 1 && sinSkill.pRightSkill){
				cHelpPet.PetMessage("*RightSkill",2);
			}

		}
	}

	DownButtonUseShorKey = 0;
	if(SkillButtonIndex){
		if(sinSkill.UseSkill[SkillButtonIndex-1].Flag ){
			RDownButtonIndex = SkillButtonIndex;
		}
	}
}
/*----------------------------------------------------------------------------*
*							   RButtonUp
*-----------------------------------------------------------------------------*/	
void cSKILL::RButtonUp(int x , int y)
{
	RDownButtonIndex = 0;
	LDownButtonIndex = 0; //버튼 이미지 정상화 
	if(SkillButtonIndex && !DownButtonUseShorKey){
		if((sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_RIGHT ||
			sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_ALL )&& !SkillMasterFlag &&
			sinSkill.UseSkill[SkillButtonIndex-1].Point)
			sinSkill.pRightSkill = &sinSkill.UseSkill[SkillButtonIndex-1];
	}

}
/*----------------------------------------------------------------------------*
*							    KeyDown
*-----------------------------------------------------------------------------*/	
void cSKILL::KeyDown()
{
//	sSkill_Info[0].FuncPointer();

	
	int i=0;
	char szKeyBuff[8]={VK_F1,VK_F2,VK_F3,VK_F4,VK_F5,VK_F6,VK_F7,VK_F8}; //키버퍼 
	for(i=0; i < 8 ; i++){
		if(sinGetKeyClick(szKeyBuff[i])){
			if(SkillButtonIndex){ 
				//if(SkillButtonIndex == 1)break; //주먹키
				if(LDownButtonIndex){
					if(sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_LEFT ||
						sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_ALL &&
						sinSkill.UseSkill[SkillButtonIndex-1].Point&&!SkillMasterFlag){
						sinSkill.UseSkill[SkillButtonIndex-1].ShortKey = i+1;
						sinSkill.UseSkill[SkillButtonIndex-1].MousePosi = SIN_MOUSE_POSI_LEFT;
						DownButtonUseShorKey = 1;
					}
				}
				else{
					if(RDownButtonIndex){
						if(sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_RIGHT ||
							sinSkill.UseSkill[SkillButtonIndex-1].Skill_Info.USECODE == SIN_SKILL_USE_ALL &&
							sinSkill.UseSkill[SkillButtonIndex-1].Point&&!SkillMasterFlag){
							sinSkill.UseSkill[SkillButtonIndex-1].ShortKey = i+1;
							sinSkill.UseSkill[SkillButtonIndex-1].MousePosi = SIN_MOUSE_POSI_RIGHT;
							DownButtonUseShorKey = 1;
						}
					}

				}
				
				for(int j=0; j < SIN_MAX_USE_SKILL ; j++){
					if(j == SkillButtonIndex-1)continue;
					if(sinSkill.UseSkill[SkillButtonIndex-1].ShortKey ==sinSkill.UseSkill[j].ShortKey){
						sinSkill.UseSkill[j].ShortKey = 0;
					}
				}
			}
			else{// 단축키로 스킬 사용
				for(int j=0; j < SIN_MAX_USE_SKILL ; j++){
					if(i ==sinSkill.UseSkill[j].ShortKey-1){
						if(sinSkill.UseSkill[j].Point){
							if(sinSkill.UseSkill[j].MousePosi == SIN_MOUSE_POSI_LEFT){ //왼쪽
								sinSkill.pLeftSkill = &sinSkill.UseSkill[j];
								
							}
							if(sinSkill.UseSkill[j].MousePosi == SIN_MOUSE_POSI_RIGHT){ //오른쪽 
								sinSkill.pRightSkill = &sinSkill.UseSkill[j];
							}
						}
					}
				}
			}
		}
	}
	if(sinGetKeyClick('S')){
		cHelpPet.PetMessage("*Skill",3);
		if(cSkill.OpenFlag)cSkill.OpenFlag = SIN_CLOSE;
		else cSkill.OpenFlag = SIN_OPEN;
		cInterFace.CheckAllBox(SIN_SKILL); //창을 하나만 띄운다 
		if(cSkill.OpenFlag){
			if(!sinFireShow){
				StartMenuFlame(0,350);
				sinPlaySound( 0 );
			}
			else
				sinPlaySound(SIN_SOUND_SHOW_INTER);
			sinFireShow = 1;
		}
	}

}


const sSKILL_INFO *FindSkillInfo( DWORD code )
{
	for( int k=0; k<SIN_MAX_SKILL; k++ )
		if( sSkill_Info[k].CODE==code ) return &sSkill_Info[k];
	return nullptr;
}

int FindClassSkillSlot( DWORD code )
{
	int slot = 0;
	for( int i=0; i<SIN_MAX_SKILL; i++ )
		if( (sSkill[i].CODE & sinSKILL_MASK1)==(code & sinSKILL_MASK1) ) {
			++slot;
			if( sSkill[i].CODE==code ) return slot;
		}
	return 0;
}

const sSKILL *FindClassSlotSkill( int jobCode , int slot )
{
	const CLASS_SKILL_SET *skillSet = FindClassSkillSet( jobCode );
	if( !skillSet || slot<1 ) return nullptr;
	int found = 0;
	for( int i=0; i<SIN_MAX_SKILL; i++ )
		if( (sSkill[i].CODE & sinSKILL_MASK1)==skillSet->Group && ++found==slot ) return &sSkill[i];
	return nullptr;
}

//사용할 스킬을 찾는다 
int cSKILL::SearchUseSkill()
{

	const CLASS_SKILL_SET *skillSet = FindClassSkillSet( sinChar->JOB_CODE );
	UseSkillBox = skillSet ? skillSet->Group : 0;
	if(!UseSkillBox)
		return FALSE;

	int Index = 0;
	memcpy(&sinSkill.UseSkill[0],&sSkill[0],sizeof(sSKILL));
	sinSkill.UseSkill[0].Flag = 1; //노말 어택 default설정 
	sinSkill.UseSkill[0].Use  = 1; //노말 어택 default설정 
	sinSkill.UseSkill[0].Skill_Info.USECODE = SIN_SKILL_USE_ALL;  //노말 어택 강제설정 
	sinSkill.UseSkill[0].Point = 1;

	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag) continue;
		const sSKILL *skill = FindClassSlotSkill( sinChar->JOB_CODE , j );
		if(!skill) break;
		memcpy(&sinSkill.UseSkill[j],skill,sizeof(sSKILL));
		if(const sSKILL_INFO *info = FindSkillInfo(skill->CODE)){
			memcpy(&sinSkill.UseSkill[j].Skill_Info,info,sizeof(sSKILL_INFO));
			sinSkill.UseSkill[j].Skill_Info.SkillNum = j-1;
		}
		sinSkill.UseSkill[j].Flag = 1;
	}
	memcpy(&sinSkill.SkillBox,&sSkillBox,sizeof(sSKILLBOX)*SIN_MAX_USE_SKILL); //좌표를 복사한다 

	LoadUseSkillImage(); //스킬이미지를 로드한다 (전업을 할때두 로드해준다 )

	sinSkill.UseSkill[0].Use  = 1; //노말 어택 default설정 
	sinSkill.UseSkill[0].Skill_Info.USECODE = SIN_SKILL_USE_ALL;  //노말 어택 강제설정 
	sinSkill.UseSkill[0].Point = 1;
	ReFormCharSkillInfo(); //스킬정보를 갱신한다 (해킹방지)
	return FALSE;
}

void cSKILL::DrawSkillText()
{
	HDC	hdc;
	if(SkillInfoShowFlag || sinMoveKindInter[SIN_SKILL]){ //스킬  스테이터스가 닫혀있으면 리턴한다 

	int BoldFlag = 0;
	int MasteryLen = 0;
	int MasteryShowX = 0;

	char strBuff[128];
	memset(strBuff,0,sizeof(strBuff));
	renderDevice.GetUiTextDC(&hdc);
	SelectObject( hdc, sinFont);
    SetBkMode( hdc, TRANSPARENT );
	SetTextColor( hdc, RGB(255,255,255) );

	if(OpenFlag){
		
		if(sinSkill.SkillPoint >= 0|| sinSkill.SkillPoint4 >= 0){
			//1/2/3차 스킬포인트
			std::snprintf(strBuff, Priston::Text::Capacity(strBuff),"%d",sinSkill.SkillPoint); //현재 보유 잔여 포인트
			dsTextLineOut(hdc,CheckEditSize(165,253, strBuff),578+(256-sinMoveKindInter[SIN_SKILL]),
				strBuff,lstrlen(strBuff));
		
			//4차 스킬 잔여 포인트===================================================================
			std::snprintf(strBuff, Priston::Text::Capacity(strBuff),"%d",sinSkill.SkillPoint4);    //4차 스킬 잔여 포인트
			dsTextLineOut(hdc,CheckEditSize(250,253, strBuff),578+(256-sinMoveKindInter[SIN_SKILL]),
				strBuff,lstrlen(strBuff));
			//=======================================================================================
		}
		
		if(SkillMasteryShowFlag){
			MasteryLen = lstrlen(szUseSkillMastery);
			Priston::Text::Copy(strBuff,szUseSkillMastery);
			MasteryShowX = UseSkillMasteryPosi.x+(12/MasteryLen);
			if(MasteryLen <= 2)MasteryShowX +=4;
			dsTextLineOut(hdc,MasteryShowX,UseSkillMasteryPosi.y+6+(256-sinMoveKindInter[SIN_SKILL]),
				strBuff,lstrlen(strBuff));


		}
	}
	int SetTextXposi=0 , SetTextXposi2=0;
	char *pSkillInfo[40];
	char *pSkillInfo2[40];
	int len = 0 , len2 = 0;
	int Count = 0;
	int Textlen = 0 , Textlen2 = 0;
	int TempCnt = 0 , TempCnt2 = 0 ;

	char szSkillInfoBuffBack[5000];
	char szSkillInfoBuff2Back[5000];

	Priston::Text::Copy(szSkillInfoBuffBack,szSkillInfoBuff); 
	Priston::Text::Copy(szSkillInfoBuff2Back,szSkillInfoBuff2);

	len = lstrlen(szSkillInfoBuff);
	len2 = lstrlen(szSkillInfoBuff2);

	SetTextColor( hdc, RGB(255,255,255) );
	

	if(SkillInfoShowFlag && !ShowSkillUpInfo){  
		if(SkillInfoShowFlag == 2)
			dsDrawOffsetArray = dsARRAY_TOP;
		for(int i = 0 ; i < len ; i++){
			for(int j = 0; j < len2 ; j++){
				if(szSkillInfoBuffBack[i] == '\r'){
					if(szSkillInfoBuff2Back[j] == '\r'){  
						pSkillInfo[Count] = &szSkillInfoBuffBack[TempCnt];  
						pSkillInfo2[Count] = &szSkillInfoBuff2Back[TempCnt2];
						TempCnt = i+1;
						TempCnt2 = j+1;
						szSkillInfoBuffBack[i] = 0;
						szSkillInfoBuff2Back[j] = 0;

						Textlen = lstrlen(pSkillInfo[Count]);
						Textlen2 = lstrlen(pSkillInfo2[Count]);

                        SelectObject(hdc, Count == 0 ? sinBoldFont : sinFont);
                        const int labelWidth = SkillTextWidth(hdc, pSkillInfo[Count], Textlen);
                        const int valueWidth = Textlen2 > 0 ?
                            SkillTextWidth(hdc, pSkillInfo2[Count], Textlen2) + 1 : 0;
                        const int rowWidth = labelWidth + (Textlen2 > 0 ? SkillTooltipValueGap + valueWidth : 0);
                        SetTextXposi = SkillInfoBoxPosi.x + (SkillBoxSize.x * 16 - rowWidth) / 2;
                        SetTextXposi2 = SetTextXposi + labelWidth + SkillTooltipValueGap;

						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						SetTextColor( hdc, RGB(239,190,109) );
						BoldFlag = 0;
						if(Count+1 == 1){
							SelectObject( hdc, sinBoldFont);
							SetBkMode( hdc, TRANSPARENT );
							SetTextColor( hdc, RGB(222,231,255) );
							dsTextLineOut(hdc,SetTextXposi,SkillInfoBoxPosi.y+27+((Count-1)*14), pSkillInfo[Count] , Textlen );
							BoldFlag = 1;

						}

						for(int t = 0 ; t < 6 ; t++){
							if(Count+1 == SkillDocLineCnt[t]){
								SetTextColor( hdc, RGB(255,255,255) );
							}
						}
						if(Count+1 == NextSkillLevelLine) //스킬 포인트 
							SetTextColor( hdc, RGB(255,220,0) );
	
						if(Count+1 == SkillUseWeaponClass) //사용가능 무기군 
							SetTextColor( hdc, RGB(164,199,41) );

						if(SkillMasterFlag == 1){  //상점이 열려있으면 가격을 표시한다 			
							if(Count == SkillInfoLineCnt-1)
								SetTextColor( hdc, RGB(247,243,193) ); //가격 
						}
						if( MonsterDamageLine && Count+1 == MonsterDamageLine){          
							SetTextColor( hdc, RGB(220,120,255) );
						}
						if(ChainDamageLine && Count+1 == ChainDamageLine){    
							SetTextColor( hdc, RGB(170,170,255) );

						}

						// +데미지는 색을 달리해준다 (하려고했느데 걍 관둘란다 ㅡ,.ㅡ )
						/*
						char szColorDamage[128];
						int count6 = 0 ;
						int CheckFlag2 = 0; 
						int ColorDamagePosi = 0;
						lstrcpy(szColorDamage,pSkillInfo2[Count]);
						int len5 = lstrlen(szColorDamage); 
						for(int p = 0 ; p < len5 ; p++){  
							count6++;
							if(szColorDamage[p] == '+' || CheckFlag2){
								if(szColorDamage[p] == ')'){
									CheckFlag2 = 0;
									continue;
								}
								SelectObject( hdc, sinBoldFont); 
								SetBkMode( hdc, TRANSPARENT );
								SetTextColor( hdc, RGB(255,255,0) );
								ColorDamagePosi = SetTextXposi2+(count6*5);
								dsTextLineOut(hdc,ColorDamagePosi,SkillInfoBoxPosi.y+28+((Count-1)*15), &szColorDamage[p] , 1 );
								CheckFlag2 = 1;
							}
						}
						*/
						if(!BoldFlag){
							dsTextLineOut(hdc,SetTextXposi,SkillInfoBoxPosi.y+28+((Count-1)*15), pSkillInfo[Count] , Textlen );
							dsTextLineOut(hdc,SetTextXposi2,SkillInfoBoxPosi.y+28+((Count-1)*15), pSkillInfo2[Count] , Textlen2 );
							dsTextLineOut(hdc,SetTextXposi2+1,SkillInfoBoxPosi.y+28+((Count-1)*15), pSkillInfo2[Count] , Textlen2 );
						}
						Count++;
						break;
					}
				}
			}
		}
	}

	//////////////스킬 정보를 다른곳에 보여준다 
	SetTextXposi=0;
	SetTextXposi2=0;

	Count = 0;
	Textlen = 0;
	Textlen2 = 0;
	TempCnt = 0 ;
	TempCnt2 = 0 ;
	char *pSkillMasterInfo[40];
	char *pSkillMasterInfo2[40];

	char TempSkillInfo[5000];
	char TempSkillInfo2[5000];


    SetBkMode( hdc, TRANSPARENT );
	SetTextColor( hdc, RGB(255,255,255) );
	Priston::Text::Copy(TempSkillInfo ,szSkillMasterInfoBuff);
	Priston::Text::Copy(TempSkillInfo2 ,szSkillMasterInfoBuff2);

	len = lstrlen(szSkillMasterInfoBuff);
	len2 = lstrlen(szSkillMasterInfoBuff2);

	int dsDrawOffsetArrayBackup = dsDrawOffsetArray;

	
	if(ShowSkillUpInfo){
		dsDrawOffsetArray = dsARRAY_TOP;
		for(int i = 0 ; i < len ; i++){
			for(int j=0; j < len2 ; j++){
				if(TempSkillInfo[i] == '\r'){
					if(TempSkillInfo2[j] == '\r'){
						pSkillMasterInfo[Count] = &TempSkillInfo[TempCnt];
						pSkillMasterInfo2[Count] = &TempSkillInfo2[TempCnt2];

						TempCnt = i+1;
						TempCnt2 = j+1;

						TempSkillInfo[i] = 0;
						TempSkillInfo2[j] = 0;
						Textlen = lstrlen(pSkillMasterInfo[Count]);
						Textlen2 = lstrlen(pSkillMasterInfo2[Count]);
						
						SetTextXposi = (SkillUpInfoPosi.x + 120) - ((Textlen/2)*11);
						SetTextXposi2 = (SkillUpInfoPosi.x + 120)+10;

						if(Textlen2 > 0){
							if(Textlen > 8 )
								SetTextXposi --;
							if(Textlen > 10)
								SetTextXposi -= 2;
						}
						if(Textlen2 < 1)
							SetTextXposi = (SkillUpInfoPosi.x) +  (((SkillUpInfo.x*16)- ((Textlen/2)*11))/2)-10;


						SelectObject( hdc, sinFont);
						SetBkMode( hdc, TRANSPARENT );
						//SetTextColor( hdc, RGB(255,255,255) );
						SetTextColor( hdc, RGB(239,190,109) );
				
						BoldFlag = 0;
						if(Count+1 == 1){
							SelectObject( hdc, sinBoldFont);
							SetBkMode( hdc, TRANSPARENT );
							SetTextColor( hdc, RGB(222,231,255) );
							dsTextLineOut(hdc,SetTextXposi,SkillUpInfoPosi.y+27+((Count-1)*14), pSkillMasterInfo[Count] , Textlen );
							BoldFlag = 1;

						}

						for(int t = 0 ; t < 6 ; t++){
							if(Count+1 == SkillDocLineCnt[t]){
								SetTextColor( hdc, RGB(255,255,255) );

							}
						}
						if(Count+1 == NextSkillLevelLine) //스킬 포인트 
							SetTextColor( hdc, RGB(255,220,0) );

						if(Count+1 == SkillUseWeaponClass) //사용가능 무기군 
							SetTextColor( hdc, RGB(164,199,41) );

						if(SkillMasterFlag == 1){  //상점이 열려있으면 가격을 표시한다 			
							if(Count == SkillInfoLineCnt-1)
								SetTextColor( hdc, RGB(247,243,193) ); //가격 
						}


						if(!BoldFlag){
							dsTextLineOut(hdc,SetTextXposi,SkillUpInfoPosi.y+28+((Count-1)*15), pSkillMasterInfo[Count] , Textlen );
							dsTextLineOut(hdc,SetTextXposi2,SkillUpInfoPosi.y+28+((Count-1)*15), pSkillMasterInfo2[Count] , Textlen2 );
							dsTextLineOut(hdc,SetTextXposi2+1,SkillUpInfoPosi.y+28+((Count-1)*15), pSkillMasterInfo2[Count] , Textlen2 );
						}
						Count++;
						break;
					}
				}
			}
		}
		dsDrawOffsetArray = dsDrawOffsetArrayBackup;
	}

	SelectObject( hdc, sinFont);
    SetBkMode( hdc, TRANSPARENT );
	SetTextColor( hdc, RGB(255,255,255) );



	/////////////////TEST
/*
	TempLenght = (float)(35/(sinSkill.UseSkill[j].Mastery/2));
			if(TempLenght <35){
				SkillCountTime[j]++;
				if(  SkillCountTime[j] >= 70){
					sinSkill.UseSkill[j].GageLength2 += TempLenght;
					SkillCountTime[j] = 0;
					if(sinSkill.UseSkill[j].GageLength2 < 35)

				}


			}
			else{
				sinSkill.UseSkill[j].GageLength2++;
				SkillCountTime2[j] +=2;

			}


*/
/*	
	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag && sinSkill.UseSkill[j].Point){
			wsprintf(strBuff,"%d",sinSkill.UseSkill[j].UseSkillMastery); //현재 보유 잔여 포인트
			dsTextLineOut(hdc,100+(j*100),200,strBuff,lstrlen(strBuff));
			wsprintf(strBuff,"%d",sinSkill.UseSkill[j].Mastery); 
			dsTextLineOut(hdc,100+(j*100),200+100,strBuff,lstrlen(strBuff));


		}
	}
*/

	renderDevice.ReleaseUiTextDC(hdc);
	}

}

int JobSkillTemp = 0;
//현재 스킬의 상태를 검사한다 
void cSKILL::CheckingNowSkillState()
{

	//노말스킬을 포함한 4,4,4,4
	ChangeJobSkillPlus = SkillSlotsForChangeJob(sinChar->ChangeJob);
	if(JobSkillTemp != ChangeJobSkillPlus){	//전업데이타가 나중에 들어와서 날치기 땜빵으로 보정했다  음하하 
		JobSkillTemp = ChangeJobSkillPlus;
		cInvenTory.SetItemToChar();
	}

	for(int j = 0 ; j < ChangeJobSkillPlus ; j ++){  
		if(j && !sinSkill.UseSkill[j].CODE) continue;
		if(IsEliteSkillSlot(j)){
			if(sinSkill.SkillPoint4){ //4차스킬 포인트가 있을경우에만 활성화 시킨다 
				sinSkill.UseSkill[j].Flag = 1; //사용할수있는 스킬을 추가한다 
				if(sinSkill.UseSkill[j].Point <= SKILL_POINT_MAX){ 
					if(sinSkill.UseSkill[j-1].Point){//트리를 탄다 
						if(SkillPointRequiredLevel(sinSkill.UseSkill[j].Skill_Info.RequireLevel,sinSkill.UseSkill[j].Point) <= sinChar->Level) //스킬을 사용할수있는 레벨인지 판다 
							sinSkill.UseSkill[j].Use = 1;
						else
							sinSkill.UseSkill[j].Use = 0;
					}
				}
			}
			else{ //없을경우는 다시 비활성화 
				sinSkill.UseSkill[j].Use = 0;
			}
			continue;
		}
		if(sinSkill.SkillPoint){ //스킬 포인트가 있을경우에만 활성화 시킨다 
			sinSkill.UseSkill[j].Flag = 1; //사용할수있는 스킬을 추가한다 
			if(sinSkill.UseSkill[j].Point <= SKILL_POINT_MAX){
				if(j==0)continue; //노말 스킬 
				if(sinSkill.UseSkill[j-1].Point){//트리를 탄다 
					if(SkillPointRequiredLevel(sinSkill.UseSkill[j].Skill_Info.RequireLevel,sinSkill.UseSkill[j].Point) <= sinChar->Level) //스킬을 사용할수있는 레벨인지 판다 
						sinSkill.UseSkill[j].Use = 1;
					else
						sinSkill.UseSkill[j].Use = 0;
				}
			}
		}
		else{ //없을경우는 다시 비활성화 
				sinSkill.UseSkill[j].Use = 0;
		}
	}
}



//마스터리를 조정한다 
void cSKILL::CheckSkillMastery()
{
	
	int TempLenght = 0; 
	
	int TempTalent = 0;
	

	//양쪽 스킬들을 체크한다 
	if(sinSkill.pLeftSkill){
		if(!sinSkill.pLeftSkill->Point)
			sinSkill.pLeftSkill->UseSkillFlag = 0;
	}
	if(sinSkill.pRightSkill){
		if(!sinSkill.pRightSkill->Point)
			sinSkill.pRightSkill->UseSkillFlag = 0;
	}

	for(int j=1;j < SIN_MAX_USE_SKILL; j++){ 
		if(sinSkill.UseSkill[j].Flag && sinSkill.UseSkill[j].Point ){

			CheckSkillMasteryForm(0,j); //스킬 마스터리를 체크한다

			if(sinSkill.UseSkill[j].Mastery == 0){
				sinSkill.UseSkill[j].GageLength = 0; //스킬 사용시
				sinSkill.UseSkill[j].GageLength2 = 0; //스킬 사용시
				SkillCountTime2[j] = 0;

			}

			//사용시 올라가는 숙련도 
			TempTalent = (int)(sinChar->Talent/3)+(int)sinAdd_fMagic_Mastery; 
			if(TempTalent > 50 )TempTalent = 50;
			sinSkill.UseSkill[j].UseSkillMastery =  (int)(TempTalent*100)+sinSkill.UseSkill[j].UseSkillCount;
			if(sinSkill.UseSkill[j].Skill_Info.Element[0]){ //4차스킬은 숙련치를 없애준다
				sinSkill.UseSkill[j].UseSkillMastery = 10000;

			}

			if(sinSkill.UseSkill[j].UseSkillMastery >= 10000)sinSkill.UseSkill[j].UseSkillMastery = 10000;
			if(sinSkill.UseSkill[j].UseSkillMastery){
				sinSkill.UseSkill[j].UseSkillMasteryGage = (int)((35*((float)sinSkill.UseSkill[j].UseSkillMastery/10000)));
				if(sinSkill.UseSkill[j].UseSkillMasteryGage > 35 )sinSkill.UseSkill[j].UseSkillMasteryGage = 35;
			}
			
			sinSkill.UseSkill[j].Mastery =   (sinSkill.UseSkill[j].Skill_Info.RequireMastery[0]+ (sinSkill.UseSkill[j].Skill_Info.RequireMastery[1]*sinSkill.UseSkill[j].Point) - 
											(sinSkill.UseSkill[j].UseSkillMastery/100));
			if(sinSkill.UseSkill[j].Mastery <= 0) sinSkill.UseSkill[j].Mastery = 1; //최소값 0.5초 
			if(sinSkill.UseSkill[j].Mastery > 70)sinSkill.UseSkill[j].Mastery = 70;

			// 장별 - 스킬 딜레이
			if( sinAddSkillDelay )
			{
				sinSkill.UseSkill[j].Mastery = 1;
			}

			else
			{
				sinSkill.UseSkill[j].Mastery =   (sinSkill.UseSkill[j].Skill_Info.RequireMastery[0]+ (sinSkill.UseSkill[j].Skill_Info.RequireMastery[1]*sinSkill.UseSkill[j].Point) - 
											(sinSkill.UseSkill[j].UseSkillMastery/100));

				if(sinSkill.UseSkill[j].Mastery <= 0) sinSkill.UseSkill[j].Mastery = 1; //최소값 0.5초 
				if(sinSkill.UseSkill[j].Mastery > 70)sinSkill.UseSkill[j].Mastery = 70;
			}

			//딜레이 값 
			TempLenght = (int)(35/((float)sinSkill.UseSkill[j].Mastery/2)); 

			sinSkill.UseSkill[j].GageLength2 += TempLenght;

			if(sinSkill.UseSkill[j].GageLength < sinSkill.UseSkill[j].GageLength2){
				SkillCountTime2[j]++;
				if(SkillCountTime2[j] >= (int)(35/(float)TempLenght)){
					sinSkill.UseSkill[j].GageLength++;
					SkillCountTime2[j] = 0;
			
				}

			}

			if(sinSkill.UseSkill[j].GageLength >=35){
				sinSkill.UseSkill[j].GageLength = 35;
				sinSkill.UseSkill[j].GageLength2 = 35;
				sinSkill.UseSkill[j].UseSkillFlag = 1;
				CheckUseSkillState(&sinSkill.UseSkill[j]); //스킬을 사용할수있는지를 체크한다 
				

			}
			else
				sinSkill.UseSkill[j].UseSkillFlag = 0;

			ReformSkillMasteryForm(0,j); //데이타를 갱신한다
				
		}
	
	}
	
	
}

DWORD UseSkillItemInfo[10] = {0,sinWA1,sinWM1,sinWH1,sinDS1,sinWP1,sinWS2,sinWC1,sinWS1,sinWT1};



    
//스킬의 정보를 보여준다 
namespace
{
// One line of a skill tooltip: the label column (szSkillInfoBuff) and the
// formatted value column (szSkillInfoBuff2).
void AddSkillInfoLine(int &lineCount, const char *label, const char *valueFormat, ...)
{
	char value[256];
	va_list args;
	va_start(args, valueFormat);
	std::vsnprintf(value, sizeof(value), valueFormat, args);
	va_end(args);
	Priston::Text::Append(szSkillInfoBuff, label);
	Priston::Text::Append(szSkillInfoBuff2, value);
	++lineCount;
}

// A tooltip line written across the label column; the value column stays empty.
void AddSkillInfoText(int &lineCount, const char *format, ...)
{
	char text[256];
	va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	Priston::Text::Append(szSkillInfoBuff, text);
	Priston::Text::Append(szSkillInfoBuff2, "\r");
	++lineCount;
}
}

int cSKILL::ShowSkillInfo(sSKILL *pSkill , sSKILLBOX *pSkillBox ,  int Icon )
{
	
	if(ShowSkillUpInfo)return TRUE;
	
	int PlusMinD = 0;
	int PlusMaxD = 0;

	int DivideMin = 8;
	int DivideMax = 4;

	int sinTemp1 = 0;
	int sinTemp2 = 0;
	int LeftSpot = 0;
	int RightSpot = 0;

	int TempPoint = 0;

	int i=0;
	int j=0;

	//
	int TempLife=0,TempMana=0;

	

	int LineCount=0;
	for(int p=0;p<6;p++)
		SkillDocLineCnt[p] = 0;
	for ( int p = 0; p<10; p++ )
		SkillIconIndex[p] = 0;
	int CopyCount=0;
	int	SkillDoclen=0;
	NextSkillLevelLine = 0;   //다음 레벨 Text라인 
	SkillUseWeaponClass = 0;  //사용가능 아이템 Text 라인 
	SkillInconCnt = 0;
	char szTempSkillDoc[256];
	char szTempSkillDoc2[256];

	char *szTemp = "\r";
	memset(&szTempSkillDoc,0,sizeof(szTempSkillDoc));
	memset(&szTempSkillDoc2,0,sizeof(szTempSkillDoc2));
	memset(&szSkillInfoBuff,0,sizeof(szSkillInfoBuff)); //버퍼 초기화 
	memset(&szSkillInfoBuff2,0,sizeof(szSkillInfoBuff2)); //버퍼 초기화 

	////////////기본 공격 
	if(pSkill->CODE == SKILL_NORMAL_ATTACK){ 
		std::snprintf(szSkillInfoBuff, Priston::Text::Capacity(szSkillInfoBuff),"%s\r",NormalAttckName); 
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;
		GetInfoBoxSize(pSkillBox,LineCount);
		return TRUE;

	}
	
	
	if(pSkill->Point){     
		if(pSkill->CODE == SKILL_FORCE_ORB || pSkill->CODE == CHANGE_JOB3_QUEST || pSkill->CODE == CHANGE_JOB5_QUEST || pSkill->CODE == CHANGE_ELEMENTARY_QUEST){
			std::snprintf(szSkillInfoBuff, Priston::Text::Capacity(szSkillInfoBuff),"%s\r",pSkill->Skill_Info.SkillName); //스킬 이름 
		}
		else{
			std::snprintf(szSkillInfoBuff, Priston::Text::Capacity(szSkillInfoBuff),"%s LV:%d\r",pSkill->Skill_Info.SkillName,pSkill->Point); //스킬 이름 
		}
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;

		if(pSkill->Point < 10){
			if(!Icon){
				std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),RequirLevel3,pSkill->Skill_Info.RequireLevel+(pSkill->Point*2)); //스킬 이름 
				Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc2);
				Priston::Text::Copy(szTempSkillDoc2,"\r");
				Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
				LineCount++;
			}
		}

	}
	else{
		if(pSkill->CODE == CLANSKILL_ABSORB       || pSkill->CODE == CLANSKILL_EVASION   || pSkill->CODE == CLANSKILL_ATTACK||
		   pSkill->CODE == SCROLL_INVULNERABILITY || pSkill->CODE == SCROLL_CRITICAL     ||pSkill->CODE == SCROLL_EVASION||
		   pSkill->CODE == STONE_R_FIRECRYTAL     || pSkill->CODE == STONE_R_ICECRYTAL   ||pSkill->CODE == STONE_R_LINGHTINGCRYTAL ||
		   pSkill->CODE == STONE_A_FIGHTER        || pSkill->CODE == STONE_A_MECHANICIAN ||pSkill->CODE == STONE_A_PIKEMAN         ||pSkill->CODE == STONE_A_ARCHER ||
		   pSkill->CODE == STONE_A_KNIGHT         || pSkill->CODE == STONE_A_ATALANTA    ||pSkill->CODE == STONE_A_MAGICIAN        ||pSkill->CODE == STONE_A_PRIESTESS||
		   pSkill->CODE == SCROLL_P_INVULNERABILITY || pSkill->CODE == SCROLL_P_CRITICAL ||pSkill->CODE == SCROLL_P_EVASION  ||
		   pSkill->CODE == BOOSTER_ITEM_LIFE	  || pSkill->CODE == BOOSTER_ITEM_MANA	 ||pSkill->CODE == BOOSTER_ITEM_STAMINA ) // 박재원 - 부스터 아이템
		{
			std::snprintf(szSkillInfoBuff, Priston::Text::Capacity(szSkillInfoBuff),"%s\r",pSkill->Skill_Info.SkillName); //스킬 이름 
		}
		else{
			std::snprintf(szSkillInfoBuff, Priston::Text::Capacity(szSkillInfoBuff),RequirLevel,pSkill->Skill_Info.SkillName,pSkill->Skill_Info.RequireLevel+(pSkill->Point*2)); //스킬 이름 
		}
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;

	}
	
	SkillDoclen = lstrlen(pSkill->Skill_Info.SkillDoc); //길이를 구한다 

	BYTE ch;
	int StrCnt;
	int cnt,cnt2;


	cnt2 = 0;
	StrCnt = 0;
	for( cnt=0;cnt<SkillDoclen;cnt++ ) {
		ch = (BYTE)pSkill->Skill_Info.SkillDoc[cnt];

		if ( ch>=0x80 ) {
			szTempSkillDoc[cnt2++] = pSkill->Skill_Info.SkillDoc[cnt++];
			szTempSkillDoc[cnt2++] = pSkill->Skill_Info.SkillDoc[cnt];
			StrCnt+=2;
		}
		else {
			szTempSkillDoc[cnt2++] = pSkill->Skill_Info.SkillDoc[cnt];
			StrCnt++;
		}
		if ( StrCnt>30 ) {
			StrCnt = 0;
			szTempSkillDoc[cnt2++] = '\r';
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			SkillDocLineCnt[LineCount-2] = LineCount;
		}
	}
	SkillDocLineCnt[LineCount+1-2] = LineCount+1; //라인 보정 


	Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
	Priston::Text::Append(szSkillInfoBuff,szTemp);   
	Priston::Text::Copy(szTempSkillDoc2,"\r");
	Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
	LineCount++;
	// 장별 - 초 -> 한국어 들어가 있는 것 수정
	if( pSkill->CODE == SCROLL_P_CRITICAL || pSkill->CODE == SCROLL_P_EVASION )		// pluto 페이틀 스크롤 어버트 스크롤 시간 표시
	{
		AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r", 3600, SecName);
	}

	else if(pSkill->CODE == BOOSTER_ITEM_LIFE || pSkill->CODE == BOOSTER_ITEM_MANA || pSkill->CODE == BOOSTER_ITEM_STAMINA) 
	{// 박재원 - 부스터 아이템 시간 표시
		AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",pSkill->UseTime,SecName);
	}

	Priston::Text::Append(szSkillInfoBuff,"\r");   
	Priston::Text::Copy(szTempSkillDoc2,"\r");
	Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
	LineCount++;

	

	if(pSkill->Skill_Info.UseWeaponCode[0]){ //특정 무기만 사용될경우  
		Priston::Text::Copy(szTempSkillDoc,UseItemGroupName);
		Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;
		SkillUseWeaponClass = LineCount;
		for(i=0;i<8;i++){
			if(pSkill->Skill_Info.UseWeaponCode[i]){
				for(int j=0; j < 10 ; j++){
					if(pSkill->Skill_Info.UseWeaponCode[i] == UseSkillItemInfo[j]){
						SkillIconIndex[i] = j;
						SkillIconPosi.y = (LineCount*17)+2;
						SkillInconCnt++;
						
					}
				}
			}
		}
	}
	if(SkillInconCnt){ 
		SkillIconPosi.x = ((14*16) - (SkillInconCnt*18))/2;
		Priston::Text::Append(szSkillInfoBuff,"\r"); 
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;
		Priston::Text::Append(szSkillInfoBuff,"\r"); 
		Priston::Text::Copy(szTempSkillDoc2,"\r");
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;

	}

	//몬스터에 추가데미지 출력
	MonsterDamageLine = 0;
	ChainDamageLine = 0;

	switch(pSkill->CODE){   
		case SKILL_MECHANIC_BOMB:
			AddSkillInfoText(LineCount, "(%s.%s VS %d%s %s",Mutant7,Mechanic7,50,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_SPARK:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mechanic7,50,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_BRUTAL_SWING:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Demon7,40,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_JUMPING_CRASH:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Demon7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_EXPANSION:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mutant7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_SWORD_BLAST:
			AddSkillInfoText(LineCount, "(%s.%s VS %d%s %s",Nomal7,Mutant7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_PIERCING:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mutant7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_TWIST_JAVELIN:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Demon7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_FIRE_JAVELIN:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mutant7,50,"%",MonsterAddDamageFire);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_WIND_ARROW:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Nomal7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_PERFECT_AIM:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Demon7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_METAL_ARMOR:
			//흡수량 인계
			AddSkillInfoText(LineCount, "(%s %d%s %s",PhysicalAbsorb3,120,"%",ChainDamage3);
			ChainDamageLine = LineCount;
		break;
		case SKILL_SPARK_SHIELD:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mechanic7,50,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;

			//데미지 인계

		break;
		case SKILL_AVANGING_CRASH:
			//크리티컬 인계
			AddSkillInfoText(LineCount, "(%s %d%s %s",BrutalSwingCritical3,50,"%",ChainDamage3);
			ChainDamageLine = LineCount;
		break;
		case SKILL_LIGHTNING_JAVELIN:
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Undead7,50,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_IMPULSION:     //메카닉 몹에 30%가중
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mechanic7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_MAGNETIC_SPHERE: //메카닉 몹에 30%가중
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Mechanic7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
		break;
		case SKILL_DETORYER:       //디먼형 몹에 30%가중
			AddSkillInfoText(LineCount, "(%s VS %d%s %s",Demon7,30,"%",MonsterAddDamage2);
			MonsterDamageLine = LineCount;
        break;
		case SKILL_HALL_OF_VALHALLA: //Triumph100%인계
			AddSkillInfoText(LineCount, "(%s %d%s %s",Triumph4,100,"%",ChainDamage3);
			ChainDamageLine = LineCount;
		break;
		case SKILL_GODLY_SHIELD:    //디바인 쉴드 블록율 100%인계
			AddSkillInfoText(LineCount, "(%s %d%s %s",DivineShield4,100,"%",ChainDamage3);
			ChainDamageLine = LineCount;
		break;
	}


	for(i=0;i<2;i++){
		if(i == 1 && Icon )break;
		if(i==1 && pSkill->Point == SKILL_POINT_MAX)break;
		if(i==0 && !pSkill->Point)continue;
		if(i==1 ){
			Priston::Text::Append(szSkillInfoBuff,NextLevelText); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			NextSkillLevelLine = LineCount;
		}

		// 장별 - 초 -> 한국어 들어가 있는 것 수정
		switch(pSkill->CODE){
		/////////////////////메카니션 
		case SKILL_EXTREME_SHIELD:	
			AddSkillInfoLine(LineCount, IncreBlock, "%d%s\r",SkillLevels<SKILL_EXTREME_SHIELD, SkillColumn::BlockRate>()[pSkill->Point+i-1],"%");
			
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_EXTREME_SHIELD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;

		case SKILL_MECHANIC_BOMB:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_MECHANIC_BOMB, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_MECHANIC_BOMB, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_MECHANIC_BOMB, SkillColumn::AttackRange>()[pSkill->Point+i-1]);
			break;

		case SKILL_PHYSICAL_ABSORB:
			AddSkillInfoLine(LineCount, IncreAsorb, "%d-%d\r",SkillLevelRanges<SKILL_PHYSICAL_ABSORB, SkillColumn::Absorb>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_PHYSICAL_ABSORB, SkillColumn::Absorb>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_PHYSICAL_ABSORB, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_POISON_ATTRIBUTE:
			AddSkillInfoLine(LineCount, PoisonName, "%d\r",SkillLevels<SKILL_POISON_ATTRIBUTE, SkillColumn::Percent>()[pSkill->Point+i-1]);

			break;

		case SKILL_GREAT_SMASH:
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",SkillLevels<SKILL_GREAT_SMASH, SkillColumn::AttackRate>()[pSkill->Point+i-1]);
			
			AddSkillInfoLine(LineCount, AddMaxDamage, "%d-%d\r",SkillLevels<SKILL_GREAT_SMASH, SkillColumn::AddDamage>()[pSkill->Point+i-1],SkillLevels<SKILL_GREAT_SMASH, SkillColumn::AddDamage>()[pSkill->Point+i-1]+sinChar->Strength/5);
			
			AddSkillInfoLine(LineCount, DamageAddName, "%d\r",SkillLevels<SKILL_GREAT_SMASH, SkillColumn::AddDamage>()[pSkill->Point+i-1]);

			break;

			
		case SKILL_MAXIMIZE:
			AddSkillInfoLine(LineCount, Max_DamageIncre, "%d%s\r",SkillLevels<SKILL_MAXIMIZE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_MAXIMIZE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;

		case SKILL_AUTOMATION:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_AUTOMATION, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d\r",SkillLevels<SKILL_AUTOMATION, SkillColumn::Speed>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_AUTOMATION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		

		case SKILL_SPARK:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d+(LV/5)\r",SkillLevelRanges<SKILL_SPARK, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SPARK, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_SPARK, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;

		case SKILL_METAL_ARMOR:

			AddSkillInfoLine(LineCount, AddDefense8, "%d%s\r",SkillLevels<SKILL_METAL_ARMOR, SkillColumn::Defense>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_METAL_ARMOR, SkillColumn::Time>()[pSkill->Point+i-1],SecName);


			break;
		case SKILL_GRAND_SMASH:

			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",SkillLevels<SKILL_GRAND_SMASH, SkillColumn::AttackRate>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_GRAND_SMASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			break;
		case SKILL_MECHANIC_WEAPON:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_MECHANIC_WEAPON, SkillColumn::Mastery>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			break;
		case SKILL_SPARK_SHIELD:


			AddSkillInfoLine(LineCount, SparkDamage10, "%d%s\r",SkillLevels<SKILL_SPARK_SHIELD, SkillColumn::Damage>()[pSkill->Point+i-1],"%");


			AddSkillInfoLine(LineCount, SheildDefense, "%d\r",SkillLevels<SKILL_SPARK_SHIELD, SkillColumn::Defense>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SPARK_SHIELD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

			break;

		// Assassin
		case SKILL_STINGER:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_STINGER, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_STINGER, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			break;
		case SKILL_RUNNING_HIT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_RUNNING_HIT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_DAGGER_MASTERY:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_DAGGER_MASTERY, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_WISP:
			AddSkillInfoLine(LineCount, sinDecreDamage, "%d%s\r",SkillLevels<SKILL_WISP, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_WISP, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_WISP, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_VENOM_TALON:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_VENOM_TALON, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_ALAS:
			AddSkillInfoLine(LineCount, IncreEvasionPercent4, "%d%s\r",SkillLevels<SKILL_ALAS, SkillColumn::Evasion>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ALAS, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_SOUL_SHOCK:
			AddSkillInfoLine(LineCount, StunRage, "%d\r",SkillLevels<SKILL_SOUL_SHOCK, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SOUL_SHOCK, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_ATTACK_MASTERY:
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_ATTACK_MASTERY, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AddEvasion4, "%d%s\r",SkillLevels<SKILL_ATTACK_MASTERY, SkillColumn::Evasion>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_SORE_SWORD:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SORE_SWORD, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_BEAT_UP:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BEAT_UP, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_INPES:
			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d%s\r",SkillLevels<SKILL_INPES, SkillColumn::Speed>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_INPES, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_BLIND:
			AddSkillInfoLine(LineCount, AfterDamage7, "%d%s\r",SkillLevels<SKILL_BLIND, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, MonsterSight7, "%d%s\r",SkillLevels<SKILL_BLIND, SkillColumn::Sight>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_BLIND, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_FROST_WIND:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_FROST_WIND, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_FATAL_MASTERY:
			AddSkillInfoLine(LineCount, PlusCriticalName, "%d%s\r",SkillLevels<SKILL_FATAL_MASTERY, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_POLLUTION:
			AddSkillInfoLine(LineCount, PoisonDamage3, "%d-%d\r",SkillLevelRanges<SKILL_POLLUTION, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_POLLUTION, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_POLLUTION, SkillColumn::Hits>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, poisoningTime, "%d%s\r",SkillLevels<SKILL_POLLUTION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_POLLUTION, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_PASTING_SHADOW:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_PASTING_SHADOW, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;

		// Shaman
		case SKILL_DARK_BOLT:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_DARK_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_DARK_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_DARK_BOLT, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_DARK_WAVE:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_DARK_WAVE, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_DARK_WAVE, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_DARK_WAVE, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_DARK_WAVE, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;
		case SKILL_CURSE_LAZY:
			AddSkillInfoLine(LineCount, DecreSpeed4, "%d%s\r",SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Speed>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Area>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_INNER_PEACE:
			AddSkillInfoLine(LineCount, IncreMana5, "%d%s\r",SkillLevels<SKILL_INNER_PEACE, SkillColumn::Mana>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_SPIRITUAL_FLARE:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_SPIRITUAL_FLARE, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_SPIRITUAL_FLARE, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_SPIRITUAL_FLARE, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_SPIRITUAL_FLARE, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;
		case SKILL_SOUL_MANACLE:
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SOUL_MANACLE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_CHASING_HUNT:
			AddSkillInfoLine(LineCount, IncreArea4, "%d\r",SkillLevels<SKILL_CHASING_HUNT, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_CHASING_HUNT, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_ADVENT_MIGAL:
			AddSkillInfoLine(LineCount, PlusDamageName, "%d\r",SkillLevels<SKILL_ADVENT_MIGAL, SkillColumn::Damage>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ADVENT_MIGAL, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_RAIN_MAKER:
			AddSkillInfoLine(LineCount, AddAbsorb4, "%d\r",SkillLevels<SKILL_RAIN_MAKER, SkillColumn::Absorb>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, DecreMaxMana5, "%d%s\r",SkillLevels<SKILL_RAIN_MAKER, SkillColumn::ManaLoss>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_RAIN_MAKER, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_LAND_OF_GHOST:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_LAND_OF_GHOST, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_LAND_OF_GHOST, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_LAND_OF_GHOST, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;
		case SKILL_HAUNT:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_HAUNT, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_HAUNT, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, LifeAbsorb, "%d%s\r",SkillLevels<SKILL_HAUNT, SkillColumn::LifeAbsorb>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_SCRATCH:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_SCRATCH, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_SCRATCH, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			break;
		case SKILL_RECALL_BLOODYKNIGHT:
			Priston::Text::Copy(szTempSkillDoc,sinAttackType);
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,sinAttackType2[SummonSkillMode(SKILL_RECALL_BLOODYKNIGHT)]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SUMMON_SKILL_TIME,SecName);
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, WolverinRate4, "%d\r",SkillLevels<SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Hit>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, WolverinDefense4, "%d\r",SkillLevels<SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Defense>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, WolverinLife4, "%d\r",SkillLevels<SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Life>()[pSkill->Point+i-1]);
			break;
		case SKILL_JUDGEMENT:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_JUDGEMENT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_JUDGEMENT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_JUDGEMENT, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_ADVENT_MIDRANDA:
			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d%s\r",SkillLevels<SKILL_ADVENT_MIDRANDA, SkillColumn::Speed>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ADVENT_MIDRANDA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_MOURNING_OF_PRAY:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_MOURNING_OF_PRAY, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_MOURNING_OF_PRAY, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_MOURNING_OF_PRAY, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;

		// Martial Artist
		case SKILL_LOW_KICK:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_LOW_KICK, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_LOW_KICK, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			break;
		case SKILL_STRENGTH_MASTERY:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_STRENGTH_MASTERY, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_DOUBLE_BACKSPIN_BLOW:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_DOUBLE_BACKSPIN_BLOW, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_HYPER_PUNCH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_HYPER_PUNCH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_HYPER_PUNCH, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_RAGE:
			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d%s\r",SkillLevels<SKILL_RAGE, SkillColumn::Speed>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_RAGE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_TWISTER_KICK:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TWISTER_KICK, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_TWISTER_KICK, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_ELBOW_RUSH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_ELBOW_RUSH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_STAMINA_MASTERY:
			AddSkillInfoLine(LineCount, sinAddStamina, "%d%s\r",SkillLevels<SKILL_STAMINA_MASTERY, SkillColumn::Stamina>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_STAMINA_MASTERY, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_DEEP_BREATH:
			AddSkillInfoLine(LineCount, LifeUp4, "%d\r",SkillLevels<SKILL_DEEP_BREATH, SkillColumn::Life>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_DEEP_BREATH, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_TIGER_CANNON:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TIGER_CANNON, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_WAR_CRY:
			AddSkillInfoLine(LineCount, sinDecreDamage, "%d%s\r",SkillLevels<SKILL_WAR_CRY, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, MonstervsSubCritical4, "%d\r",SkillLevels<SKILL_WAR_CRY, SkillColumn::Critical>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_WAR_CRY, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_WAR_CRY, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_LEAP_SMASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_LEAP_SMASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_BARRAGE:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BARRAGE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_NERVES_OF_STEEL:
			AddSkillInfoLine(LineCount, IncreDefense, "%d%s\r",SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Defense>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AddAbsorb4, "%d\r",SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_SHOULDER_CHARGE:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SHOULDER_CHARGE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_SHOULDER_CHARGE, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_TYPHOON_KICK:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TYPHOON_KICK, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_TYPHOON_KICK, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			break;
		// Tier 5 of the new classes
		case SKILL_SHADOW_BOMB:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_SHADOW_BOMB, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SHADOW_BOMB, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_LAND_MINING, SkillColumn::Rate>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::MaxHits>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_RISING_SLASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_RISING_SLASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_VIOLENT_STAB:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_VIOLENT_STAB, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_STORM:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_STORM, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_CREED:
			AddSkillInfoLine(LineCount, IncreMana5, "%d%s\r",SkillLevels<SKILL_CREED, SkillColumn::Mana>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, sinAddStamina, "%d%s\r",SkillLevels<SKILL_CREED, SkillColumn::Stamina>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_CREED, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_PRESS_OF_DEITY:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_PRESS_OF_DEITY, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_PRESS_OF_DEITY, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_MOURNING_OF_PRAY, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;
		case SKILL_GHOSTLY_NAIL:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_GHOSTLY_NAIL, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_GHOSTLY_NAIL, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			break;
		case SKILL_HIGH_REGENERATION:
			AddSkillInfoLine(LineCount, IncreLifePercent2, "%d%s\r",SkillLevels<SKILL_HIGH_REGENERATION, SkillColumn::Life>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_DEFENSE_MASTERY:
			AddSkillInfoLine(LineCount, IncreDefense, "%d%s\r",SkillLevels<SKILL_DEFENSE_MASTERY, SkillColumn::Defense>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff,"\r");
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_HUNTING_HAWK:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_HUNTING_HAWK, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_LINE_BREAK:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_LINE_BREAK, SkillColumn::Rate>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_LINE_BREAK, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_LINE_BREAK, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_LINE_BREAK, SkillColumn::MaxHits>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_LINE_BREAK, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_HARD_TRAINING:
			AddSkillInfoLine(LineCount, IncreStrength5, "%d%s\r",SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Strength>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAgility5, "%d%s\r",SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Agility>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreSpirit5, "%d%s\r",SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Spirit>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, PartyArea7, "%d\r",SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		// Mechanician and Fighter tier 5
		case SKILL_LAND_MINING:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_LAND_MINING, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_LAND_MINING, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_LAND_MINING, SkillColumn::Rate>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_LAND_MINING, SkillColumn::MaxHits>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_LAND_MINING, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_HYPER_SONIC:
			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d%s\r",SkillLevels<SKILL_HYPER_SONIC, SkillColumn::Speed>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HYPER_SONIC, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_ROLLING_SMASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::Rating>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::RatingPercent>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_POWER_ENHANCEMENT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, PartyArea7, "%d\r",SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_DOWN_HIT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_DOWN_HIT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_DOWN_HIT, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_POWER_DASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_POWER_DASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_POWER_DASH, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_MORTAL_BLOW:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AreaDamage4, "%d-%d\r",SkillLevelRanges<SKILL_MORTAL_BLOW, SkillColumn::AreaDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_MORTAL_BLOW, SkillColumn::AreaDamage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::MaxHits>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_BLOODY_BERSERKER:
			AddSkillInfoLine(LineCount, PlusDamageName, "%d\r",SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Damage>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, SubAbsorb4, "%d\r",SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Absorb>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		// Pikeman and Archer tier 5
		case SKILL_DANCING_REAPER:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_DANCING_REAPER, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_FINAL_SPEAR:
			AddSkillInfoLine(LineCount, AreaDamage4, "%d-%d\r",SkillLevelRanges<SKILL_FINAL_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_FINAL_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_AMPLIFIED:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_AMPLIFIED, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_AMPLIFIED, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, SubAbsorb4, "%d\r",SkillLevels<SKILL_AMPLIFIED, SkillColumn::Absorb>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_AMPLIFIED, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_SIDE_SPIN_ATTACK:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SIDE_SPIN_ATTACK, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, LifeAbsorb, "%d%s\r",SkillLevels<SKILL_SIDE_SPIN_ATTACK, SkillColumn::LifeAbsorb>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_EVADE_SHOT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_EVADE_SHOT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_EVADE_SHOT, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_THUNDER_ROOP:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_NATURE_SPLASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_NATURE_SPLASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_NATURE_SPLASH, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_CIRCLE_TRAP:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Range>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, MonsterSubSpeed4, "%d%s\r",SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Slow>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%.1f%s\r",SkillLevelRates<SKILL_CIRCLE_TRAP, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		// Knight and Atalanta tier 5
		case SKILL_SOUL_BREAKER:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SOUL_BREAKER, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",SkillLevels<SKILL_SOUL_BREAKER, SkillColumn::Accuracy>()[pSkill->Point+i-1]);
			break;
		case SKILL_CRESCENT_MOON:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_SAINT_BLADE:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SAINT_BLADE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, UndeadDamage3, "%d%s\r",SkillLevels<SKILL_SAINT_BLADE, SkillColumn::Undead>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_HOLY_BENEDIC:
			AddSkillInfoLine(LineCount, UndeadDamage3, "%d%s\r",SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_TALARIA:
			AddSkillInfoLine(LineCount, AddSpeed7, "%d\r",SkillLevels<SKILL_TALARIA, SkillColumn::Speed>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_TALARIA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_GALAXY_COUP:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Accuracy>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_SUMMON_ARCUDA:
			Priston::Text::Copy(szTempSkillDoc,sinAttackType);
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,sinAttackType2[SummonSkillMode(SKILL_SUMMON_ARCUDA)]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SUMMON_SKILL_TIME,SecName);
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_SUMMON_ARCUDA, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SUMMON_ARCUDA, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, WolverinRate4, "%d\r",SkillLevels<SKILL_SUMMON_ARCUDA, SkillColumn::Hit>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, WolverinDefense4, "%d+(%d)\r",SkillLevels<SKILL_SUMMON_ARCUDA, SkillColumn::Defense>()[pSkill->Point+i-1],(sinChar->Dexterity*2));
			AddSkillInfoLine(LineCount, WolverinLife4, "%d\r",SkillLevels<SKILL_SUMMON_ARCUDA, SkillColumn::Life>()[pSkill->Point+i-1]);
			break;
		case SKILL_SNIPPY_FEAR:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		// Priestess and Magician tier 5
		case SKILL_SPIRIT_IMPACT:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_SPIRIT_IMPACT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_SPIRIT_IMPACT, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_SPIRIT_IMPACT, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_PIERCING_ICE:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_PIERCING_ICE, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_PIERCING_ICE, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_PIERCING_ICE, SkillColumn::Percent>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_SUMMON_RAMIEL:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_SUMMON_RAMIEL, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SUMMON_RAMIEL, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, UserBlockPercent4, "%d%s\r",SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Block>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AttackDelay3, "%d\r",SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Delay>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_BLESSING_KRISHNA:
			AddSkillInfoLine(LineCount, IncreDefense, "%d%s\r",SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Defense>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AddAbsorb4, "%d\r",SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Absorb>()[pSkill->Point+i-1]);
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_SILRAPHIM:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelSpells<SKILL_SILRAPHIM, SkillColumn::Damage>()[pSkill->Point+i-1].Base[0],SkillLevelSpells<SKILL_SILRAPHIM, SkillColumn::Damage>()[pSkill->Point+i-1].Base[1]);
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_SILRAPHIM, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
		case SKILL_VIS_TENUS:
			AddSkillInfoLine(LineCount, DecreLifeName, "%d%s\r",SkillLevels<SKILL_VIS_TENUS, SkillColumn::Life>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, sinDecreDamage, "%d%s\r",SkillLevels<SKILL_VIS_TENUS, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_VIS_TENUS, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		case SKILL_PRIMA_IGNIS:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_PRIMA_IGNIS, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_PRIMA_IGNIS, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_PRIMA_IGNIS, SkillColumn::Percent>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_THIRD_ANIMA:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, DecreMaxMana5, "%d%s\r",SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::ManaLoss>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;
		/////////////////////파이터 
		case SKILL_MELEE_MASTERY: 
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_MELEE_MASTERY, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			break;
		case SKILL_FIRE_ATTRIBUTE:
			AddSkillInfoLine(LineCount, FireName, "%d\r",SkillLevels<SKILL_FIRE_ATTRIBUTE, SkillColumn::Percent>()[pSkill->Point+i-1]);

			break;
		case SKILL_RAVING:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_RAVING, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, HitNumName, "%d\r",SkillLevels<SKILL_RAVING, SkillColumn::Speed>()[pSkill->Point+i-1]);

			Priston::Text::Copy(szTempSkillDoc,DecreLifeName);
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);

			sinTemp1 = (int)(SkillLevelRates<SKILL_RAVING, SkillColumn::UseLife>()[pSkill->Point+i-1]*10);
			RightSpot = sinTemp1 %10;
			LeftSpot  = (sinTemp1-RightSpot)/10;

			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d%s\r",LeftSpot,RightSpot,"%");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			break;
		case SKILL_IMPACT:
			AddSkillInfoLine(LineCount, Attck_RateAdd, "%d\r",SkillLevels<SKILL_IMPACT, SkillColumn::AttackRating>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_IMPACT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;

		case SKILL_TRIPLE_IMPACT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TRIPLE_IMPACT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, HitNumName, "%d\r",SkillLevels<SKILL_TRIPLE_IMPACT, SkillColumn::Hit>()[pSkill->Point+i-1]);
			break;

		case SKILL_BRUTAL_SWING:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BRUTAL_SWING, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_BRUTAL_SWING, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_ROAR:
			AddSkillInfoLine(LineCount, StunRage, "%d\r",SkillLevels<SKILL_ROAR, SkillColumn::Range>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ROAR, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			break;

		case SKILL_RAGE_OF_ZECRAM:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_RAGE_OF_ZECRAM, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, FireAttackDamageAdd, "%d%s\r",SkillLevels<SKILL_RAGE_OF_ZECRAM, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;

		case SKILL_CONCENTRATION:
			AddSkillInfoLine(LineCount, Attck_RateAdd5, "%d\r",SkillLevels<SKILL_CONCENTRATION, SkillColumn::AttackRate>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_CONCENTRATION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			

			break;

		case SKILL_AVANGING_CRASH:
			AddSkillInfoLine(LineCount, AddAttack_Rate9, "%d%s\r",SkillLevels<SKILL_AVANGING_CRASH, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_AVANGING_CRASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			break;
		case SKILL_SWIFT_AXE:

			AddSkillInfoLine(LineCount, Attack_SpeedAdd, "%d%s\r",SkillLevels<SKILL_SWIFT_AXE, SkillColumn::Speed>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SWIFT_AXE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

			break;
		case SKILL_BONE_CRASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BONE_CRASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DemonDamage4, "%d%s\r",SkillLevels<SKILL_BONE_CRASH, SkillColumn::DemonDamage>()[pSkill->Point+i-1],"%");

			break;
			
		/////////////////////파이크맨
		case SKILL_PIKE_WIND:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_PIKE_WIND, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_PIKE_WIND, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, Push_AreaName, "%d\r",SkillLevels<SKILL_PIKE_WIND, SkillColumn::PushLength>()[pSkill->Point+i-1]);
			break;

		case SKILL_ICE_ATTRIBUTE:
			AddSkillInfoLine(LineCount, IceName, "%d\r",SkillLevels<SKILL_ICE_ATTRIBUTE, SkillColumn::Percent>()[pSkill->Point+i-1]);
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


			break;
		case SKILL_CRITICAL_HIT:
			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_CRITICAL_HIT, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			break;

		case SKILL_JUMPING_CRASH:
			AddSkillInfoLine(LineCount, Attck_RateAdd, "%d%s\r",SkillLevels<SKILL_JUMPING_CRASH, SkillColumn::AttackRating>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, PlusDamageName, "%d%s\r",SkillLevels<SKILL_JUMPING_CRASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;

		case SKILL_GROUND_PIKE:

			AddSkillInfoLine(LineCount, sinG_Pike_Time3, "%d\r",SkillLevels<SKILL_GROUND_PIKE, SkillColumn::Time>()[pSkill->Point+i-1]);


			AddSkillInfoLine(LineCount, IceAttackDamageAdd, "%d-%d\r",SkillLevelRanges<SKILL_GROUND_PIKE, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_GROUND_PIKE, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_GROUND_PIKE, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;

		case SKILL_TORNADO:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TORNADO, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_TORNADO, SkillColumn::Range>()[pSkill->Point+i-1]);
			break;
	
		case SKILL_WEAPONE_DEFENCE_MASTERY:
			AddSkillInfoLine(LineCount, DefenseRateIncre, "%d%s\r",SkillLevels<SKILL_WEAPONE_DEFENCE_MASTERY, SkillColumn::Block>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


			break;

		case SKILL_EXPANSION:
			AddSkillInfoLine(LineCount, WeaponSizeName, "%d%s\r",SkillLevels<SKILL_EXPANSION, SkillColumn::Size>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_EXPANSION, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			break;
		case SKILL_VENOM_SPEAR:
			PlusMinD = 0;
			PlusMaxD = 0;

			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			AddSkillInfoLine(LineCount, PoisonDamage3, "%d-%d\r",SkillLevelRanges<SKILL_VENOM_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_VENOM_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			
			AddSkillInfoLine(LineCount, PikeNum4, "%d%s",SkillLevels<SKILL_VENOM_SPEAR, SkillColumn::Num>()[pSkill->Point+i-1],sinNumCount3);

			AddSkillInfoLine(LineCount, poisoningTime, "%d%s\r",SkillLevels<SKILL_VENOM_SPEAR, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_VENOM_SPEAR, SkillColumn::Range>()[pSkill->Point+i-1]);

			break;

		case SKILL_VANISH:

			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s",AfterDamage7);       
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d%s\r",SkillLevels<SKILL_VANISH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, MonsterSight7, "%d%s\r",SkillLevels<SKILL_VANISH, SkillColumn::Range>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_VANISH, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

			break;

		case SKILL_CRITICAL_MASTERY:
			AddSkillInfoLine(LineCount, PlusCriticalName, "%d%s\r",SkillLevels<SKILL_CRITICAL_MASTERY, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			
			break;

		case SKILL_CHAIN_LANCE:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_CHAIN_LANCE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			/*
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",Chain_Lance_AttackRate[pSkill->Point+i-1]);
			*/
			break;

		///////////////////// 아쳐 
		case SKILL_SCOUT_HAWK:  
			AddSkillInfoLine(LineCount, Attck_RateAdd, "%d%s\r",SkillLevels<SKILL_SCOUT_HAWK, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, HwakRotationNum, "%d%s\r",SkillLevels<SKILL_SCOUT_HAWK, SkillColumn::Time>()[pSkill->Point+i-1],sinNum7);
			break;
		case SKILL_SHOOTING_MASTERY:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SHOOTING_MASTERY, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


			break;
		case SKILL_WIND_ARROW:
			AddSkillInfoLine(LineCount, WeaponSpeedAddName, "%d\r",SkillLevels<SKILL_WIND_ARROW, SkillColumn::Speed>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_WIND_ARROW, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			break;
		case SKILL_PERFECT_AIM:
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_PERFECT_AIM, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DamageAddName, "%d+(LV/%d)\r",SkillLevels<SKILL_PERFECT_AIM, SkillColumn::Damage>()[pSkill->Point+i-1],SkillLevels<SKILL_PERFECT_AIM, SkillColumn::LevelDivisor>()[pSkill->Point+i-1]);
			break;
		case SKILL_DIONS_EYE:
			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_DIONS_EYE, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			break;

		case SKILL_FALCON:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_FALCON, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_FALCON, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d\r",SkillLevels<SKILL_FALCON, SkillColumn::Time>()[pSkill->Point+i-1]);
			break;

		case SKILL_ARROW_OF_RAGE:

			AddSkillInfoLine(LineCount, DamageAddName, "LV/%d\r",SkillLevels<SKILL_ARROW_OF_RAGE, SkillColumn::Damage>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_ARROW_OF_RAGE, SkillColumn::Area>()[pSkill->Point+i-1]);
			break;

		case SKILL_AVALANCHE:
			AddSkillInfoLine(LineCount, WeaponSpeedAddName, "%d\r",SkillLevels<SKILL_AVALANCHE, SkillColumn::Speed>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_AVALANCHE, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, SeriesShootingCount, "%d\r",SkillLevels<SKILL_AVALANCHE, SkillColumn::ArrowNum>()[pSkill->Point+i-1]);
			break;
		case SKILL_ELEMENTAL_SHOT:
			AddSkillInfoLine(LineCount, FireDamage, "%d-%d\r",SkillLevelRanges<SKILL_ELEMENTAL_SHOT, SkillColumn::Fire>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_ELEMENTAL_SHOT, SkillColumn::Fire>()[pSkill->Point+i-1][1]);


			AddSkillInfoLine(LineCount, LightningDamage, "%d-%d\r",SkillLevelRanges<SKILL_ELEMENTAL_SHOT, SkillColumn::Lightning>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_ELEMENTAL_SHOT, SkillColumn::Lightning>()[pSkill->Point+i-1][1]);

			break;

		case SKILL_GOLDEN_FALCON:
			AddSkillInfoLine(LineCount, SpiritFalconDamage2, "%d%s\r",SkillLevels<SKILL_GOLDEN_FALCON, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			Priston::Text::Copy(szTempSkillDoc,LifeGegenPlus);     
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			sinTemp1 = (int)(SkillLevelRates<SKILL_GOLDEN_FALCON, SkillColumn::LifeRegen>()[pSkill->Point+i-1]*10);
			RightSpot = sinTemp1 %10;
			LeftSpot  = (sinTemp1-RightSpot)/10;
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d\r",LeftSpot,RightSpot);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, CountinueTime, "%d\r",SkillLevels<SKILL_GOLDEN_FALCON, SkillColumn::Time>()[pSkill->Point+i-1]);

			break;

		case SKILL_BOMB_SHOT:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BOMB_SHOT, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DemonDamage4, "%d%s\r",SkillLevels<SKILL_BOMB_SHOT, SkillColumn::DemonDamage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, PlusDamage4, "%d-%d\r",SkillLevelRanges<SKILL_BOMB_SHOT, SkillColumn::AddDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_BOMB_SHOT, SkillColumn::AddDamage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, Area18, "%d\r",SkillLevels<SKILL_BOMB_SHOT, SkillColumn::Area>()[pSkill->Point+i-1]);

			break;
		case SKILL_PERFORATION:
/*
			AddSkillInfoLine(LineCount, PiercingPercent, "%d%s\r",Perforation_Percent[pSkill->Point+i-1],"%");
*/

			AddSkillInfoLine(LineCount, AddShootingRange, "%d\r",SkillLevels<SKILL_PERFORATION, SkillColumn::AttackRange>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_PERFORATION, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_PERFORATION, SkillColumn::Critical>()[pSkill->Point+i-1],"%");
/*
			//사정거리 빠졌음 (잠쉬 대기)
			AddSkillInfoLine(LineCount, AddShootingRange, "%d\r",30);
*/
			break;

			
			/*********************모라이온************************************/
		
		//////////////// 나이트 그룹 
		case SKILL_SWORD_BLAST:
			AddSkillInfoLine(LineCount, DamageName, "%d-%d(+LV/2)\r",SkillLevelRanges<SKILL_SWORD_BLAST, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SWORD_BLAST, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
			/*
			lstrcpy(szTempSkillDoc,sinMaxDamageAdd);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"LV/3\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			*/

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_SWORD_BLAST, SkillColumn::ShootingRange>()[pSkill->Point+i-1]);
			/*
			lstrcpy(szTempSkillDoc,sinDamagePiercing);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			*/
		break;
		case SKILL_HOLY_BODY:
			AddSkillInfoLine(LineCount, IncreAsorb, "%d%s\r",SkillLevels<SKILL_HOLY_BODY, SkillColumn::Absorb>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HOLY_BODY, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_PHYSICAL_TRANING: 
			AddSkillInfoLine(LineCount, sinAddStamina, "%d%s\r",SkillLevels<SKILL_PHYSICAL_TRANING, SkillColumn::Stamina>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


		break;
		case SKILL_DOUBLE_CRASH:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_DOUBLE_CRASH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_DOUBLE_CRASH, SkillColumn::Critical>()[pSkill->Point+i-1],"%");

		break;
		case SKILL_HOLY_VALOR:
			AddSkillInfoLine(LineCount, PartyArea7, "%d\r",300);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_HOLY_VALOR, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HOLY_VALOR, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_BRANDISH:
			AddSkillInfoLine(LineCount, Area17, "%d\r",SkillLevels<SKILL_BRANDISH, SkillColumn::Range>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_BRANDISH, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			
		break;
		case SKILL_PIERCING:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_PIERCING, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AddAttack_Rate9, "%d\r",SkillLevels<SKILL_PIERCING, SkillColumn::AttackRating>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, PiercingRange, "%d\r",110);
		break;
		case SKILL_DRASTIC_SPIRIT:
			AddSkillInfoLine(LineCount, IncreDefense, "%d%s\r",SkillLevels<SKILL_DRASTIC_SPIRIT, SkillColumn::Defense>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_DRASTIC_SPIRIT, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;

		case SKILL_SWORD_MASTERY:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SWORD_MASTERY, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


		break;
		case SKILL_DIVINE_INHALATION:
			AddSkillInfoLine(LineCount, IncreBlock, "%d%s\r",SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Block>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DamageToLife, "%d%s\r",SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Life>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;

		case SKILL_HOLY_INCANTATION:
			AddSkillInfoLine(LineCount, MyMonster7, "%d%s\r",SkillLevels<SKILL_HOLY_INCANTATION, SkillColumn::Success>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, LifeIncre4, "%d%s\r",SkillLevels<SKILL_HOLY_INCANTATION, SkillColumn::AddLife>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HOLY_INCANTATION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_GRAND_CROSS:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_GRAND_CROSS, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AddAttack_Rate9, "%d%s\r",SkillLevels<SKILL_GRAND_CROSS, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");
			
			AddSkillInfoLine(LineCount, UndeadDamage3, "%d%s\r",SkillLevels<SKILL_GRAND_CROSS, SkillColumn::UndeadDamage>()[pSkill->Point+i-1],"%");
			
		break;



		//////////////// 아탈란타 그룹 
		case SKILL_SHIELD_STRIKE:
			/*
			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",110);
			*/
			Priston::Text::Copy(szTempSkillDoc,sinDamagePiercing);
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, DamageName, "%d-%d(+LV/5)\r",SkillLevelRanges<SKILL_SHIELD_STRIKE, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SHIELD_STRIKE, SkillColumn::Damage>()[pSkill->Point+i-1][1]);


		break;
		
		case SKILL_FARINA:
			AddSkillInfoLine(LineCount, WeaponSpeedAddName, "%d\r",SkillLevels<SKILL_FARINA, SkillColumn::Speed>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d%s\r",SkillLevels<SKILL_FARINA, SkillColumn::AttackRate>()[pSkill->Point+i-1],"(+LV)");

		break;
		case SKILL_THROWING_MASTERY:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_THROWING_MASTERY, SkillColumn::Damage>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

		break;
		case SKILL_VIGOR_SPEAR:
			AddSkillInfoLine(LineCount, sinAddDamage7, "%d-%d+(LV/2)\r",SkillLevelRanges<SKILL_VIGOR_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_VIGOR_SPEAR, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

		break;

		case SKILL_WINDY:
			AddSkillInfoLine(LineCount, IncreWeaponAttack_RateName, "%d%s\r",SkillLevels<SKILL_WINDY, SkillColumn::AttackRating>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AddShootingRange, "%d\r",30);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_WINDY, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
			

		break;
		case SKILL_TWIST_JAVELIN:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_TWIST_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AddAttack_Rate9, "%d%s\r",SkillLevels<SKILL_TWIST_JAVELIN, SkillColumn::AttackRating>()[pSkill->Point+i-1],"%");

		break;
		case SKILL_SOUL_SUCKER:
			AddSkillInfoLine(LineCount, LifeAbsorb, "%d%s\r",SkillLevels<SKILL_SOUL_SUCKER, SkillColumn::Absorb>()[pSkill->Point+i-1],"%");
		break;
		case SKILL_FIRE_JAVELIN:
			AddSkillInfoLine(LineCount, FireDamage, "%d-%d+(LV/3)\r",SkillLevelRanges<SKILL_FIRE_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_FIRE_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
		break;
		case SKILL_SPLIT_JAVELIN:
			AddSkillInfoLine(LineCount, AttackNum3, "%d\r",SkillLevels<SKILL_SPLIT_JAVELIN, SkillColumn::AttackNum>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_SPLIT_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, sinAbilityName[5], "%d%s\r",SkillLevels<SKILL_SPLIT_JAVELIN, SkillColumn::AttackRate>()[pSkill->Point+i-1],"%");


		break;
		
		case SKILL_TRIUMPH_OF_VALHALLA:
			AddSkillInfoLine(LineCount, MaxDamagePlus2, "%d+(LV/4)\r",SkillLevels<SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::Damage>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_LIGHTNING_JAVELIN:
			AddSkillInfoLine(LineCount, LightningAddDamage3, "%d-%d+(LV/3)\r",SkillLevelRanges<SKILL_LIGHTNING_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_LIGHTNING_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1][1]);
		break;
		case SKILL_STORM_JAVELIN:
			AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",SkillLevels<SKILL_STORM_JAVELIN, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

		break;

		//////////////// 프리스티스 
		case SKILL_HEALING: 
			PlusMinD = 0;
			PlusMaxD = 0;
			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/
			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;
			

			AddSkillInfoLine(LineCount, sinAddLife, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_HEALING, SkillColumn::Heal>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_HEALING, SkillColumn::Heal>()[pSkill->Point+i-1][1],PlusMaxD);
		break;
		case SKILL_HOLY_BOLT:
			PlusMinD = 0;
			PlusMaxD = 0;
			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/
			//PlusMinD += sinChar->Spirit/DivideMin;
			//PlusMaxD += sinChar->Spirit/DivideMax;

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;

			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s",DamageName);       
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_HOLY_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_HOLY_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

		break;
		case SKILL_MULTISPARK:
			PlusMinD = 0;
			PlusMaxD = 0;
			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/
			//PlusMinD += sinChar->Spirit/DivideMin;
			//PlusMaxD += sinChar->Spirit/DivideMax;

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;

			AddSkillInfoLine(LineCount, SparkDamage, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_MULTISPARK, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_MULTISPARK, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, SparkNum7, "%d-%d%s",(SkillLevels<SKILL_MULTISPARK, SkillColumn::Num>()[pSkill->Point+i-1]/2)+1,SkillLevels<SKILL_MULTISPARK, SkillColumn::Num>()[pSkill->Point+i-1],sinNumCount3);

		break;
		case SKILL_HOLY_MIND:
			AddSkillInfoLine(LineCount, sinDecreDamage, "%d%s\r",SkillLevels<SKILL_HOLY_MIND, SkillColumn::DecDamage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "15%s\r",SecName);

		break;

		case SKILL_MEDITATION:
			Priston::Text::Copy(szTempSkillDoc,AddManaRegen);     
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			sinTemp1 = (int)(SkillLevelRates<SKILL_MEDITATION, SkillColumn::Regen>()[pSkill->Point+i-1]*10);
			RightSpot = sinTemp1 %10;
			LeftSpot  = (sinTemp1-RightSpot)/10;
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d\r",LeftSpot,RightSpot);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

		break;
		case SKILL_DIVINE_LIGHTNING:
			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",180);

			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;



			AddSkillInfoLine(LineCount, SparkDamage, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_DIVINE_LIGHTNING, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_DIVINE_LIGHTNING, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, LightNum, "%d\r",SkillLevels<SKILL_DIVINE_LIGHTNING, SkillColumn::Num>()[pSkill->Point+i-1]);

		break;
		case SKILL_HOLY_REFLECTION:
			AddSkillInfoLine(LineCount, ReturnDamage, "%d%s\r",SkillLevels<SKILL_HOLY_REFLECTION, SkillColumn::ReturnDamage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HOLY_REFLECTION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_GRAND_HEALING:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;


			AddSkillInfoLine(LineCount, sinAddLife, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_GRAND_HEALING, SkillColumn::Heal>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_GRAND_HEALING, SkillColumn::Heal>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, Area18, "%d\r",SkillLevels<SKILL_GRAND_HEALING, SkillColumn::Range>()[pSkill->Point+i-1]);

		break;
		case SKILL_VIGOR_BALL:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;


			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s",DamageName);       
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_VIGOR_BALL, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_VIGOR_BALL, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

		break;
		
		case SKILL_RESURRECTION:
			AddSkillInfoLine(LineCount, ReLifePercent4, "%d%s\r",SkillLevels<SKILL_RESURRECTION, SkillColumn::Percent>()[pSkill->Point+i-1],"%");


		break;

		case SKILL_EXTINCTION:
			AddSkillInfoLine(LineCount, ExtinctionPercent2, "%d+(LV/5)%s\r",SkillLevels<SKILL_EXTINCTION, SkillColumn::Percent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, ExtinctionAmount2, "%d%s\r",SkillLevels<SKILL_EXTINCTION, SkillColumn::Amount>()[pSkill->Point+i-1],"%");
		break;
		case SKILL_VIRTUAL_LIFE:
			AddSkillInfoLine(LineCount, IncreLifePercent2, "%d%s\r",SkillLevels<SKILL_VIRTUAL_LIFE, SkillColumn::Percent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_VIRTUAL_LIFE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;

		//////////////// 메지션 
		case SKILL_AGONY:
			AddSkillInfoLine(LineCount, sinConvert4, "%d%s\r",SkillLevels<SKILL_AGONY, SkillColumn::ConvLife>()[pSkill->Point+i-1],"%");

		break;
		case SKILL_FIRE_BOLT:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/
			//PlusMinD += sinChar->Spirit/DivideMin;
			//PlusMaxD += sinChar->Spirit/DivideMax;

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;
			PlusMinD += (cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3);
			PlusMaxD += (cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3);

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_FIRE_BOLT, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_FIRE_BOLT, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}
			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s",DamageName);       
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_FIRE_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_FIRE_BOLT, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			/*
			lstrcpy(szTempSkillDoc,sinMaxDamageAdd);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"LV\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			*/

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",200);

		break;
		case SKILL_ZENITH:
			AddSkillInfoLine(LineCount, sinIncreElement, "%d\r",SkillLevels<SKILL_ZENITH, SkillColumn::Element>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ZENITH, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		
			/*
			lstrcpy(szTempSkillDoc,sinPartyIncreElement);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			*/


		break;
		case SKILL_FIRE_BALL: 
			/*
			lstrcpy(szTempSkillDoc,sinFireBallDamage2);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;]

			lstrcpy(szTempSkillDoc,sinFireBallDamage3);
			lstrcat(szSkillInfoBuff,szTempSkillDoc);
			lstrcpy(szTempSkillDoc2,"\r");
			lstrcat(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
			*/

			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/DivideMax;

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_FIRE_BALL, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_FIRE_BALL, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_FIRE_BALL, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_FIRE_BALL, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_FIRE_BALL, SkillColumn::Range>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_FIRE_BALL, SkillColumn::Area>()[pSkill->Point+i-1]);


		break;
		case SKILL_MENTAL_MASTERY:
			AddSkillInfoLine(LineCount, IncreMana5, "%d%s\r",SkillLevels<SKILL_MENTAL_MASTERY, SkillColumn::Mana>()[pSkill->Point+i-1],"%");
			//임의대로 한줄을 더 넣어준다 
			Priston::Text::Append(szSkillInfoBuff,"\r"); 
			Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


		break;
		case SKILL_WATORNADO:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_WATORNADO, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_WATORNADO, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_WATORNADO, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_WATORNADO, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_WATORNADO, SkillColumn::Range>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_WATORNADO, SkillColumn::Area>()[pSkill->Point+i-1]);

		break;
		case SKILL_ENCHANT_WEAPON:
			AddSkillInfoLine(LineCount, FireDamage, "%d-%d\r",SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageFire>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageFire>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, IceDamage, "%d-%d\r",SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageIce>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageIce>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, LightningDamage, "%d-%d\r",SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageLightning>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_ENCHANT_WEAPON, SkillColumn::DamageLightning>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ENCHANT_WEAPON, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;
		case SKILL_DEAD_RAY:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;
			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			PlusMinD += sinChar->Spirit/4;
			PlusMaxD += sinChar->Spirit/2;

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_DEAD_RAY, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_DEAD_RAY, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_DEAD_RAY, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_DEAD_RAY, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_DEAD_RAY, SkillColumn::Range>()[pSkill->Point+i-1]);

		break;

		case SKILL_ENERGY_SHIELD:
			AddSkillInfoLine(LineCount, ReduceDamage3, "%d%s\r",SkillLevels<SKILL_ENERGY_SHIELD, SkillColumn::DecDamage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ENERGY_SHIELD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;

		case SKILL_DIASTROPHISM:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_DIASTROPHISM, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_DIASTROPHISM, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_DIASTROPHISM, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_DIASTROPHISM, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, Area18, "%d\r",SkillLevels<SKILL_DIASTROPHISM, SkillColumn::Area>()[pSkill->Point+i-1]);

		break;
		case SKILL_SPIRIT_ELEMENTAL:

			AddSkillInfoLine(LineCount, IncreMagicDamage, "%d%s\r",SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;

		case SKILL_DANCING_SWORD:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			*/
			//PlusMinD += sinChar->Spirit/DivideMin;
			//PlusMaxD += sinChar->Spirit/DivideMax;

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD += (cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3);
			PlusMaxD += (cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3);
			PlusMinD += sinChar->Spirit/8;
			PlusMaxD += sinChar->Spirit/6;

			AddSkillInfoLine(LineCount, FireDamage2, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_DANCING_SWORD, SkillColumn::FireDamage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_DANCING_SWORD, SkillColumn::FireDamage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, IceDamage2, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_DANCING_SWORD, SkillColumn::IceDamage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_DANCING_SWORD, SkillColumn::IceDamage>()[pSkill->Point+i-1][1],PlusMaxD);
			
			AddSkillInfoLine(LineCount, AttackDelay3, "%d\r",SkillLevels<SKILL_DANCING_SWORD, SkillColumn::AttackDelay>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_DANCING_SWORD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_FORCE_ORB:
			if(pSkill->ElementIndex == 1000) // 박재원 - 빌링 매직 포스 사용시 유지형 아이콘에 표시될 내용
			{
				AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",15,"%");

				AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",BillingMagicForceOrbUseTime[pSkill->Point+i-1],SecName);
			}
			else
			{
				AddSkillInfoLine(LineCount, sinAddDamage7, "%d\r",ForceOrbDamage[pSkill->Point+i-1]);
				if(pSkill->Point >= 7 && pSkill->Point <= 10){ // 머키 포스 부터 공격력 가중이 붙는다.
					AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",10,"%");
				}
				else if(pSkill->Point == 11){ // 인페르나 포스
					AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",15,"%");
				}
				else if(pSkill->Point == 12){ // 이니그마 포스
					AddSkillInfoLine(LineCount, DamageAddName, "%d%s\r",20,"%");
				}
				AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",ForceOrbUseTime[pSkill->Point+i-1],SecName);
			}
			break;
		break;
		case CHANGE_JOB5_QUEST:
		{
			const Priston::ChangeJob5Quest::Progress &quest = ChangeJob5QuestProgress();
			const bool hunting = Priston::ChangeJob5Quest::IsHunting( quest.State );
			AddSkillInfoLine(LineCount, sinLimitTiem2, "%d%s\r",
				( hunting ? Priston::ChangeJob5Quest::HUNT_SECONDS : Priston::ChangeJob5Quest::FIGHT_SECONDS )/60 , sinMinute2);
			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s: \r",sinGetMonsterName( hunting ? quest.MonsterCode : Priston::ChangeJob5Quest::HESTIAN_MONSTER_CODE ));
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			if ( hunting ) std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"(%d/%d)\r",quest.Kills,Priston::ChangeJob5Quest::HUNT_KILLS);
			else Priston::Text::Copy(szTempSkillDoc2,"\r");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
		}
		break;
		case CHANGE_JOB3_QUEST:
			AddSkillInfoLine(LineCount, sinLimitTiem2, "%d%s\r",70,sinMinute2);

			//lstrcpy(szTempSkillDoc,szQuestMonsterName);   
			std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s: \r",szQuestMonsterName);
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"(%d/%d)\r",sinQuest_ChangeJob4.Monster[0],sinQuest_ChangeJob4.Monster[1]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

		break;
		case CHANGE_ELEMENTARY_QUEST:
			if(chaQuest.sHaQuest100LV.CODE)
			{
				std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s: \r",chaQuest.szQuestMonsterName);
				Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
				std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"(%d/%d)\r",chaQuest.sHaQuest100LV.Monster[0],chaQuest.sHaQuest100LV.Monster[1]);
				Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
				LineCount++;
			}
			else
			{
				std::snprintf(szTempSkillDoc, Priston::Text::Capacity(szTempSkillDoc),"%s: \r",chaQuest.szQuestMonsterName);
				Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
				std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"(%d/%d)\r",chaQuest.sHaQuestElementary[chaQuest.QuestKeyCode].Monster[0],chaQuest.sHaQuestElementary[chaQuest.QuestKeyCode].Monster[1]);
				Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
				LineCount++;
			}
		break;
		//*****************************************************/
		//*           템스크론   4차스킬                       /
		//*****************************************************/
        //[메카니션]
		case SKILL_IMPULSION:
			AddSkillInfoLine(LineCount, LinghtingAddDamage4, "%d-%d\r",SkillLevelRanges<SKILL_IMPULSION, SkillColumn::LightningDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_IMPULSION, SkillColumn::LightningDamage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, Area19, "%d\r",SkillLevels<SKILL_IMPULSION, SkillColumn::Range>()[pSkill->Point+i-1]);
 
			AddSkillInfoLine(LineCount, MaxBoltNum4, "%d\r",SkillLevels<SKILL_IMPULSION, SkillColumn::LightningNum>()[pSkill->Point+i-1]);
		break;
		case SKILL_COMPULSION: 
			AddSkillInfoLine(LineCount, AddAbsorb4, "%d\r",SkillLevels<SKILL_COMPULSION, SkillColumn::AddAbsorb>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, IncreArea4, "%d\r",SkillLevels<SKILL_COMPULSION, SkillColumn::Area>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_COMPULSION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;
		case SKILL_MAGNETIC_SPHERE:
			AddSkillInfoLine(LineCount, IncreAttack4, "%d-%d\r",SkillLevelRanges<SKILL_MAGNETIC_SPHERE, SkillColumn::AddDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_MAGNETIC_SPHERE, SkillColumn::AddDamage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, Area18, "%d\r",SkillLevels<SKILL_MAGNETIC_SPHERE, SkillColumn::Area>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, AttackDelay3, "%d\r",SkillLevels<SKILL_MAGNETIC_SPHERE, SkillColumn::AttackDelay>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_MAGNETIC_SPHERE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;
		case SKILL_METAL_GOLEM:
			Priston::Text::Copy(szTempSkillDoc,sinAttackType);//공격타입
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,sinAttackType2[SummonSkillMode(SKILL_METAL_GOLEM)]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SUMMON_SKILL_TIME,SecName);

			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_METAL_GOLEM, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_METAL_GOLEM, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, WolverinRate4, "%d\r",SkillLevels<SKILL_METAL_GOLEM, SkillColumn::Hit>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, WolverinDefense4, "%d\r",SkillLevels<SKILL_METAL_GOLEM, SkillColumn::Defense>()[pSkill->Point+i-1]);
			
			AddSkillInfoLine(LineCount, GolemLife4, "%d+(%d)\r",SkillLevels<SKILL_METAL_GOLEM, SkillColumn::Life>()[pSkill->Point+i-1],(sinChar->Strength*2));
		break;
		//[파이터]
		case SKILL_DETORYER:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_DETORYER, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, Add_CriticalName, "%d\r",SkillLevels<SKILL_DETORYER, SkillColumn::AddCritical>()[pSkill->Point+i-1]);
		break;
		case SKILL_BERSERKER:
			AddSkillInfoLine(LineCount, PlusDamageName, "%d\r",SkillLevels<SKILL_BERSERKER, SkillColumn::AddAttack>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, SubAbsorb4, "%d\r",SkillLevels<SKILL_BERSERKER, SkillColumn::SubAbsorb>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_BERSERKER, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
        break;
		case SKILL_CYCLONE_STRIKE:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AreaDamage4, "%d-%d\r",SkillLevelRanges<SKILL_CYCLONE_STRIKE, SkillColumn::AreaDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_CYCLONE_STRIKE, SkillColumn::AreaDamage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, MaxAttackNum4, "%d\r",SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::AttackNum>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::Area>()[pSkill->Point+i-1]);
        break;
		case SKILL_BOOST_HEALTH:
			AddSkillInfoLine(LineCount, LifeUp4, "%d\r",SkillLevels<SKILL_BOOST_HEALTH, SkillColumn::Life>()[pSkill->Point+i-1]);
        break;
		//[파이크맨]
		case SKILL_ASSASSIN_EYE:
			AddSkillInfoLine(LineCount, CriticalAddDamage4, "%d\r",SkillLevels<SKILL_ASSASSIN_EYE, SkillColumn::AddCritical>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, MonstervsSubCritical4, "%d\r",SkillLevels<SKILL_ASSASSIN_EYE, SkillColumn::MonsterSubCritical>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_ASSASSIN_EYE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;
		case SKILL_CHARGING_STRIKE:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_CHARGING_STRIKE, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, ChargingAddPercentDamage4, "%d%s\r",SkillLevels<SKILL_CHARGING_STRIKE, SkillColumn::ChargingDamagePercent>()[pSkill->Point+i-1],"%");

			Priston::Text::Copy(szTempSkillDoc,ChargingTime4);//차징시간
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc); 
			if((pSkill->Point+i)==1){
				std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d%s\r",0,"%");
			}
			else
				std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d%s\r",SkillLevels<SKILL_CHARGING_STRIKE, SkillColumn::Time>()[(pSkill->Point+i-1)-1],"%");
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
		break;
		case SKILL_VAGUE:
			AddSkillInfoLine(LineCount, IncreEvasionPercent4, "%d%s\r",SkillLevels<SKILL_VAGUE, SkillColumn::EvasionPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_VAGUE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		break;
		case SKILL_SHADOW_MASTER:
			AddSkillInfoLine(LineCount, IncreAttack4, "%d%s\r",SkillLevels<SKILL_SHADOW_MASTER, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AddShadowNum4, "%d\r",SkillLevels<SKILL_SHADOW_MASTER, SkillColumn::ShadowNum>()[pSkill->Point+i-1]);
		break;
		//[아쳐]
		case SKILL_RECALL_WOLVERIN:

			Priston::Text::Copy(szTempSkillDoc,sinAttackType);//공격타입
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,sinAttackType2[SummonSkillMode(SKILL_RECALL_WOLVERIN)]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SUMMON_SKILL_TIME,SecName);

			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_RECALL_WOLVERIN, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_RECALL_WOLVERIN, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, WolverinRate4, "%d\r",SkillLevels<SKILL_RECALL_WOLVERIN, SkillColumn::Hit>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, WolverinDefense4, "%d+(%d)\r",SkillLevels<SKILL_RECALL_WOLVERIN, SkillColumn::Defense>()[pSkill->Point+i-1],(sinChar->Dexterity*2));
			
			AddSkillInfoLine(LineCount, WolverinLife4, "%d\r",SkillLevels<SKILL_RECALL_WOLVERIN, SkillColumn::Life>()[pSkill->Point+i-1]);
		break;
		case SKILL_EVASION_MASTERY:
			AddSkillInfoLine(LineCount, AddEvasion4, "%d%s\r",SkillLevels<SKILL_EVASION_MASTERY, SkillColumn::AddPercent>()[pSkill->Point+i-1],"%");
		break;

		case SKILL_PHOENIX_SHOT:
			
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_PHOENIX_SHOT, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			Priston::Text::Copy(szTempSkillDoc,ChargingTime4);//피닉스타임
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc); 
			sinTemp1=(int)((SkillLevels<SKILL_PHOENIX_SHOT, SkillColumn::Time>()[pSkill->Point+i-1]+0.001f)*10);
			RightSpot=sinTemp1%10;
			LeftSpot=(sinTemp1-RightSpot)/10;

			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d%s\r",LeftSpot,RightSpot,SecName);

			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;
		break;
		case SKILL_FORCE_OF_NATURE:
			AddSkillInfoLine(LineCount, AddDamage4, "%d\r",SkillLevels<SKILL_FORCE_OF_NATURE, SkillColumn::AddDamage>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, IncreAttack_RateName, "%d\r",SkillLevels<SKILL_FORCE_OF_NATURE, SkillColumn::AddHit>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, FalconAddDamage4, "%d\r",SkillLevels<SKILL_FORCE_OF_NATURE, SkillColumn::FalconAddDamage>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_FORCE_OF_NATURE, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
	
		break;
		//*****************************************************/
		//*           모라이온   4차스킬                       /
		//*****************************************************/
        //[나이트]
		case SKILL_DIVINE_PIERCING:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_DIVINE_PIERCING, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");
			AddSkillInfoLine(LineCount, AttackNum3, "%d\r",SkillLevels<SKILL_DIVINE_PIERCING, SkillColumn::AttackNum>()[pSkill->Point+i-1]);
		break;
		case SKILL_GODLY_SHIELD:
			AddSkillInfoLine(LineCount, IncreAttackAbsorb4, "%d%s\r",SkillLevels<SKILL_GODLY_SHIELD, SkillColumn::AbsorbPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_GODLY_SHIELD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		
		break;

		case SKILL_GOD_BLESS:
			AddSkillInfoLine(LineCount, IncreAttack4, "%d\r",SkillLevels<SKILL_GOD_BLESS, SkillColumn::AddDamage>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_GOD_BLESS, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
	
		break;
		case SKILL_SWORD_OF_JUSTICE:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_SWORD_OF_JUSTICE, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_SWORD_OF_JUSTICE, SkillColumn::Area>()[pSkill->Point+i-1]);

		break;
		//[아틀란타]
		case SKILL_HALL_OF_VALHALLA:
			AddSkillInfoLine(LineCount, IncreEvasionPercent4, "%d%s\r",SkillLevels<SKILL_HALL_OF_VALHALLA, SkillColumn::AddEvasion>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_HALL_OF_VALHALLA, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
	
		break;
		case SKILL_X_RAGE:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_X_RAGE, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, RectAngleArea4, "%d\r",SkillLevels<SKILL_X_RAGE, SkillColumn::Area>()[pSkill->Point+i-1]);
        break;
		case SKILL_FROST_JAVELIN:
			AddSkillInfoLine(LineCount, AddIceDamage4, "%d-%d\r",SkillLevelRanges<SKILL_FROST_JAVELIN, SkillColumn::IceAddDamage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_FROST_JAVELIN, SkillColumn::IceAddDamage>()[pSkill->Point+i-1][1]);

		    AddSkillInfoLine(LineCount, MonsterSubSpeed4, "%d%s\r",SkillLevels<SKILL_FROST_JAVELIN, SkillColumn::SpeedSubPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, IceTime4, "%d%s\r",SkillLevels<SKILL_FROST_JAVELIN, SkillColumn::IceTime>()[pSkill->Point+i-1],SecName);

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_FROST_JAVELIN, SkillColumn::Time>()[pSkill->Point+i-1],SecName);
		
		break;
		case SKILL_VENGEANCE:
			AddSkillInfoLine(LineCount, AddPercentDamage4, "%d%s\r",SkillLevels<SKILL_VENGEANCE, SkillColumn::DamagePercent>()[pSkill->Point+i-1],"%");

			// 장별 - 스킬밸런스 조정(10.08.10)
			AddSkillInfoLine(LineCount, Add_CriticalName, "%d%s\r",SkillLevels<SKILL_VENGEANCE, SkillColumn::AddCritical>()[pSkill->Point+i-1],"%");


			AddSkillInfoLine(LineCount, ShootingRangeName, "%d\r",SkillLevels<SKILL_VENGEANCE, SkillColumn::Range>()[pSkill->Point+i-1]);
		break;
		//[프리스티스]
		case SKILL_GLACIAL_SPIKE:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;	
			

			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_GLACIAL_SPIKE, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_GLACIAL_SPIKE, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_GLACIAL_SPIKE, SkillColumn::Area>()[pSkill->Point+i-1]);
		break;
		case SKILL_REGENERATION_FIELD:

			Priston::Text::Copy(szTempSkillDoc,AddLifeRegen4);//생명 재생력 추가
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
	        TempLife=(int)(SkillLevelRates<SKILL_REGENERATION_FIELD, SkillColumn::LifeRegen>()[pSkill->Point+i-1]*10+0.001f);
			RightSpot=TempLife%10;
			LeftSpot=(TempLife-RightSpot)/10;
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d\r",LeftSpot,RightSpot);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			Priston::Text::Copy(szTempSkillDoc,AddManaRegen4);//마나 재생력추가
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
	        TempMana=(int)(SkillLevelRates<SKILL_REGENERATION_FIELD, SkillColumn::ManaRegen>()[pSkill->Point+i-1]*10+0.001f);
			RightSpot=TempMana%10;
			LeftSpot=(TempMana-RightSpot)/10;
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d.%d\r",LeftSpot,RightSpot);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_REGENERATION_FIELD, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		    AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_REGENERATION_FIELD, SkillColumn::Area>()[pSkill->Point+i-1]);
				
		break;
		case SKILL_CHAIN_LIGHTNING:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/
		
			// 장별 - 스킬밸런스 조정(10.08.10)

			PlusMinD = sinChar->Level/3;
			PlusMaxD = sinChar->Level/3;

			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;


			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_CHAIN_LIGHTNING, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_CHAIN_LIGHTNING, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, ChainNum4, "%d\r",SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Num>()[pSkill->Point+i-1]);
  
			AddSkillInfoLine(LineCount, ChainRange4, "%d\r",SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Range>()[pSkill->Point+i-1]);
    	
		break;
		case SKILL_SUMMON_MUSPELL:

			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_SUMMON_MUSPELL, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_SUMMON_MUSPELL, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, AttackDelay3, "%d\r",SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::AttackDelay>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, UndeadDamageAbsorb4, "%d%s\r",SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::UndeadAbsorbPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, UserBlockPercent4, "%d%s\r",SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::BlockPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		//[메지션]
		case SKILL_FIRE_ELEMENTAL:

			Priston::Text::Copy(szTempSkillDoc,sinAttackType);//공격타입
			Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
			Priston::Text::Copy(szTempSkillDoc2,sinAttackType2[SummonSkillMode(SKILL_FIRE_ELEMENTAL)]);
			Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
			LineCount++;


			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SUMMON_SKILL_TIME,SecName);

			AddSkillInfoLine(LineCount, DamageName, "%d-%d\r",SkillLevelRanges<SKILL_FIRE_ELEMENTAL, SkillColumn::Damage>()[pSkill->Point+i-1][0],SkillLevelRanges<SKILL_FIRE_ELEMENTAL, SkillColumn::Damage>()[pSkill->Point+i-1][1]);

			AddSkillInfoLine(LineCount, WolverinRate4, "%d\r",SkillLevels<SKILL_FIRE_ELEMENTAL, SkillColumn::Hit>()[pSkill->Point+i-1]);

			AddSkillInfoLine(LineCount, WolverinLife4, "%d\r",(SkillLevels<SKILL_FIRE_ELEMENTAL, SkillColumn::Life>()[pSkill->Point+i-1]));

		break;
		case SKILL_FLAME_WAVE:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/2;
			PlusMaxD = sinChar->Level/2;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;		


			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_FLAME_WAVE, SkillColumn::FireDamage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_FLAME_WAVE, SkillColumn::FireDamage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

			AddSkillInfoLine(LineCount, FireDamage4, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_FLAME_WAVE, SkillColumn::FireDamage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_FLAME_WAVE, SkillColumn::FireDamage>()[pSkill->Point+i-1][1],PlusMaxD);
	
			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_FLAME_WAVE, SkillColumn::Area>()[pSkill->Point+i-1]);
	
		break;
		case SKILL_DISTORTION:
			AddSkillInfoLine(LineCount, DecreSpeed4, "%d%s\r",SkillLevels<SKILL_DISTORTION, SkillColumn::SpeedSubPercent>()[pSkill->Point+i-1],"%");

			AddSkillInfoLine(LineCount, DecreAttack4, "%d%s\r",SkillLevels<SKILL_DISTORTION, SkillColumn::DamageSubPercent>()[pSkill->Point+i-1],"%");

		    AddSkillInfoLine(LineCount, MagicArea4, "%d\r",SkillLevels<SKILL_DISTORTION, SkillColumn::Area>()[pSkill->Point+i-1]);
		
			AddSkillInfoLine(LineCount, CountinueTime, "%d%s\r",SkillLevels<SKILL_DISTORTION, SkillColumn::Time>()[pSkill->Point+i-1],SecName);

		break;
		case SKILL_M_METEO:
			PlusMinD = 0;
			PlusMaxD = 0;

			/*
			if(sInven[0].ItemIndex && !cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.NotUseFlag){
				PlusMinD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0];
				PlusMaxD = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1];
			}
			PlusMinD += sinChar->Spirit/DivideMin;
			PlusMaxD += sinChar->Spirit/DivideMax;
			*/

			// 장별 - 스킬밸런스 조정(10.08.10)
			PlusMinD = sinChar->Level/3;
			PlusMaxD = sinChar->Level/3;

			PlusMinD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[0]/3;
			PlusMaxD += cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo.Damage[1]/3;

			PlusMinD += sinChar->Spirit/6;
			PlusMaxD += sinChar->Spirit/3;

			TempPoint = SearchContiueSkill(SKILL_SPIRIT_ELEMENTAL);
			if(TempPoint){
				PlusMinD += (SkillLevelRanges<SKILL_M_METEO, SkillColumn::Damage>()[pSkill->Point-1][0] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
				PlusMaxD += (SkillLevelRanges<SKILL_M_METEO, SkillColumn::Damage>()[pSkill->Point-1][1] * SkillLevels<SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage>()[TempPoint-1])/100;
			}

		
			AddSkillInfoLine(LineCount, DamageName, "%d(+%d)-%d(+%d)\r",SkillLevelRanges<SKILL_M_METEO, SkillColumn::Damage>()[pSkill->Point+i-1][0],PlusMinD,SkillLevelRanges<SKILL_M_METEO, SkillColumn::Damage>()[pSkill->Point+i-1][1],PlusMaxD);

			AddSkillInfoLine(LineCount, AttackAreaName, "%d\r",SkillLevels<SKILL_M_METEO, SkillColumn::Area>()[pSkill->Point+i-1]);
	
		break;
		}
		//기력 
		if(!Icon){
			const SkillLevelInts *useMana = FindSkillLevels( pSkill->Skill_Info.CODE , SkillColumn::UseMana );
			if(useMana){
				Priston::Text::Copy(szTempSkillDoc,UseManaName); 
				Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);


				
				// 장별 - 테리 속성
				if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1)	// pluto 마나 리듀스 포션 텍스트 && 테리
				{
					std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(-%d)\r",(*useMana)[pSkill->Point+i-1],
						((*useMana)[pSkill->Point+i-1] * chaPremiumitem.m_ManaReducePotionValue / 100) +
						((*useMana)[pSkill->Point+i-1] * 20 / 100));
				}

				// pluto 마나 리듀스 포션 텍스트
				else if( chaPremiumitem.m_ManaReducePotiontime > 0 )
				{
					std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(-%d)\r",(*useMana)[pSkill->Point+i-1], ((*useMana)[pSkill->Point+i-1] * chaPremiumitem.m_ManaReducePotionValue / 100) );
				}

				// 레드 드래곤(테리) 사용 시 마나소비 15% 감소 텍스트 출력
				else if( chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1)
				{
					std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(-%d)\r",(*useMana)[pSkill->Point+i-1], ((*useMana)[pSkill->Point+i-1] * 20 / 100) );
				}

				// 아무것도 안썼을 때
				else
				{
					std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d\r",(*useMana)[pSkill->Point+i-1]);
				}


				Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
				LineCount++;
			}
			//근력
			if(i==0 ){
				if(pSkill->Skill_Info.UseStamina[0]){
					Priston::Text::Copy(szTempSkillDoc,UseStaminaName);
					Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
					if( chaPremiumitem.m_StaminaReducePotiontime > 0 )	// 박재원 - 근력 리듀스 포션
					{
						std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(-%d)\r",pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)), ((pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100) );
					}
					else
					{
						std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d\r",pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)));
					}
					Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
					LineCount++;
					Priston::Text::Append(szSkillInfoBuff,"\r"); 
					Priston::Text::Copy(szTempSkillDoc2,"\r");
					Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
					LineCount++;
				}
			}
			if(i == 1){
				if(pSkill->Skill_Info.UseStamina[0]){
					Priston::Text::Copy(szTempSkillDoc,UseStaminaName);
					Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
					if( chaPremiumitem.m_StaminaReducePotiontime > 0 )	// 박재원 - 근력 리듀스 포션
					{
						std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d(-%d)\r",pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point)), ((pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point))) * chaPremiumitem.m_StaminaReducePotionValue / 100) );
					}
					else
					{
						std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d\r",pSkill->Skill_Info.UseStamina[0]+(pSkill->Skill_Info.UseStamina[1]*(pSkill->Point)));
					}
					Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
					LineCount++;
				}

			}
		}	
	}

	if(SkillMasterFlag == 1 && pSkill->Point < 10){ //스킬 배움 
		Priston::Text::Copy(szTempSkillDoc,MasterSkillMoneyName);
		Priston::Text::Append(szSkillInfoBuff,szTempSkillDoc);
		//--------------------------------------------------------------------------//
		#ifdef HASIEGE_MODE
				//<ha>공성전 세율적용에 의해 수정됨
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d\r",cShop.haShopItemPrice(Priston::Fees::SkillLearning(pSkill->Skill_Info.SkillNum, pSkill->Point)));
		#else
			std::snprintf(szTempSkillDoc2, Priston::Text::Capacity(szTempSkillDoc2),"%d\r",Priston::Fees::SkillLearning(pSkill->Skill_Info.SkillNum, pSkill->Point));
		#endif
		//---------------------------------------------------------------------------//
		Priston::Text::Append(szSkillInfoBuff2,szTempSkillDoc2);
		LineCount++;
	}

	if(!ShowSkillUpInfo){ //정보를 크게 보여주기 일때는 복사하지 않는다 
		Priston::Text::Copy(szSkillMasterInfoBuff,szSkillInfoBuff);
		Priston::Text::Copy(szSkillMasterInfoBuff2,szSkillInfoBuff2);
	}
	SkillInfoLineCnt = LineCount;
	GetInfoBoxSize(pSkillBox,LineCount,Icon);

	return TRUE;

}

int cSKILL::GetInfoBoxSize(sSKILLBOX *pSkillBox, int Col, int Icon)
{
    HDC dc{};
    renderDevice.GetUiTextDC(&dc);
    const int contentWidth = SkillTooltipContentWidth(dc, szSkillInfoBuff, szSkillInfoBuff2);
    renderDevice.ReleaseUiTextDC(dc);

    const int width = std::max(224, contentWidth + 2 * SkillTooltipPadding);
    SkillBoxSize.x = (width + 15) / 16;
    SkillBoxSize.y = Col + 1;
    const int boxWidth = SkillBoxSize.x * 16;
    const int boxHeight = SkillBoxSize.y * 16;
    const int viewportWidth = Icon ? WinSizeX : 800;
    const int viewportHeight = Icon ? WinSizeY : 600;
    const int x = Icon ? pSkillBox->BoxRect.left : pSkillBox->BoxRect.left + 20 - boxWidth / 2;
    const int y = Icon ? pSkillBox->BoxRect.top : pSkillBox->BoxRect.top - boxHeight;
    SkillInfoBoxPosi.x = std::clamp(x, 0, std::max(0, viewportWidth - boxWidth));
    SkillInfoBoxPosi.y = std::clamp(y, 0, std::max(0, viewportHeight - boxHeight));
    return TRUE;
}


//숙련도를 표시한다 
int cSKILL::GetSkillMastery(sSKILL *pSkill , sSKILLBOX *pSkillBox)
{
	int SkillMasteryTemp = 0;
	SkillMasteryTemp = ((int)pSkill->UseSkillMastery/100);
	std::snprintf(szUseSkillMastery , Priston::Text::Capacity(szUseSkillMastery), "%d",SkillMasteryTemp);

	UseSkillMasteryPosi.x = pSkillBox->GageRect.left - (34/2);
	UseSkillMasteryPosi.y = pSkillBox->GageRect.top - 29;

	return TRUE;
}

//스킬을 사용할수있는지를 체크한다 // 장별-마나 리듀스 썼을 경우
int cSKILL::CheckUseSkillState(sSKILL *pSkill)
{
	const SkillLevelInts *useMana = FindSkillLevels( pSkill->Skill_Info.CODE , SkillColumn::UseMana );
	if(useMana)
	{
		// 장별 - 테리 속성
		// 장별 - 마나리듀스, 테리, 근력리듀스
		if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1 && chaPremiumitem.m_StaminaReducePotiontime > 0 )
		{
			if(sinGetMana() >= (*useMana)[pSkill->Point - 1] - (((*useMana)[pSkill->Point - 1] *
				chaPremiumitem.m_ManaReducePotionValue / 100) + ((*useMana)[pSkill->Point-1] * 20 / 100)) &&
				sinGetStamina() >= (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))-( (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100))
			{
				pSkill->UseSkillFlag = 1;
			}

			else
				pSkill->UseSkillFlag = 0;
		}

		// 장별 - 마나리듀스, 근력리듀스
		else if( chaPremiumitem.m_ManaReducePotiontime > 0 && chaPremiumitem.m_StaminaReducePotiontime > 0 )
		{
			if(sinGetMana() >= (*useMana)[pSkill->Point - 1] - ((*useMana)[pSkill->Point - 1] * chaPremiumitem.m_ManaReducePotionValue / 100) &&
				sinGetStamina() >= (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))-( (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100))
			{
				pSkill->UseSkillFlag = 1;
			}
			else
				pSkill->UseSkillFlag = 0;
		}

		// 장별 - 테리, 근력리듀스
		else if( chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1 && chaPremiumitem.m_StaminaReducePotiontime > 0 )
		{
			if(sinGetMana() >= (*useMana)[pSkill->Point - 1] - ((*useMana)[pSkill->Point - 1] * 20 / 100) &&
				sinGetStamina() >= (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))-( (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100))
			{
				pSkill->UseSkillFlag = 1;
			}
			else
				pSkill->UseSkillFlag = 0;
		}

		// 장별 - 마나리듀스
		else if( chaPremiumitem.m_ManaReducePotiontime > 0)
		{
			if(sinGetMana() >= (*useMana)[pSkill->Point - 1] - ((*useMana)[pSkill->Point - 1] * chaPremiumitem.m_ManaReducePotionValue / 100) &&
				sinGetStamina() >= pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))
			{
				pSkill->UseSkillFlag = 1;
			}
			else
				pSkill->UseSkillFlag = 0;
		}

		// 장별 - 테리
		else if( chaPremiumitem.m_TerryTime > 0 && sinChar->GravityScroolCheck[1] == 1)
		{
			if(sinGetMana() >= (*useMana)[pSkill->Point - 1] - ((*useMana)[pSkill->Point - 1] * 20 / 100) &&
				sinGetStamina() >= pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))
			{
				pSkill->UseSkillFlag = 1;
			}
			else
				pSkill->UseSkillFlag = 0;
		}

		// 장별 - 근력리듀스
		else if( chaPremiumitem.m_StaminaReducePotiontime > 0)
		{
			if(sinGetMana() >=  (*useMana)[pSkill->Point - 1] &&
				sinGetStamina() >= (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))-( (pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1))) * chaPremiumitem.m_StaminaReducePotionValue / 100))
			{
				pSkill->UseSkillFlag = 1;

			}
			else
				pSkill->UseSkillFlag = 0;
		}

		// 아이템 사용 안했다
		else 
		{
			if(sinGetMana() >=  (*useMana)[pSkill->Point - 1] &&
				sinGetStamina() >= pSkill->Skill_Info.UseStamina[0] + (pSkill->Skill_Info.UseStamina[1]*(pSkill->Point-1)))
			{
				pSkill->UseSkillFlag = 1;

			}
			else
				pSkill->UseSkillFlag = 0;
		}
	}
	return TRUE;
}


int SkillDataCheckDelayTime = 0;
int SkillDataCheckFlag2 = 0;
//스킬 데이타를 확인한다 
int cSKILL::CheckSkillPoints()
{
	SkillDataCheckDelayTime++;
	if(SkillDataCheckDelayTime < 70*10)return FALSE;
	SkillDataCheckDelayTime = 0;

	
	//스킬포인트를 체크한다
	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag){
			//한번만 리폼해준다
			if(!SkillDataCheckFlag2){
				ReformSkillPointForm(&sinSkill.UseSkill[j]);
			}
			if(!CheckSkillPointForm(&sinSkill.UseSkill[j]))return FALSE;
			if(!CheckSkillMasteryForm(&sinSkill.UseSkill[j]))return FALSE;

		}
	}
	SkillDataCheckFlag2 = 1; //두번째부터는 리폼을 해주지않는다


	return TRUE;     
}


//스킬포인트 초기화하기 
int cSKILL::InitSkillPoint(int kind)
{
    //kind 0 이벤트 초기화kind 1레드스톤 초기화
	switch(kind){
		case 0:
			if(!sinInitPointPassFlag){ 
				if(sinChar->wVersion[1] == 1){
					cMessageBox.ShowMessage(MESSAGE_ALREADY_INITSTATE);
					return FALSE;
				}
			}				
		break;
	}
	sinInitPointPassFlag = 0;

	CheckingNowSkillState(); //스킬포인트를 
	CheckCharForm();//인증 
	int Count  = 0;
	int Count2 = 0;

	for(int j = 1 ; j < ChangeJobSkillPlus ; j ++){
		if(IsEliteSkillSlot(j)){
			if(sinSkill.UseSkill[j].Point > 0)
				Count2 += sinSkill.UseSkill[j].Point;
		}
		else{
			if(sinSkill.UseSkill[j].Point > 0)
				Count += sinSkill.UseSkill[j].Point;
		}

		cSkill.CheckSkillMasteryForm(0,j); // 스킬 마스터리를 체크한다
		CheckSkillPointForm(&sinSkill.UseSkill[j]);
		sinSkill.UseSkill[j].Point = 0; //스킬포인트 초기화 
		sinSkill.UseSkill[j].GageLength   = 0;
		sinSkill.UseSkill[j].GageLength2  = 0;
		sinSkill.UseSkill[j].Mastery      = 0;
		sinSkill.UseSkill[j].UseSKillIncreCount = 0;
		sinSkill.UseSkill[j].UseSkillCount = 0;
		sinSkill.UseSkill[j].UseSkillMastery = 0;
		sinSkill.UseSkill[j].UseSkillMasteryGage = 0;
		sinSkill.UseSkill[j].Use = 0;
		ReformSkillPointForm(&sinSkill.UseSkill[j]);
		ReformSkillMasteryForm(0,j);

	}
	sinSkill.SkillPoint  += Count;
	sinSkill.SkillPoint4 += Count2;
	sinChar->wVersion[1] = 1;
	ReformCharForm();//재인증 
	cMessageBox.ShowMessage(MESSAGE_GYUNGFUM_OK);
	cInvenTory.SetItemToChar();
	// The server charges the next skill learned from the points it knows.
	SaveGameData();

	return TRUE;
}

//DWORD ClearSkillPointCODE[10] = {SKILL_HOLY_BODY , SKILL_HOLY_MIND , 0,0,0,0,0,0,0,0};
DWORD ClearSkillPointCODE[10] = {0,0,0,0,0,0,0,0,0,0}; //부분 스킬 초기화 

int cSKILL::SearchClearSkillPoint(DWORD CODE)
{
	
	for(int i = 0 ; i < 10 ; i++){
		if(ClearSkillPointCODE[i] ==CODE){
			ClearSkillCODE = ClearSkillPointCODE[i];
			return TRUE;
		}
		else
			ClearSkillCODE = 0;
	}
	
	return FALSE;
	
}

////////////// 초기화할 스킬포인트에 초기화 버튼을 띄운다 
int cSKILL::ShowClearSkillPointButton(int x , int y)
{
	ClearSkillButtonPosi.x = -50;   
	ClearSkillButtonPosi.y = -50;  

	if(ClearSkillCODE && !sinMessageBoxShowFlag){   
		ClearSkillButtonPosi.x = x-57;  
		ClearSkillButtonPosi.y = y-51;  
		DrawSprite(ClearSkillButtonPosi.x , ClearSkillButtonPosi.y ,	lpSkillDown,0,0,50,44);
	}

	return TRUE;
}

////////////// 특정 스킬포인트를 초기화한다 
int cSKILL::ClearSkillPointSection( )
{

	CheckingNowSkillState(); //스킬포인트를 
	CheckCharForm();//인증 
	int Count = 0;
	for(int j = 1 ; j < ChangeJobSkillPlus ; j ++){ 
		if(sinSkill.UseSkill[j].Flag && sinSkill.UseSkill[j].Point > 1){
			for(int i = 0 ; i < 10 ; i++){
				if(sinSkill.UseSkill[j].CODE== ClearSkillPointCODE[i]){ 
					cSkill.CheckSkillMasteryForm(0,j); // 스킬 마스터리를 체크한다
					CheckSkillPointForm(&sinSkill.UseSkill[j]);
					sinSkill.UseSkill[j].Point--; //스킬포인트 초기화 
					sinSkill.UseSkill[j].GageLength   = 0;
					sinSkill.UseSkill[j].GageLength2  = 0;
					sinSkill.UseSkill[j].Mastery      = 0;
					sinSkill.UseSkill[j].UseSKillIncreCount = 0;
					sinSkill.UseSkill[j].UseSkillCount = 0;
					sinSkill.UseSkill[j].UseSkillMastery = 0;
					sinSkill.UseSkill[j].UseSkillMasteryGage = 0;
					sinSkill.UseSkill[j].Use = 0;
					ReformSkillPointForm(&sinSkill.UseSkill[j]);
					ReformSkillMasteryForm(0,j);
					sinSkill.SkillPoint ++;
					ClearSkillCODE = 0;
					LearnSkillEffect(0);
					ReformCharForm();//재인증 
					return TRUE;
				}
			}		
		}
	}
	return TRUE;
}


unsigned int CharSkillInfoData[MAX_JOBNUM] = {0,}; //캐릭정보 CheckSum이셋팅될 배열 
int   ChangeJob = -1;
//캐릭터별 SkillInfo를 갱신한다 
int cSKILL::ReFormCharSkillInfo()
{
	int   j = 0, k = 0;
	int   CharNum = 0;
	
	if ( sinChar->JOB_CODE>=1 && sinChar->JOB_CODE<=MAX_JOBNUM ) CharNum = sinChar->JOB_CODE-1;

	if(ChangeJob != sinChar->ChangeJob)
	{
		ChangeJob = sinChar->ChangeJob;
		CharSkillInfoData[CharNum] = 0; //초기화 
		for(j=1;j < SIN_MAX_USE_SKILL; j++)
		{
			if(sinSkill.UseSkill[j].Flag)
			{
				k = j+1;
				CharSkillInfoData[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.RequireLevel;
				CharSkillInfoData[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.UseStamina[0];
				CharSkillInfoData[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.UseStamina[1];
			}
		}
	}
	return TRUE;
}

//캐릭터별 SkillInfo를 체크한다
int cSKILL::CheckCharSkillInfo()
{
	//DWORD	dwXorKey = lpCurPlayer->dwObjectSerial&0x5F;
	int   j = 0, k = 0;
	int   CharNum = 0;
	unsigned int CharSkillInfoDataCheckSum[MAX_JOBNUM] ={0,};

	if ( sinChar->JOB_CODE>=1 && sinChar->JOB_CODE<=MAX_JOBNUM ) CharNum = sinChar->JOB_CODE-1;

	//각각 캐릭터에 맞는 스킬테이블을 체크한다 
	for(j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag){
			k = j+1;
			CharSkillInfoDataCheckSum[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.RequireLevel;
			CharSkillInfoDataCheckSum[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.UseStamina[0];
			CharSkillInfoDataCheckSum[CharNum] += k*sinSkill.UseSkill[j].Skill_Info.UseStamina[1];

			if(!sinSkill.UseSkill[j].UseSkillCount)continue;
			if(!CheckSkillMasteyData[j]){
				CheckSkillMasteyData[j]  = sinSkill.UseSkill[j].UseSkillCount;//^dwXorKey;
			}
			if(CheckSkillMasteyData[j] <(sinSkill.UseSkill[j].UseSkillCount)-200){
				SendSetHackUser3(55,CheckSkillMasteyData[j],sinSkill.UseSkill[j].UseSkillCount); //해킹을 하려고했던 못된 유저를 고발 TRUE 접속 종료 
				return FALSE;

			}
			else{
				CheckSkillMasteyData[j]  = sinSkill.UseSkill[j].UseSkillCount;//^dwXorKey;

			}
		}
	}
	if(CharSkillInfoDataCheckSum[CharNum] != CharSkillInfoData[CharNum]){
		//SendSetHackUser(51); //해킹을 하려고했던 못된 유저를 고발 TRUE 접속 종료 
		SendSetHackUser3(51,CharSkillInfoDataCheckSum[CharNum],CharSkillInfoData[CharNum]);
		return FALSE;
	}
   

	return TRUE;
}

int cSKILL::CheckSkillMasteryForm( sSKILL *pSkill , int Index)
{
	if(pSkill){
		for(int j=1;j < SIN_MAX_USE_SKILL; j++){
			if(sinSkill.UseSkill[j].Flag){
				if(pSkill->CODE == sinSkill.UseSkill[j].CODE){
					Index = j;
					break;
				}
			}
		}
	}
	//if(!CheckMasteryData[Index])return FALSE; //데이타가 없을경우에는 넘어간다 


	int CheckMasteryDataSum = lpCurPlayer->dwObjectSerial+sinSkill.UseSkill[Index].CODE;

	CheckMasteryDataSum += (sinSkill.UseSkill[Index].GageLength*Index);
	CheckMasteryDataSum += (sinSkill.UseSkill[Index].GageLength2*Index);
	CheckMasteryDataSum += (sinSkill.UseSkill[Index].Mastery*Index);
	
	if(CheckMasteryData[Index] != CheckMasteryDataSum){
		//CheckMasteryDataSum = 0; 테스트용 
		//SendSetHackUser(52); //해킹을 하려고했던 못된 유저를 고발 TRUE 접속 종료 
		SendSetHackUser3(52,CheckMasteryData[Index],CheckMasteryDataSum);
		return FALSE;

	}

	return TRUE; 
}
int cSKILL::ReformSkillMasteryForm( sSKILL *pSkill ,int Index)
{
	
	if(pSkill){
		for(int j=1;j < SIN_MAX_USE_SKILL; j++){
			if(sinSkill.UseSkill[j].Flag){
				if(pSkill->CODE == sinSkill.UseSkill[j].CODE){
					Index = j;
				}
			}
		}
	}

	CheckMasteryData[Index] = lpCurPlayer->dwObjectSerial+sinSkill.UseSkill[Index].CODE; //초기화
	CheckMasteryData[Index] += (sinSkill.UseSkill[Index].GageLength*Index);
	CheckMasteryData[Index] += (sinSkill.UseSkill[Index].GageLength2*Index);
	CheckMasteryData[Index] += (sinSkill.UseSkill[Index].Mastery*Index);

	return TRUE;
}

//스킬포인트를 체크한다
int cSKILL::CheckSkillPointForm(sSKILL *pSkill)
{
	DWORD	dwXorKey = lpCurPlayer->dwObjectSerial&0x5F;

	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag &&sinSkill.UseSkill[j].Use &&sinSkill.UseSkill[j].Point){
			if(pSkill->CODE == sinSkill.UseSkill[j].CODE){
				//if(CheckSkillPointData[j]){
					if(CheckSkillPointData[j] != (sinSkill.UseSkill[j].Point^dwXorKey) ){
						SendSetHackUser3(54,CheckSkillPointData[j],sinSkill.UseSkill[j].Point);
						return FALSE;
					}
				//}
			}
		}
	}
	
	return TRUE;
}

//스킬포인트를 저장한다
int cSKILL::ReformSkillPointForm(sSKILL *pSkill)
{
	DWORD	dwXorKey = lpCurPlayer->dwObjectSerial&0x5F;

	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag ){
			if(pSkill->CODE == sinSkill.UseSkill[j].CODE){
				CheckSkillPointData[j] = ( sinSkill.UseSkill[j].Point^dwXorKey);
				break;
			}
		}
	}
	return TRUE;
}

//스킬포인트 첫포인트를 저장한다 
int cSKILL::InitReformSkillPointForm()
{
	/*
	DWORD	dwXorKey = lpCurPlayer->dwObjectSerial&0x5F;
	
	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag && sinSkill.UseSkill[j].Use && sinSkill.UseSkill[j].Point){
			CheckSkillPointData[j] = ( sinSkill.UseSkill[j].Point^dwXorKey);
		}
	}
	*/
	
	return TRUE;
}

//스킬의 스킬포인트를 얻어온다
int cSKILL::GetSkillPoint(DWORD CODE)
{
	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		if(sinSkill.UseSkill[j].Flag){
			if(CODE == sinSkill.UseSkill[j].CODE){
				return sinSkill.UseSkill[j].Point;
			}
		}
	}

	return 0;	
}

//현재사용중인 유지형 스킬을 찾아서 포인트를 리턴한다
int cSKILL::SearchContiueSkill(DWORD CODE)
{
	for(int k = 0; k < 10 ; k++){
		if(ContinueSkill[k].Flag){
			if(ContinueSkill[k].CODE ==CODE){
				return ContinueSkill[k].Point;

			}
		}
	}
	return 0;
}

//현재 사용중인 유지형스킬의 인덱스를 찾아 리턴한다
int cSKILL::SearchContiueSkillIndex(DWORD CODE)
{
	for(int k = 0; k < 10 ; k++){
		if(ContinueSkill[k].Flag){
			if(ContinueSkill[k].CODE ==CODE){
				return k+1;
			}
		}
	}
	return 0;
}
//현재 사용중인 유지형스킬의 코드를 찾아 리턴한다
int cSKILL::SearchContiueSkillCODE(DWORD CODE)
{
	for(int k = 0; k < 10 ; k++){
		if(ContinueSkill[k].Flag){
			if(ContinueSkill[k].CODE ==CODE){
				return ContinueSkill[k].CODE;
			}
		}
	}
	return 0;
}

//버추얼라이프를 셋팅한다
int AddVirtualLife[2] = {0,0};
int sinVirtualLifeTime = 0;
int sinVirtualLifePercent = 0;

// 박재원 - 부스터 아이템(생명력)
int AddBoosterLife = 0;
int BoosterLifeTime = 0;
int BoosterLifePercent = 0;
int LifeFlag = 0;
int tempLife[2] = {0,0};

// 박재원 - 부스터 아이템(기력)
int AddVirtualMana[2] = {0,0};
int sinVirtualManaTime = 0;
int sinVirtualManaPercent = 0;
int ManaFlag = 0;
int tempMana[2] = {0,0};

// 박재원 - 부스터 아이템(근력)
int AddVirtualStamina[2] = {0,0};
int sinVirtualStaminaTime = 0;
int sinVirtualStaminaPercent = 0;
int StaminaFlag = 0;
int tempStamina[2] = {0,0};

// 장별 - 스킬 딜레이
int sinAddSkillDelay = 0;
int sinSkillDelayTime = 0;
int SkillDelayFlag = 0;

int cSKILL::SetVirtualLife(int Time , int Point)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_VIRTUAL_LIFE){
				//memset(&ContinueSkill[i],0,sizeof(sSKILL));
				return FALSE; //중복시전 불가
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = 1;
			ContinueSkill[i].CODE = SKILL_VIRTUAL_LIFE;
			ContinueSkill[i].UseTime = Time;
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}

	AddVirtualLife[1]  = ((int)sinChar->Life[1] * SkillLevels<SKILL_VIRTUAL_LIFE, SkillColumn::Percent>()[Point-1])/100;
	sinVirtualLifeTime = Time;
	sinVirtualLifePercent = SkillLevels<SKILL_VIRTUAL_LIFE, SkillColumn::Percent>()[Point-1];
	CheckVirtualLifeTime = 0; //체크시간초기화
	cInvenTory.SetItemToChar();
	return TRUE;
}

// 박재원 - 부스터 아이템
int cSKILL::UseBoosterItem(sITEM *pItem)
{
	if(lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State == FIELD_STATE_VILLAGE)
		return FALSE; //마을에서는 못사용한다

	DWORD BoosterCODE;
	DWORD ItemMask;
	int BoosterTime = 0;
	int cnt = 0;

	ItemMask = pItem->CODE&sinITEM_MASK3;
	if(ItemMask==sin21 || ItemMask==sin24 || ItemMask==sin27) cnt = 0;
	if(ItemMask==sin22 || ItemMask==sin25 || ItemMask==sin28) cnt = 1;
	if(ItemMask==sin23 || ItemMask==sin26 || ItemMask==sin29) cnt = 2;

	switch(ItemMask){
		case sin21: // 생명력 - 1시간
		case sin22: // 생명력 - 3시간
		case sin23: // 생명력 - 1일
			BoosterCODE = BOOSTER_ITEM_LIFE;
			BoosterTime = BoosterItem_UseTime[cnt];

			AddBoosterLife = ((int)sinChar->Life[1] * BoosterItem_DataPercent[0])/100;
			BoosterLifeTime = BoosterTime;
			BoosterLifePercent = BoosterItem_DataPercent[0];
			CheckBoosterLifeTime = 0; //체크시간초기화
			break;
		case sin24: // 기력 - 1시간
		case sin25: // 기력 - 3시간
		case sin26: // 기력 - 1일
			BoosterCODE = BOOSTER_ITEM_MANA;
			BoosterTime = BoosterItem_UseTime[cnt]; 

			// 박재원 - 부스터 아이템(기력)
			AddVirtualMana[1]  = ((int)sinChar->Mana[1] * BoosterItem_DataPercent[1])/100;
			sinVirtualManaTime = BoosterTime;
			sinVirtualManaPercent = BoosterItem_DataPercent[1];
			CheckVirtualManaTime = 0; //체크시간초기화
			break;
		case sin27: // 근력 - 1시간
		case sin28: // 근력 - 3시간
		case sin29: // 근력 - 1일
			BoosterCODE = BOOSTER_ITEM_STAMINA;
			BoosterTime = BoosterItem_UseTime[cnt]; 

			// 박재원 - 부스터 아이템(근력)
			AddVirtualStamina[1]  = ((int)sinChar->Stamina[1] * BoosterItem_DataPercent[2])/100;
			sinVirtualStaminaTime = BoosterTime;
			sinVirtualStaminaPercent = BoosterItem_DataPercent[2];
			CheckVirtualStaminaTime = 0; //체크시간초기화
			break;
	}
	//해당 돼는 아이템이 맞으면 아이템스킬을 세팅한다.
	sSKILL TempSkill;

	if(cSkill.SearchContiueSkillCODE(BoosterCODE)==BoosterCODE && BoosterCODE != 0){
		cMessageBox.ShowMessage(MESSAGE_CLANSKILL_USE);
		haCastleSkillUseFlag = 0;
		return TRUE;
	}
	haCastleSkillUseFlag =1;

	for(int j = 0 ; j < SIN_MAX_SKILL; j++){
		if(sSkill[j].CODE == BoosterCODE){
			memcpy(&TempSkill,&sSkill[j],sizeof(sSKILL));
			TempSkill.UseTime=BoosterTime;
			sinContinueSkillSet(&TempSkill);
			SwitchSkill(&TempSkill);
			break;
		}
	}

	tempLife[1] = sinChar->Level;
	tempMana[1] = sinChar->Level;
	tempStamina[1] = sinChar->Level;

	sinPlaySound(SIN_SOUND_EAT_POTION2);//대박 사운드
	cInvenTory.SetItemToChar();
	return TRUE;
}

// 박재원 - 데미지 부스터를 셋팅한다
int cSKILL::SetBoosterItem(DWORD ItemCODE , int Time)
{
	int UseFlag = 0; 
	sSKILL TempSkill;
	memset(&TempSkill,0,sizeof(sSKILL));
	char *Path;

	DWORD ItemMask;
	int cnt = 0;

	ItemMask = ItemCODE&sinITEM_MASK3;

	if(ItemMask==sin21 || ItemMask==sin24 || ItemMask==sin27) cnt = 0; // 1시간
	if(ItemMask==sin22 || ItemMask==sin25 || ItemMask==sin28) cnt = 1; // 3시간
	if(ItemMask==sin23 || ItemMask==sin26 || ItemMask==sin29) cnt = 2; // 1일

	switch(ItemMask)
	{
		// 생명력 부스터
	case sin21 :  
	case sin22 :
	case sin23 :
		UseFlag = 0;
		Path = "image\\Sinimage\\skill\\keep\\Booster_01.tga";
		TempSkill.CODE = BOOSTER_ITEM_LIFE;
		TempSkill.Point = 0; // 부스터 아이템은 레벨이 없다.
		TempSkill.UseTime = BoosterItem_UseTime[cnt];
		TempSkill.CheckTime = (BoosterItem_UseTime[cnt]*70) - (Time*70); 
		TempSkill.MatIcon = Mat_BoosterItem[UseFlag];
		break;

		// 기력 부스터
	case sin24 :  
	case sin25 :
	case sin26 :  
		UseFlag = 1;
		Path = "image\\Sinimage\\skill\\keep\\Booster_02.tga";
		TempSkill.CODE = BOOSTER_ITEM_MANA;
		TempSkill.Point = 0; // 부스터 아이템은 레벨이 없다.
		TempSkill.UseTime = BoosterItem_UseTime[cnt];
		TempSkill.CheckTime = (BoosterItem_UseTime[cnt]*70) - (Time*70); 
		TempSkill.MatIcon = Mat_BoosterItem[UseFlag];
		break;

		// 근력 부스터
	case sin27 :  
	case sin28 :
	case sin29 :   
		UseFlag = 2;
		Path = "image\\Sinimage\\skill\\keep\\Booster_03.tga";
		TempSkill.CODE = BOOSTER_ITEM_STAMINA;
		TempSkill.Point = 0; // 부스터 아이템은 레벨이 없다.
		TempSkill.UseTime = BoosterItem_UseTime[cnt];
		TempSkill.CheckTime = (BoosterItem_UseTime[cnt]*70) - (Time*70); 
		TempSkill.MatIcon = Mat_BoosterItem[UseFlag];
		break;
	}

	char szBuff[128];
	if(!Mat_BoosterItem[UseFlag]){
		std::snprintf(szBuff, Priston::Text::Capacity(szBuff),Path,UseFlag);
		Mat_BoosterItem[UseFlag] = CreateTextureMaterial(szBuff, 0, 0, 0,0, SMMAT_BLEND_ALPHA );
		ReadTextures();	//텍스쳐 로딩
	}

	sinContinueSkillSet(&TempSkill);

	if(UseFlag == 0)
	{
		// 박재원 - 부스터 아이템(생명력)
		AddBoosterLife  = ((int)sinChar->Life[1] * BoosterItem_DataPercent[UseFlag])/100;
		BoosterLifeTime = Time;
		BoosterLifePercent = BoosterItem_DataPercent[UseFlag];
		CheckBoosterLifeTime = 0; //체크시간초기화
	}
	else if(UseFlag == 1)
	{
		// 박재원 - 부스터 아이템(기력)
		AddVirtualMana[1]  = ((int)sinChar->Mana[1] * BoosterItem_DataPercent[UseFlag])/100;
		sinVirtualManaTime = Time;
		sinVirtualManaPercent = BoosterItem_DataPercent[UseFlag];
		CheckVirtualManaTime = 0; //체크시간초기화
	}
	else if(UseFlag==2)
	{
		// 박재원 - 부스터 아이템(근력)
		AddVirtualStamina[1]  = ((int)sinChar->Stamina[1] * BoosterItem_DataPercent[UseFlag])/100;
		sinVirtualStaminaTime = Time;
		sinVirtualStaminaPercent = BoosterItem_DataPercent[UseFlag];
		CheckVirtualStaminaTime = 0; //체크시간초기화
	}

	cInvenTory.SetItemToChar();

	return TRUE;
}

// 장별 - 스킬 딜레이
int cSKILL::SetSkillDelayItem(DWORD ItemCODE , int Time)
{
	int UseFlag = 0; 
	sSKILL TempSkill;
	memset(&TempSkill,0,sizeof(sSKILL));
	char *Path;

	DWORD ItemMask;
	int cnt = 0;

	ItemMask = ItemCODE&sinITEM_MASK3;

	if(ItemMask==sin30 || ItemMask==sin33 || ItemMask==sin36) cnt = 0;
	if(ItemMask==sin31 || ItemMask==sin34 || ItemMask==sin37) cnt = 1;
	if(ItemMask==sin32 || ItemMask==sin35 || ItemMask==sin38) cnt = 2;

	switch(ItemMask)
	{
		// 생명력 부스터
	case sin30 :  
	case sin31 :
	case sin32 :
		UseFlag = 0;
		Path = "image\\Sinimage\\skill\\keep\\Booster_01.tga";
		TempSkill.CODE = SKILLDELAY_ITEM_LIFE;
		TempSkill.Point = 0; 
		TempSkill.UseTime = nSkillDelay_UseTime[cnt];
		TempSkill.CheckTime = (nSkillDelay_UseTime[cnt]*70) - (Time*70); 
		TempSkill.MatIcon = nMat_SkillDelayItem[UseFlag];
		break;
	}


	char szBuff[128];
	if(!nMat_SkillDelayItem[UseFlag]){
		std::snprintf(szBuff, Priston::Text::Capacity(szBuff),Path,UseFlag);
		nMat_SkillDelayItem[UseFlag] = CreateTextureMaterial(szBuff, 0, 0, 0,0, SMMAT_BLEND_ALPHA );
		ReadTextures();	//텍스쳐 로딩
	}

	sinContinueSkillSet(&TempSkill);

	if(UseFlag == 0)
	{
		sinAddSkillDelay  = 10;
		sinSkillDelayTime = Time;
		BoosterLifePercent = BoosterItem_DataPercent[UseFlag];
		CheckSkillDelayTime = 0; //체크시간초기화
	}


	cInvenTory.SetItemToChar();

	return TRUE;
}


// 장별 - 스킬 딜레이
int cSKILL::UseSkillDelayItem(sITEM *pItem)
{
	DWORD SkillDelayCODE;
	DWORD ItemMask;
	int SkillDelayTime = 0;
	int cnt = 0;

	ItemMask = pItem->CODE&sinITEM_MASK3;
	if(ItemMask==sin30 || ItemMask==sin33 || ItemMask==sin36) cnt = 0;
	if(ItemMask==sin31 || ItemMask==sin34 || ItemMask==sin37) cnt = 1;
	if(ItemMask==sin32 || ItemMask==sin35 || ItemMask==sin38) cnt = 2;

	switch(ItemMask){
		case sin30: // 1시간
		case sin31: // 3시간
		case sin32: // 1일
			SkillDelayCODE = SKILLDELAY_ITEM_LIFE;
			SkillDelayTime = nSkillDelay_UseTime[cnt];

			sinAddSkillDelay = 10;
			sinSkillDelayTime = SkillDelayTime;
			CheckSkillDelayTime = 0; //체크시간초기화
			break;
	}
	//해당 돼는 아이템이 맞으면 아이템스킬을 세팅한다.
	sSKILL TempSkill;

	if(cSkill.SearchContiueSkillCODE(SkillDelayCODE)==SkillDelayCODE && SkillDelayCODE != 0){
		cMessageBox.ShowMessage(MESSAGE_CLANSKILL_USE);
		haCastleSkillUseFlag = 0;
		return TRUE;
	}
	haCastleSkillUseFlag =1;

	for(int j = 0 ; j < SIN_MAX_SKILL; j++){
		if(sSkill[j].CODE == SkillDelayCODE){
			memcpy(&TempSkill,&sSkill[j],sizeof(sSKILL));
			TempSkill.UseTime=SkillDelayTime;
			sinContinueSkillSet(&TempSkill);
			SwitchSkill(&TempSkill);
			break;
		}
	}

	sinPlaySound(SIN_SOUND_EAT_POTION2);//대박 사운드
	cInvenTory.SetItemToChar();
	return TRUE;
}


//트라이엄프 오브 발할라
int cSKILL::SetT_Of_Valhalla( int Point , int LV)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_TRIUMPH_OF_VALHALLA ||ContinueSkill[i].CODE == SKILL_HALL_OF_VALHALLA){
				//memset(&ContinueSkill[i],0,sizeof(sSKILL));
				return FALSE; //중복시전 불가
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = 1;
			ContinueSkill[i].CODE = SKILL_TRIUMPH_OF_VALHALLA;
			ContinueSkill[i].UseTime = SkillLevels<SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::Time>()[Point-1];
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}

	SetT_Of_ValhallaLV = LV;

	if(SetT_Of_ValhallaFlag2){ //자신이 사용한것이면
		SetT_Of_ValhallaFlag2 = 0;
		SetT_Of_ValhallaFlag  = 0;
	}
	else{
		SetT_Of_ValhallaFlag  = 1; //남이사용해준것이면

	}
	cInvenTory.SetItemToChar();
	return TRUE;
}

//인첸트 웨폰
int cSKILL::SetEnchant_Weapon(int Time , int Point)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_ENCHANT_WEAPON){
				//memset(&ContinueSkill[i],0,sizeof(sSKILL));
				return FALSE; //중복시전 불가
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = 1;
			ContinueSkill[i].CODE = SKILL_ENCHANT_WEAPON;
			ContinueSkill[i].UseTime = Time;
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}
	cInvenTory.SetItemToChar();
	return TRUE;
}

//포스오브네이쳐
int cSKILL::ForeceOfNature(int Time , int Point , int Party)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_FORCE_OF_NATURE){
				if(ContinueSkill[i].Flag == 2 && !Party ){
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					break;
				}
				else return FALSE; //중복시전 불가
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = Party+1; //파티원은 2로한다
			ContinueSkill[i].CODE = SKILL_FORCE_OF_NATURE;
			ContinueSkill[i].UseTime = Time;
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}
	cInvenTory.SetItemToChar();
	return TRUE;
}

//헬오브 발할라
int cSKILL::HellOfValhalla(int Time , int Point,int TVPoint , int LV , int Party)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_HALL_OF_VALHALLA){
				if(ContinueSkill[i].Flag == 2 && !Party){
					memset(&ContinueSkill[i],0,sizeof(sSKILL));
					break;
				}
				else return FALSE; //중복시전 불가
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = Party+1; //파티원은 2로한다
			ContinueSkill[i].CODE = SKILL_HALL_OF_VALHALLA;
			ContinueSkill[i].UseTime = Time;
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}
	SetT_Of_ValhallaPOINT = TVPoint;
	SetH_Of_ValhallaLV = LV;    //시전자의 레벨
	cInvenTory.SetItemToChar();
	return TRUE;
}


//리제너레이터 필드
int cSKILL::Regeneration_Field(int Time , int Point , int Party)
{

	//Contiue 초기화
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == SKILL_REGENERATION_FIELD){
				if(ContinueSkill[i].UseTime > Time)return FALSE; //같은 캐릭사용시 리턴
				ContinueSkill[i].UseTime = Time;
				return TRUE; //시간갱신
			}
		}
	}

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){
		if(!ContinueSkill[i].Flag){
			ContinueSkill[i].Flag = 1+Party; //파티원은 2로한다
			ContinueSkill[i].CODE = SKILL_REGENERATION_FIELD;
			ContinueSkill[i].UseTime = Time;
			ContinueSkill[i].Point = Point;
			SearchSkillDoc(&ContinueSkill[i]);
			break;
		}
	}
	cInvenTory.SetItemToChar();
	return TRUE;
}

//스킬 내용을 찾는다
int cSKILL::SearchSkillDoc(sSKILL *pSkill)
{

	for(int i = 0; i < SIN_MAX_SKILL ; i++){
		if(pSkill->CODE == sSkill_Info[i].CODE){
			if(pSkill->CODE == SKILL_FORCE_ORB){
				if(pSkill->ElementIndex == 1000) // 박재원 - 빌링 매직 포스 유지형 아이콘 글자 표시
				{
					std::snprintf(pSkill->Skill_Info.SkillName, Priston::Text::Capacity(pSkill->Skill_Info.SkillName),"%s %s",BillingMagicForceName,sSkill_Info[i].SkillName);
				}
				else if(pSkill->ElementIndex == 2000 )// 박재원 - 매직 포스 유지형 아이콘 글자 표시
				{
					std::snprintf(pSkill->Skill_Info.SkillName, Priston::Text::Capacity(pSkill->Skill_Info.SkillName),"%s %s %s",MagicForceName,SheltomName2[pSkill->Point-1],sSkill_Info[i].SkillName);
				}
				else
					std::snprintf(pSkill->Skill_Info.SkillName, Priston::Text::Capacity(pSkill->Skill_Info.SkillName),"%s %s",SheltomName2[pSkill->Point-1],sSkill_Info[i].SkillName);

			}
			else{
				Priston::Text::Copy(pSkill->Skill_Info.SkillName,sSkill_Info[i].SkillName);
			}
			Priston::Text::Copy(pSkill->Skill_Info.SkillDoc,sSkill_Info[i].SkillDoc);
			break;

		}

	}

	return TRUE;
}

//원그리기
int cSKILL::SkillBarDraw(sSKILL *pSkill , int x , int y, int Alpha)
{

	Priston::Render::ScreenVertex tlVertex[73];  //4개로 나눠서 노가다 좌표로 구한다

	int Time = 0;   

	Time = (int)(((float)pSkill->CheckTime/((float)pSkill->UseTime*70.0f))*72.0f);   

	float fx , fy =0; 
	
	int i = 0 , j = 0;  
	int sinY,cosY;
	tlVertex[0].rhw = 1;
	tlVertex[0].color	= RGBA_MAKE(0,Alpha,Alpha,Alpha); 
	tlVertex[0].specular  =  RGBA_MAKE( 0,0,0,0 );
	tlVertex[0].sz = 0;

	tlVertex[0].sx = float(x);
	tlVertex[0].sy = float(y);
	tlVertex[0].tu = 0.5;
	tlVertex[0].tv = 0.5f;

	//요기서 타임을 체크해준다 
	for( i = 1 ; i < Time+1 ; i++){     
		tlVertex[i].rhw = 1;   
		if(pSkill->CODE == SKILL_FORCE_ORB){
			tlVertex[i].color = RGBA_MAKE(255,190,30,Alpha);
		}
		else
			tlVertex[i].color	= RGBA_MAKE(0,255,200,Alpha);
		tlVertex[i].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[i].sz = 0;

		sinY = GetSin[ (1024/2)+(i* 56)&ANGCLIP];      
		cosY = GetCos[ (1024/2)+((i* 56)+ANGLE_180)&ANGCLIP ];

		fx = (float) (( 10*sinY + 10*cosY )>>8); 
		fy = (float) (( 10*cosY - 10*sinY )>>8);
		fx /= 256;
		fy /= 256;

		tlVertex[i].sx = (float)(fx+x);  
		tlVertex[i].sy = (float)(fy+y);
		tlVertex[i].tu = 0.5f;
		tlVertex[i].tv = 0.5f;

	}


	renderDevice.SetTexture(0, 0);
	renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleFan, tlVertex, i);

	return TRUE;
}



//지속 스킬 체크
int cSKILL::CheckContinueIcon()
{
	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){ 
		if(ContinueSkill[i].Flag){
			if(!ContinueSkill[i].MatIcon){
				for(int j = 0 ; j < SIN_MAX_SKILL; j++){
					if(ContinueSkill[i].CODE == sSkill[j].CODE){
						if(sSkill[j].MatIcon){ 
							ContinueSkill[i].MatIcon = sSkill[j].MatIcon;
							return TRUE;
						}
					}
				}
			}
		}
	}
	return FALSE;
}

//지속 스킬 체크
int cSKILL::CancelContinueSkill(DWORD CODE)
{

	for(int i = 0 ; i < MAX_CONTINUE_SKILL ; i++){ 
		if(ContinueSkill[i].Flag){
			if(ContinueSkill[i].CODE == CODE){
				memset(&ContinueSkill[i],0,sizeof(sSKILL));
				cInvenTory.SetItemToChar(); //스텟을 바꿔준다 (색이있을경우는 스위치로 바꿔준다)
				break;
			}
		}
	}
	return FALSE;
}

//스킬단축기 초기화
int cSKILL::SkillShortKeyInit()
{
	for(int j=1;j < SIN_MAX_USE_SKILL; j++){
		sinSkill.UseSkill[j].ShortKey = 0;
	}
	return TRUE;
}

// 박재원 - 스킬 마스터(전직별로 스킬의 숙련 여부를 체크한다.)
int cSKILL::CheckMaturedSkill(int ChangeJob)
{
	int matured_skill_count = 0;

	if(ChangeJob<1 || ChangeJob>3) return FALSE;
	const int firstSlot = 1 + SKILL_SLOTS_PER_TIER*(ChangeJob-1);
	for(int j=firstSlot ; j<firstSlot+SKILL_SLOTS_PER_TIER ; j++)
	{
		if( sinSkill.UseSkill[j].UseSkillCount<10000 && sinSkill.UseSkill[j].Skill_Info.USECODE != SIN_SKILL_USE_NOT &&
			sinSkill.UseSkill[j].UseSkillMastery)
		{
			matured_skill_count++;
		}
	}

	if(matured_skill_count <= 4 && matured_skill_count>0)
		return TRUE; // 사용 가능
	else
		return FALSE;  // 사용 불가능
}
/*
//원그리기
int cSKILL::SkillBarDraw(sSKILL *pSkill , int x , int y)
{

	Priston::Render::ScreenVertex tlVertex[72][4];  //4개로 나눠서 노가다 좌표로 구한다

	int Time = 0; 
	float Time2 = 0;

	Time = (int)(((float)pSkill->CheckTime/((float)pSkill->UseTime*70.0f))*72.0f);   
	Time2++;

	float fx , fy =0; 
	
	int i = 0 , j = 0;
	int sinY,cosY;
	for( i = 0 ; i < Time ; i++){  
		for( j = 0 ; j < 4 ; j++){
			tlVertex[i][j].rhw = 1;
			tlVertex[i][j].color	= RGBA_MAKE(255,0,0,255);
			tlVertex[i][j].specular  =  RGBA_MAKE( 0,0,0,0 );
			tlVertex[i][j].sz = 0;
		}


		sinY = GetSin[ (i* 56)&ANGCLIP];      
		cosY = GetCos[ ((i* 56)+ANGLE_180)&ANGCLIP ];

		fx = (float) (( 16*sinY + 16*cosY )>>8); 
		fy = (float) (( 16*cosY - 16*sinY )>>8);
		fx /= 256;
		fy /= 256;

		//dsDrawColorBox( sinInvenColor[0] ,fx+x,fy+y, 16, 16 );

		tlVertex[i][0].sx = (float)(fx+x);  
		tlVertex[i][0].sy = (float)(fy+y);
		tlVertex[i][0].tu = 0;
		tlVertex[i][0].tv = 0;

		tlVertex[i][1].sx = float(x);
		tlVertex[i][1].sy = float(y);
		tlVertex[i][1].tu = 0;
		tlVertex[i][1].tv = 1.0f;


		sinY = GetSin[ ((i+1)* 56)&ANGCLIP];
		cosY = GetCos[ (((i+1)* 56)+ANGLE_180)&ANGCLIP ];

		fx = (float) (( 16*sinY + 16*cosY )>>8);
		fy = (float) (( 16*cosY - 16*sinY )>>8);
		fx /= 256;
		fy /= 256;

		tlVertex[i][2].sx = (float)(fx+x);
		tlVertex[i][2].sy = (float)(fy+y);
		tlVertex[i][2].tu = 1.0f;
		tlVertex[i][2].tv = 0;
		

	}


	renderDevice.SetTexture( 0, 0 );
	for( i = 0 ; i < 72 ; i++){
		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleFan, tlVertex[i], 3);
	}
	return TRUE;
}
*/
