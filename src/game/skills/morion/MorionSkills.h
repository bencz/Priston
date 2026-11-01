#include "game/skills/SkillTable.h"
#include "game/skills/morion/knight/KnightSkills.h"
#include "game/skills/morion/atalanta/AtalantaSkills.h"
#include "game/skills/morion/priestess/PriestessSkills.h"
#include "game/skills/morion/magician/MagicianSkills.h"
#include "game/skills/morion/shaman/ShamanSkills.h"

/*----------------------------------------------------------------------------*
*	파일명 :  Morayion.h	
*	하는일 :  모라이온의 스킬 헤더
*	작성일 :  최종업데이트 9월
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	
#define MAX_CONTINUE_SKILL		10

//////////////// 공통적용부분
int sinCheckSkillUseOk(sSKILL *lpSkill);
int sinUseManaStamina(sSKILL *lpSkill);
int sinContinueSkillSet(sSKILL *lpSkill);
int sinCheckContinueSkill();
int sinSwitchSkill(sSKILL *pSkill);

// Vis Tenus may not shrink these monsters (the ePT client's list by sound code: castle doors, crystals and towers,
// Babel, Death Knight, Mokova, Kelvezu, Hestian, Fury and the other bosses), nor one without a sound code.
inline bool VisTenusRefused( DWORD soundCode )
{
	static constexpr DWORD refused[] = {
		0x5010 , 0x5020 , 0x5021 , 0x5022 , 0x5023 , 0x5030 , 0x1600 , 0x1680 , 0x18B0 , 0x1830 , 0x2470 , 0x2260 , 0x1310 ,
		0x2347 , 0x234F , 0x2040 , 0x2050 , 0x235F , 0x2357 , 0x2367 , 0x236F , 0x2307 ,
	};
	if ( !soundCode ) return true;
	for ( const DWORD sound : refused )
		if ( soundCode==sound ) return true;
	return false;
}
