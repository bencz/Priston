#include <windows.h>

#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "network/transport/smwsock.h"

#include "game/actors/character.h"
#include "app/playmain.h"
#include "presentation/audio/effectsnd.h"
#include "app/config/fileread.h"
#include "network/dispatch/netplay.h"
#include "game/world/field.h"
#include "app/HoLinkHeader.h"
#include "app/sinLinkHeader.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/combat/damage.h"
#include "game/skills/tempskron/assassin/AssassinSkills.h"

#include "game/skills/shared/ClassSkillTable.h"

using namespace ClassSkillTable;

namespace
{
enum class Cast
{
	Strike,			// one hit on the target per action event
	Splash,			// an area around the target per action event (Beat Up)
	Debuff,			// a timed curse on the target (Wisp)
	CasterArea,		// an area around the caster
	SelfBuff,
	PartyBuff,
};

struct AssassinSkill
{
	DWORD		Code;
	int			Play;
	Cast		Kind;
	int			ActionEvents;	// bit n: the action runs on motion event n+1
	const char	*Begin;			// at the caster when the cast starts
	const char	*Event;			// on each action event: at the target, or at the caster for casts
	DWORD		Sound;
	bool		SoundAtTarget;
	bool		WeaponSpeed;	// the motion follows the weapon's attack speed; otherwise CastMotionSpeed
	const char	*SecondEvent = nullptr;	// on the second action event instead of Event
	int			EventAhead = 0;			// game units ahead of the caster where a cast's Event plays
};

constexpr AssassinSkill assassinSkills[] = {
	{ SKILL_STINGER , SKILL_PLAY_STINGER , Cast::Strike , Event2 , nullptr , "Stingger" , SKILL_SOUND_SKILL_STINGER , true , false },
	{ SKILL_RUNNING_HIT , SKILL_PLAY_RUNNING_HIT , Cast::Strike , Events12 , nullptr , "RunningHit" , SKILL_SOUND_SKILL_RUNNING_HIT , true , false },
	{ SKILL_WISP , SKILL_PLAY_WISP , Cast::Debuff , Event1 , "Wisp1" , "Wisp2" , SKILL_SOUND_SKILL_WISP , false , false },
	{ SKILL_VENOM_TALON , SKILL_PLAY_VENOM_TALON , Cast::Strike , Events12 , nullptr , "VenomThrone" , SKILL_SOUND_SKILL_VENOM_TALON , true , false },
	{ SKILL_ALAS , SKILL_PLAY_ALAS , Cast::PartyBuff , Event1 , nullptr , "Alas" , SKILL_SOUND_SKILL_ALAS , false , false },
	{ SKILL_SOUL_SHOCK , SKILL_PLAY_SOUL_SHOCK , Cast::CasterArea , Event1 , nullptr , "SoulShock" , SKILL_SOUND_SKILL_SOUL_SHOCK , false , false , nullptr , 24 },
	{ SKILL_SORE_SWORD , SKILL_PLAY_SORE_SWORD , Cast::Strike , Events12 , nullptr , "SoreSword" , SKILL_SOUND_SKILL_SORE_SWORD , true , true },
	{ SKILL_BEAT_UP , SKILL_PLAY_BEAT_UP , Cast::Splash , Events12 , nullptr , "BeatUp" , SKILL_SOUND_SKILL_BEAT_UP , true , true },
	{ SKILL_INPES , SKILL_PLAY_INPES , Cast::SelfBuff , Event1 , nullptr , "Inpes" , SKILL_SOUND_SKILL_INPES , false , false },
	{ SKILL_BLIND , SKILL_PLAY_BLIND , Cast::SelfBuff , Event1 , "Blind" , nullptr , SKILL_SOUND_SKILL_BLIND , false , false },
	{ SKILL_FROST_WIND , SKILL_PLAY_FROST_WIND , Cast::Strike , Events12 , "FrostWindBegin" , "FrostWindAttack" , SKILL_SOUND_SKILL_FROST_WIND , true , false },
	{ SKILL_POLLUTION , SKILL_PLAY_POLLUTION , Cast::CasterArea , Event2 , "PollutedBegin" , "PollutedAttack" , SKILL_SOUND_SKILL_POLLUTION , false , false },
	{ SKILL_PASTING_SHADOW , SKILL_PLAY_PASTING_SHADOW , Cast::Strike , Event1 , "PastingShadowBegin" , "PastingShadowAttack" , SKILL_SOUND_SKILL_PASTING_SHADOW , true , false },
	{ SKILL_SHADOW_BOMB , SKILL_PLAY_SHADOW_BOMB , Cast::CasterArea , Event1 , nullptr , "ShadowBomb" , SKILL_SOUND_SKILL_SHADOW_BOMB , false , false },
	{ SKILL_RISING_SLASH , SKILL_PLAY_RISING_SLASH , Cast::Strike , Event1 , "RisingSlash1" , "RisingSlash2" , SKILL_SOUND_SKILL_RISING_SLASH , true , false },
	{ SKILL_VIOLENT_STAB , SKILL_PLAY_VIOLENT_STAB , Cast::Strike , Events12 , "ViolenceStab1" , "ViolenceStab2" , SKILL_SOUND_SKILL_VIOLENT_STAB , true , true , "ViolenceStab3" },
	{ SKILL_STORM , SKILL_PLAY_STORM , Cast::Strike , Event1 , nullptr , "Storm" , SKILL_SOUND_SKILL_STORM , true , false },
};

constexpr int StingerApproach = 100;
constexpr int AlasPartyRange = 350;

bool TargetsEnemy( Cast kind )
{
	return kind==Cast::Strike || kind==Cast::Splash || kind==Cast::Debuff;
}

int SendHit( smCHAR *lpTarget , int useAccuracy )
{
	const int damage = dm_SendTransDamage( lpTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , useAccuracy );
	if ( !damage )
		lpCurPlayer->AttackCritcal = -1;
	else
		DamageExp( lpTarget , damage );
	return damage;
}

void StartSkillMotion( const AssassinSkill &skill , sSKILL *lpSkill , smCHAR *lpTarget )
{
	lpCurPlayer->AttackSkil = skill.Play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , lpTarget , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	lpCurPlayer->MotionLoopSpeed = skill.WeaponSpeed ? GetAttackSpeedFrame( lpCurPlayer->smCharInfo.Attack_Speed , 1 ) : CastMotionSpeed;
	lpCurPlayer->MotionLoop = 1;
}
}

int F_Stinger()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Running_Hit()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Dagger_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Wisp()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Venom_Talon()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Alas()
{
	pUseSkill->UseTime = SkillLevels<SKILL_ALAS, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Soul_Shock()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Attack_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Sore_Sword()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Beat_Up()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Inpes()
{
	pUseSkill->UseTime = SkillLevels<SKILL_INPES, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Blind()
{
	pUseSkill->UseTime = SkillLevels<SKILL_BLIND, SkillColumn::Time>()[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Frost_Wind()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Fatal_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Pollution()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Pasting_Shadow()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Shadow_Bomb()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Rising_Slash()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Violent_Stab()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Storm()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int IsAssassinSkill( DWORD code )
{
	return FindByCode( assassinSkills , code )!=nullptr;
}

int OpenPlayAssassinSkill( sSKILL *lpSkill )
{
	const AssassinSkill *skill = FindByCode( assassinSkills , lpSkill->CODE );
	if ( !skill || TargetsEnemy( skill->Kind ) || !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	StartSkillMotion( *skill , lpSkill , 0 );
	return TRUE;
}

int PlayAssassinSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const AssassinSkill *skill = FindByCode( assassinSkills , lpSkill->CODE );
	if ( !skill || !TargetsEnemy( skill->Kind ) ) return TRUE;

	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	RetryPlayAttack( lpChar );
	StartSkillMotion( *skill , lpSkill , lpChar );
	// Pasting Shadow's first strike lands as it dashes in and never misses.
	if ( skill->Play==SKILL_PLAY_PASTING_SHADOW )
		SendHit( lpChar , FALSE );
	return TRUE;
}

int AssassinSkillRange( sSKILL *lpSkill )
{
	if ( lpSkill->Point<1 || lpSkill->Point>10 ) return 0;
	switch( lpSkill->CODE ) {
		case SKILL_STINGER:	return StingerApproach*fONE;
		case SKILL_WISP:	return SkillLevels<SKILL_WISP, SkillColumn::Range>()[lpSkill->Point-1]*fONE;
	}
	return 0;
}

void BeginAssassinSkill( smCHAR *lpChar , int skillCode )
{
	const AssassinSkill *skill = FindByPlay( assassinSkills , skillCode&0xFF );
	if ( !skill ) return;

	const smCHAR *lpSound = skill->SoundAtTarget && lpChar->chrAttackTarget ? lpChar->chrAttackTarget : lpChar;
	SkillPlaySound( skill->Sound , lpSound->pX,lpSound->pY,lpSound->pZ );
	if ( skill->Begin ) AssaParticle_CharParticle( skill->Begin , lpChar );
}

int EventAssassinSkill( smCHAR *lpChar )
{
	const AssassinSkill *skill = FindByPlay( assassinSkills , lpChar->AttackSkil&0xFF );
	const int point = (lpChar->AttackSkil>>8)&0xF;
	if ( !skill || point<1 || point>10 ) return TRUE;
	if ( !ActsOnEvent( skill->ActionEvents , lpChar->MotionEvent ) ) return TRUE;

	const bool local = lpChar==lpCurPlayer;
	smCHAR *lpTarget = lpChar->chrAttackTarget;

	switch( skill->Kind ) {
	case Cast::Strike:
		if ( !lpTarget ) break;
		AssaParticle_CharParticle( skill->SecondEvent && lpChar->MotionEvent==2 ? skill->SecondEvent : skill->Event , lpTarget );
		if ( local && SendHit( lpTarget , TRUE ) ) lpChar->AttackCritcal = 0;
		break;

	case Cast::Splash:
		if ( !lpTarget ) break;
		AssaParticle_CharParticle( skill->Event , lpTarget );
		if ( local ) {
			dm_SelectRange( lpTarget->pX, lpTarget->pY, lpTarget->pZ, Beat_Up_Range , TRUE );
			dm_SendRangeDamage( lpTarget->pX, lpTarget->pY, lpTarget->pZ, lpTarget ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		break;

	case Cast::Debuff:
		if ( !lpTarget ) break;
		AssaParticle_CharAura( skill->Event , lpTarget , SkillLevels<SKILL_WISP, SkillColumn::Time>()[point-1] , skill->Code );
		if ( local ) SendProcessSKillToServer( skill->Play , point , lpTarget->dwObjectSerial , 0 );
		break;

	case Cast::CasterArea:
		// Pollution needs an attack target, as in the original client.
		if ( skill->Play==SKILL_PLAY_POLLUTION && !lpTarget ) break;
		if ( skill->EventAhead ) AssaParticle_CharParticleAhead( skill->Event , lpChar , skill->EventAhead , 10*fONE );
		else AssaParticle_CharParticle( skill->Event , lpChar );
		if ( !local ) break;
		if ( skill->Play==SKILL_PLAY_SOUL_SHOCK ) {
			dm_SelectRange( lpChar->pX, lpChar->pY, lpChar->pZ, SkillLevels<SKILL_SOUL_SHOCK, SkillColumn::Range>()[point-1] , FALSE );
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		else if ( skill->Play==SKILL_PLAY_SHADOW_BOMB ) {
			dm_SelectRange( lpChar->pX, lpChar->pY, lpChar->pZ, SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::Range>()[point-1] , TRUE , SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::MaxHits>()[point-1] );
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		else {
			dm_SelectDamageCount( lpChar , SkillLevels<SKILL_POLLUTION, SkillColumn::Hits>()[point-1] , SkillLevels<SKILL_POLLUTION, SkillColumn::Range>()[point-1] );
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 , lpChar->smCharInfo.Attack_Damage[0], lpChar->smCharInfo.Attack_Damage[1], 0, 0, lpChar->AttackSkil );
		}
		break;

	case Cast::SelfBuff:
		if ( skill->Play==SKILL_PLAY_INPES ) {
			AssaParticle_CharAura( skill->Event , lpChar , SkillLevels<SKILL_INPES, SkillColumn::Time>()[point-1] , skill->Code );
			break;
		}
		if ( !local ) break;
		lpChar->PlayVanish = SkillLevels<SKILL_BLIND, SkillColumn::Time>()[point-1]*70;
		lpChar->PlayVague = 0;
		SendProcessSKillToServer( SKILL_PLAY_BLIND , point , 0, 0 );
		if ( PostEffectsEnabled() ) {
			dwM_BlurTime = dwPlayTime+SkillLevels<SKILL_BLIND, SkillColumn::Time>()[point-1]*1000;
			SetFilterEffect( FILTER_EFFECT_SET_MOTION_BLUR, 80 );
		}
		break;

	case Cast::PartyBuff:
		AssaParticle_CharAura( skill->Event , lpChar , SkillLevels<SKILL_ALAS, SkillColumn::Time>()[point-1] , skill->Code );
		if ( local ) SendPartySkillToServer( SKILL_PLAY_ALAS , point , AlasPartyRange , 0 , 0 , 0 , 0 );
		break;
	}
	return TRUE;
}

void AlasPartyMember( smCHAR *lpChar , int point )
{
	if ( point<1 || point>10 ) return;
	// A running Alas is kept, not refreshed.
	if ( lpChar==lpCurPlayer && cSkill.SearchContiueSkillIndex( SKILL_ALAS ) ) return;
	AssaParticle_CharAura( "Alas" , lpChar , SkillLevels<SKILL_ALAS, SkillColumn::Time>()[point-1] , SKILL_ALAS );
	if ( lpChar!=lpCurPlayer ) return;

	GrantContinueSkill( SKILL_ALAS , SkillLevels<SKILL_ALAS, SkillColumn::Time>()[point-1] , point );
}

int AssassinExtraEvasion()
{
	if ( sinChar->JOB_CODE!=JOBCODE_ASSASSIN ) return 0;
	const int point = cSkill.GetSkillPoint( SKILL_ATTACK_MASTERY );
	return point>0 && point<=10 ? SkillLevels<SKILL_ATTACK_MASTERY, SkillColumn::Evasion>()[point-1] : 0;
}

int AssassinMotionSpeedPercent( DWORD weaponCode )
{
	return (weaponCode&sinITEM_MASK2)==sinWD1 ? ContinueSkillValue( SKILL_INPES , SkillLevels<SKILL_INPES, SkillColumn::Speed>().data() ) : 0;
}

int KeepAssassinSkill( smCHAR *lpChar , DWORD play , int remainingMs )
{
	const AssassinSkill *skill = FindByPlay( assassinSkills , play );
	if ( !skill || remainingMs<=0 || (skill->Play!=SKILL_PLAY_ALAS && skill->Play!=SKILL_PLAY_INPES) ) return FALSE;
	AssaParticle_CharAura( skill->Event , lpChar , KeptAuraSeconds , skill->Code );
	return TRUE;
}
