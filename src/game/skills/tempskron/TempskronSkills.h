#include "game/skills/SkillTable.h"
#include "game/skills/tempskron/mechanician/MechanicianSkills.h"
#include "game/skills/tempskron/fighter/FighterSkills.h"
#include "game/skills/tempskron/pikeman/PikemanSkills.h"
#include "game/skills/tempskron/archer/ArcherSkills.h"
#include "game/skills/tempskron/assassin/AssassinSkills.h"
#include "game/skills/tempskron/martialartist/MartialArtistSkills.h"
#include "game/skills/shared/TierFiveSkills.h"

/*----------------------------------------------------------------------------*
*	파일명 :  Tempskron.h	
*	하는일 :  템스크론의 스킬 헤더 
*	작성일 :  최종업데이트 1월
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	

#define SIN2_ATTACK_RATE		0
#define SIN2_DAMAGE				1
#define SIN2_DEFENSE			2
#define SIN2_ABSORB				3
#define SIN2_SPEED				4
#define SIN2_LIFE				5
#define SIN2_MANA				6 // 박재원 - 부스터 아이템(기력)
#define SIN2_STAMINA			7 // 박재원 - 부스터 아이템(근력)

#define USE_SKILL_MASTERY_COUNT	100

int RequireStateCheck(int Mana);	//요구 조건을 검사한다 	
int ContinueSkillUse(sSKILL *pSkill,int Time); //지속적으로 사용되는 스킬 
void CheckContinueSkill();	//지속적으로 사용중인 스킬을 체크하여 시간이 지나면 초기화 해준다 
void SwitchSkill(sSKILL *pSkill);   //스킬을 스위치한다 

// 스킬 습득시 컬러 색을 바꾼다 
extern int SkillTextColor[10];

//요구치를 충족못했을경우에는 효과를 준다 
extern int NotUseSkillElement[3];	//요구치 충족 플렉 
extern int sinMasteryIncreaIndex[SKILL_SLOT_COUNT];
