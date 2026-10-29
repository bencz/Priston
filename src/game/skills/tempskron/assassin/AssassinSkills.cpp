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

namespace
{
struct AssassinSkill
{
	DWORD		Code;
	int			Play;
	int			Hits;			// strikes on the target, one per motion event
	const char	*BeginParticle;
	const char	*EventParticle;
	DWORD		Sound;
};

constexpr AssassinSkill assassinSkills[] = {
	{ SKILL_STINGER , SKILL_PLAY_STINGER , 1 , "Stingger" , nullptr , SKILL_SOUND_SKILL_STINGER },
	{ SKILL_RUNNING_HIT , SKILL_PLAY_RUNNING_HIT , 2 , "RunningHit" , nullptr , SKILL_SOUND_SKILL_RUNNING_HIT },
	{ SKILL_WISP , SKILL_PLAY_WISP , 0 , "Wisp1" , "Wisp2" , SKILL_SOUND_SKILL_WISP },
	{ SKILL_VENOM_TALON , SKILL_PLAY_VENOM_TALON , 2 , "VenomThrone" , nullptr , SKILL_SOUND_SKILL_VENOM_TALON },
	{ SKILL_ALAS , SKILL_PLAY_ALAS , 0 , "Alas" , nullptr , SKILL_SOUND_SKILL_ALAS },
	{ SKILL_SOUL_SHOCK , SKILL_PLAY_SOUL_SHOCK , 0 , "SoulShock" , nullptr , SKILL_SOUND_SKILL_SOUL_SHOCK },
	{ SKILL_SORE_SWORD , SKILL_PLAY_SORE_SWORD , 2 , "SoreSword" , nullptr , SKILL_SOUND_SKILL_SORE_SWORD },
	{ SKILL_BEAT_UP , SKILL_PLAY_BEAT_UP , 2 , "BeatUp" , nullptr , SKILL_SOUND_SKILL_BEAT_UP },
	{ SKILL_INPES , SKILL_PLAY_INPES , 0 , "Inpes" , nullptr , SKILL_SOUND_SKILL_INPES },
	{ SKILL_BLIND , SKILL_PLAY_BLIND , 0 , "Blind" , nullptr , SKILL_SOUND_SKILL_BLIND },
	{ SKILL_FROST_WIND , SKILL_PLAY_FROST_WIND , 2 , "FrostWindBegin" , "FrostWindAttack" , SKILL_SOUND_SKILL_FROST_WIND },
	{ SKILL_POLLUTION , SKILL_PLAY_POLLUTION , 0 , "PollutedBegin" , "PollutedAttack" , SKILL_SOUND_SKILL_POLLUTION },
	{ SKILL_PASTING_SHADOW , SKILL_PLAY_PASTING_SHADOW , 1 , "PastingShadowBegin" , "PastingShadowAttack" , SKILL_SOUND_SKILL_PASTING_SHADOW },
};

// Motion speed of the untargeted casts and the radius of Alas, as Holy Valor uses.
constexpr int CastMotionSpeed = 80;
constexpr int AlasPartyRange = 200;

const AssassinSkill *FindBySkill( DWORD code )
{
	for ( const auto &skill : assassinSkills )
		if ( skill.Code==code ) return &skill;
	return nullptr;
}

const AssassinSkill *FindByPlay( int play )
{
	for ( const auto &skill : assassinSkills )
		if ( skill.Play==play ) return &skill;
	return nullptr;
}

void StartParticle( const char *name , const smCHAR *lpChar )
{
	if ( !name || !lpChar ) return;
	POINT3D pos = { lpChar->pX , lpChar->pY , lpChar->pZ };
	g_NewParticleMgr.Start( const_cast<char *>(name) , pos );
}

int HitRatingPercent( int play , int point )
{
	return play==SKILL_PLAY_PASTING_SHADOW ? Pasting_Shadow_Attack_Rating[point-1] : 0;
}

int SendHit( smCHAR *lpTarget , int ratingPercent )
{
	const int rating = lpCurPlayer->smCharInfo.Attack_Rating;
	lpCurPlayer->smCharInfo.Attack_Rating += (rating*ratingPercent)/100;
	const int damage = dm_SendTransDamage( lpTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
	lpCurPlayer->smCharInfo.Attack_Rating = rating;

	if ( !damage )
		lpCurPlayer->AttackCritcal = -1;
	else
		DamageExp( lpTarget , damage );
	return damage;
}

void StartSkillMotion( const AssassinSkill &skill , sSKILL *lpSkill , smCHAR *lpTarget , int speed )
{
	lpCurPlayer->AttackSkil = skill.Play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , lpTarget , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	lpCurPlayer->MotionLoopSpeed = speed;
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
	pUseSkill->UseTime = Alas_Time[pUseSkill->Point-1];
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
	pUseSkill->UseTime = Inpes_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Blind()
{
	pUseSkill->UseTime = Blind_Time[pUseSkill->Point-1];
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

int IsAssassinSkill( DWORD code )
{
	return FindBySkill( code )!=nullptr;
}

int OpenPlayAssassinSkill( sSKILL *lpSkill )
{
	const AssassinSkill *skill = FindBySkill( lpSkill->CODE );
	if ( !skill || skill->Hits || !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	StartSkillMotion( *skill , lpSkill , 0 , CastMotionSpeed );

	const int point = lpSkill->Point;
	const int x = lpCurPlayer->pX, y = lpCurPlayer->pY, z = lpCurPlayer->pZ;
	switch( skill->Play ) {
	case SKILL_PLAY_WISP:
		dm_SelectRange( x, y, z, Wisp_Range[point-1] , FALSE );
		dm_SendRangeDamage( x, y, z, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
		break;
	case SKILL_PLAY_SOUL_SHOCK:
		dm_SelectRange( x, y, z, Soul_Shock_Range[point-1] , FALSE );
		dm_SendRangeDamage( x, y, z, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
		break;
	}
	return TRUE;
}

int PlayAssassinSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const AssassinSkill *skill = FindBySkill( lpSkill->CODE );
	if ( !skill || !skill->Hits ) return TRUE;

	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	RetryPlayAttack( lpChar );
	StartSkillMotion( *skill , lpSkill , lpChar , GetAttackSpeedFrame( lpCurPlayer->smCharInfo.Attack_Speed ) );
	SendHit( lpChar , HitRatingPercent( skill->Play , lpSkill->Point ) );
	return TRUE;
}

void BeginAssassinSkill( smCHAR *lpChar , int skillCode )
{
	const AssassinSkill *skill = FindByPlay( skillCode&0xFF );
	if ( !skill ) return;

	if ( skill->Hits ) lpChar->AttackEffect = TRUE;
	StartParticle( skill->BeginParticle , lpChar );
	SkillPlaySound( skill->Sound , lpChar->pX,lpChar->pY,lpChar->pZ );
}

int EventAssassinSkill( smCHAR *lpChar )
{
	const AssassinSkill *skill = FindByPlay( lpChar->AttackSkil&0xFF );
	const int point = (lpChar->AttackSkil>>8)&0xF;
	if ( !skill || point<1 || point>10 ) return TRUE;

	const bool local = lpChar==lpCurPlayer;
	smCHAR *lpTarget = lpChar->chrAttackTarget;

	if ( skill->Hits ) {
		if ( !lpTarget || lpChar->MotionEvent>skill->Hits ) return TRUE;

		if ( lpChar->AttackCritcal>=0 ) {
			StartParticle( skill->EventParticle , lpTarget );
			WeaponPlaySound( lpChar );
		}
		else
			PlayWaponSoundDirect( lpChar->pX,lpChar->pY,lpChar->pZ , 13 );

		if ( !local || lpChar->MotionEvent>=skill->Hits ) return TRUE;

		if ( skill->Play==SKILL_PLAY_BEAT_UP ) {
			dm_SelectRange( lpTarget->pX, lpTarget->pY, lpTarget->pZ, Beat_Up_Range , FALSE );
			dm_SendRangeDamage( lpTarget->pX, lpTarget->pY, lpTarget->pZ, lpTarget ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		else if ( SendHit( lpTarget , HitRatingPercent( skill->Play , point ) ) )
			lpChar->AttackCritcal = 0;
		return TRUE;
	}

	if ( lpChar->MotionEvent!=1 ) return TRUE;
	StartParticle( skill->EventParticle , lpChar );
	if ( !local ) return TRUE;

	switch( skill->Play ) {
	case SKILL_PLAY_ALAS:
		SendPartySkillToServer( SKILL_PLAY_ALAS , point , AlasPartyRange , 0 , 0 , 0 , 0 );
		break;

	case SKILL_PLAY_BLIND:
		lpChar->PlayVanish = Blind_Time[point-1]*70;
		lpChar->PlayVague = 0;
		SendProcessSKillToServer( SKILL_PLAY_BLIND , point , 0, 0 );
		if ( PostEffectsEnabled() ) {
			dwM_BlurTime = dwPlayTime+Blind_Time[point-1]*1000;
			SetFilterEffect( FILTER_EFFECT_SET_MOTION_BLUR, 80 );
		}
		break;

	case SKILL_PLAY_POLLUTION:
		dm_SelectDamageCount( lpChar , Pollution_Hits[point-1] , Pollution_Range[point-1] );
		dm_SendRangeDamage( lpChar->pX,lpChar->pY,lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		break;
	}
	return TRUE;
}

void AlasPartyMember( smCHAR *lpChar , int point )
{
	if ( point<1 || point>10 ) return;
	StartParticle( "Alas" , lpChar );
	if ( lpChar!=lpCurPlayer ) return;

	cSkill.CancelContinueSkill( SKILL_ALAS );
	sSKILL alas;
	ZeroMemory( &alas , sizeof(sSKILL) );
	alas.CODE = SKILL_ALAS;
	alas.UseTime = Alas_Time[point-1];
	alas.Flag = TRUE;
	alas.Point = point;
	sinContinueSkillSet( &alas );
}

int AssassinExtraEvasion()
{
	int percent = 0;
	if ( sinChar->JOB_CODE==JOBCODE_ASSASSIN ) {
		const int point = cSkill.GetSkillPoint( SKILL_ATTACK_MASTERY );
		if ( point>0 && point<=10 ) percent += Attack_Mastery_Evasion[point-1];
	}
	for ( int i=0 ; i<MAX_CONTINUE_SKILL ; i++ )
		if ( ContinueSkill[i].Flag && ContinueSkill[i].CODE==SKILL_ALAS &&
			ContinueSkill[i].Point>0 && ContinueSkill[i].Point<=10 )
			percent += Alas_Evasion[ContinueSkill[i].Point-1];
	return percent;
}
