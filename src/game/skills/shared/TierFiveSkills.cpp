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
#include "presentation/effects/controllers/HoNewEffectFunction.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/skills/shared/TierFiveSkills.h"
#include "game/combat/damage.h"

#include "game/skills/shared/ClassSkillTable.h"

using namespace ClassSkillTable;

namespace
{
constexpr int PowerDashApproach = 190;
constexpr int PowerEnhancementMotionSpeed = 60;
// Party members received Power Enhancement (ContinueSkill Flag), as Force of Nature's.
constexpr int PartyBuffFlag = 2;

const DWORD tierFiveSkills[] = {
	SKILL_LAND_MINING , SKILL_HYPER_SONIC , SKILL_ROLLING_SMASH , SKILL_POWER_ENHANCEMENT ,
	SKILL_DOWN_HIT , SKILL_POWER_DASH , SKILL_MORTAL_BLOW , SKILL_BLOODY_BERSERKER ,
};

const int tierFivePlays[] = {
	SKILL_PLAY_LAND_MINING , SKILL_PLAY_HYPER_SONIC , SKILL_PLAY_ROLLING_SMASH , SKILL_PLAY_POWER_ENHANCEMENT ,
	SKILL_PLAY_DOWN_HIT , SKILL_PLAY_POWER_DASH , SKILL_PLAY_MORTAL_BLOW , SKILL_PLAY_BLOODY_BERSERKER ,
};

bool Targeted( DWORD code )
{
	return code==SKILL_ROLLING_SMASH || code==SKILL_DOWN_HIT || code==SKILL_POWER_DASH || code==SKILL_MORTAL_BLOW;
}

int PlayOf( DWORD code )
{
	for ( std::size_t i = 0 ; i<std::size( tierFiveSkills ) ; i++ )
		if ( tierFiveSkills[i]==code ) return tierFivePlays[i];
	return 0;
}

void StartSkillMotion( int play , sSKILL *lpSkill , smCHAR *lpTarget , int speed )
{
	lpCurPlayer->AttackSkil = play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , lpTarget , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	lpCurPlayer->MotionLoopSpeed = speed;
	lpCurPlayer->MotionLoop = 1;
}

int SendHit( smCHAR *lpTarget )
{
	const int damage = dm_SendTransDamage( lpTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
	if ( !damage )
		lpCurPlayer->AttackCritcal = -1;
	else {
		DamageExp( lpTarget , damage );
		lpCurPlayer->AttackCritcal = 1;
	}
	return damage;
}

// Rolling Smash and Down Hit roll their hits with a raised attack rating: a flat part, then a percentage.
int SendRatedHit( smCHAR *lpTarget , int flat , int percent )
{
	const int rating = lpCurPlayer->smCharInfo.Attack_Rating;
	lpCurPlayer->smCharInfo.Attack_Rating += flat;
	lpCurPlayer->smCharInfo.Attack_Rating += (lpCurPlayer->smCharInfo.Attack_Rating*percent)/100;
	const int damage = SendHit( lpTarget );
	lpCurPlayer->smCharInfo.Attack_Rating = rating;
	return damage;
}

// The camera shakes for watchers near the caster.
void ShakeNear( smCHAR *lpChar )
{
	const float dx = float(lpChar->pX-lpCurPlayer->pX)/fONE;
	const float dz = float(lpChar->pZ-lpCurPlayer->pZ)/fONE;
	const float length = (float)sqrt( dx*dx+dz*dz );
	if ( length<400.f ) EffectWaveCamera( int((400.f-length)/15.f) , 2 );
}

bool WeaponTip( smCHAR *lpChar , POINT3D &tip )
{
	return lpChar->GetAttackPoint( &tip.x , &tip.y , &tip.z )!=0;
}

void StartAura( smCHAR *lpChar , const char *first , const char *second , int seconds , DWORD code )
{
	AssaParticle_CharAura( first , lpChar , seconds , code );
	AssaParticle_CharAura( second , lpChar , seconds , code );
}

void PowerEnhancementAura( smCHAR *lpChar , int seconds )
{
	AssaParticle_CharParticle( "Skill5_Meca_PowerEnhance_Start" , lpChar );
	StartAura( lpChar , "Skill5_Mecanician_PowerEnhance1" , "Skill5_Mecanician_PowerEnhance2" , seconds , SKILL_POWER_ENHANCEMENT );
}
}

bool TierFiveSpeedWeapon( DWORD code )
{
	switch( code&sinITEM_MASK2 ) {
		case sinWA1: case sinWC1: case sinWH1: case sinWP1: case sinWS2: case sinWS1: case sinWT1:
			return true;
	}
	return false;
}

int IsTierFiveSkill( DWORD code )
{
	return PlayOf( code )!=0;
}

int IsTierFivePlay( int play )
{
	for ( const int candidate : tierFivePlays )
		if ( candidate==play ) return TRUE;
	return FALSE;
}

int OpenPlayTierFiveSkill( sSKILL *lpSkill )
{
	const int play = PlayOf( lpSkill->CODE );
	if ( !play || Targeted( lpSkill->CODE ) || !lpSkill->Point ) return FALSE;
	// The buffs are refused mid-motion and while they run; Land Mining only needs its cost.
	if ( lpSkill->CODE!=SKILL_LAND_MINING &&
		( lpCurPlayer->MotionInfo->State>=0x100 || cSkill.SearchContiueSkill( lpSkill->CODE ) ) ) return FALSE;
	if ( lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	StartSkillMotion( play , lpSkill , 0 , lpSkill->CODE==SKILL_POWER_ENHANCEMENT ? PowerEnhancementMotionSpeed : CastMotionSpeed );
	return TRUE;
}

int PlayTierFiveSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const int play = PlayOf( lpSkill->CODE );
	if ( !play || !Targeted( lpSkill->CODE ) ) return TRUE;
	// Power Dash charges monsters only.
	if ( lpSkill->CODE==SKILL_POWER_DASH &&
		( lpChar->smCharInfo.State!=smCHAR_STATE_ENEMY || lpChar->smCharInfo.Brood==smCHAR_MONSTER_USER ) ) return TRUE;

	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	RetryPlayAttack( lpChar );
	const int attackSpeed = lpCurPlayer->smCharInfo.Attack_Speed;
	switch( play ) {
		case SKILL_PLAY_ROLLING_SMASH:	StartSkillMotion( play , lpSkill , lpChar , GetAttackSpeedFrame( attackSpeed ) ); break;
		case SKILL_PLAY_DOWN_HIT:		StartSkillMotion( play , lpSkill , lpChar , GetAttackSpeedFrame( attackSpeed , 1 ) ); break;
		default:						StartSkillMotion( play , lpSkill , lpChar , CastMotionSpeed ); break;
	}
	if ( play==SKILL_PLAY_MORTAL_BLOW ) {
		// The targets are chosen at the cast and sent on the first strike, Cyclone Strike's way.
		dm_SelectRange( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, Mortal_Blow_Range[lpSkill->Point-1] , TRUE ,
			Mortal_Blow_MaxHits[lpSkill->Point-1] );
		dm_AddRangeDamage( lpChar );
	}
	return TRUE;
}

int TierFiveSkillRange( sSKILL *lpSkill )
{
	return lpSkill->CODE==SKILL_POWER_DASH && lpSkill->Point>=1 && lpSkill->Point<=10 ? PowerDashApproach*fONE : 0;
}

void BeginTierFiveSkill( smCHAR *lpChar , int skillCode )
{
	const int play = skillCode&0xFF;
	const int point = (skillCode>>8)&0xF;
	if ( !IsTierFivePlay( play ) || point<1 || point>10 ) return;

	switch( play ) {
		case SKILL_PLAY_LAND_MINING:
			SkillPlaySound( SKILL_SOUND_SKILL_ARROW_OF_RANGE , lpChar->pX,lpChar->pY,lpChar->pZ );
			AssaParticle_CharParticle( "Skill5_Mecanician_LandMining" , lpChar );
			break;
		case SKILL_PLAY_HYPER_SONIC:
			SkillPlaySound( SKILL_SOUND_SKILL_AGONY , lpChar->pX,lpChar->pY,lpChar->pZ );
			SkillMechanicianHyperSonic( lpChar );
			break;
		case SKILL_PLAY_POWER_ENHANCEMENT:
			SkillPlaySound( SKILL_SOUND_SKILL_FIRE_ELEMENTAL , lpChar->pX,lpChar->pY,lpChar->pZ );
			PowerEnhancementAura( lpChar , Power_Enhancement_Time[point-1] );
			break;
		case SKILL_PLAY_POWER_DASH:
			SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_ICE2 , lpChar->pX,lpChar->pY,lpChar->pZ );
			AssaParticle_Extinction( lpChar );
			break;
		case SKILL_PLAY_MORTAL_BLOW:
			SkillWeaponTrail( lpChar , 3.0f , "ft5_DownHit.bmp" );
			break;
		case SKILL_PLAY_BLOODY_BERSERKER:
			SkillPlaySound( SKILL_SOUND_SKILL_METAL_GOLEM , lpChar->pX,lpChar->pY,lpChar->pZ );
			SkillFighterBloodyBerserker( lpChar , (float)Bloody_Berserker_Time[point-1] );
			lpChar->AttackAnger = 200;
			break;
	}
}

int EventTierFiveSkill( smCHAR *lpChar )
{
	const int play = lpChar->AttackSkil&0xFF;
	const int point = (lpChar->AttackSkil>>8)&0xF;
	if ( point<1 || point>10 || !lpChar->MotionEvent ) return TRUE;

	const bool local = lpChar==lpCurPlayer;
	smCHAR *lpTarget = lpChar->chrAttackTarget;
	POINT3D tip;

	switch( play ) {
	case SKILL_PLAY_LAND_MINING:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_MECHANIC_BOMB2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		if ( !local ) break;
		dm_SelectRange( lpChar->pX, lpChar->pY, lpChar->pZ, Land_Mining_Range[point-1] , TRUE , Land_Mining_MaxHits[point-1] );
		dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		break;

	case SKILL_PLAY_HYPER_SONIC:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		StartAura( lpChar , "Skill5_Mecanician_HyperSonic1" , "Skill5_Mecanician_HyperSonic2" , Hyper_Sonic_Time[point-1] , SKILL_HYPER_SONIC );
		break;

	case SKILL_PLAY_POWER_ENHANCEMENT:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_ENERGY_SHIELD , lpChar->pX,lpChar->pY,lpChar->pZ );
		if ( local ) SendPartySkillToServer( play , point , Power_Enhancement_Range[point-1] , 0 , 0 , 0 , 0 );
		break;

	case SKILL_PLAY_ROLLING_SMASH:
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillPlaySound( lpChar->MotionEvent==4 ? SKILL_SOUND_SKILL_ENERGY_SHIELD : SKILL_SOUND_SKILL_DVINE_PIERCING , tip.x,tip.y,tip.z );
		g_NewParticleMgr.Start( "Skill5_Meca_RollingSmash_Hit" , tip );
		if ( lpChar->MotionEvent==3 ) SetAssaEffect( 0 , "Tornado.ASE" , lpChar , 0 , 0 );
		if ( lpChar->MotionEvent==4 ) {
			POINT3D ground = { lpTarget->pX , lpTarget->pY+0x7D0 , lpTarget->pZ };
			g_NewParticleMgr.Start( "Skill5_Meca_RollingSmash_Down" , ground );
		}
		if ( local ) SendRatedHit( lpTarget , Rolling_Smash_Rating[point-1] , Rolling_Smash_RatingPercent[point-1] );
		break;

	case SKILL_PLAY_DOWN_HIT:
		ShakeNear( lpChar );
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillWeaponTrail( lpChar , 1.0f , "ft5_DownHit.bmp" );
		if ( !local ) break;
		SetDynLight( tip.x, tip.y, tip.z, 255, 150, 80, 255, 120 , 3 );
		if ( lpChar->MotionEvent==3 ) {
			StartEffect( tip.x, tip.y, tip.z, "Light1.ini" );
			SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		}
		else
			g_NewParticleMgr.Start( "Skill5_Fighter_DownHit" , tip );
		SendRatedHit( lpTarget , 0 , Down_Hit_Accuracy[point-1] );
		break;

	case SKILL_PLAY_POWER_DASH:
		if ( !local || !lpTarget || lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_EXTINTION , lpChar->pX,lpChar->pY,lpChar->pZ );
		SetAssaEffect( 0 , "PowerDash.ASE" , lpTarget , 0 , 0 );
		SetAssaEffect( 0 , "PowerDash2.ASE" , lpTarget , 0 , 0 );
		SendHit( lpTarget );
		break;

	case SKILL_PLAY_MORTAL_BLOW:
		ShakeNear( lpChar );
		if ( !lpTarget ) break;
		if ( local && lpChar->MotionEvent==1 )
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, lpTarget , 0, 0, 0, 0, lpChar->AttackSkil );
		if ( WeaponTip( lpChar , tip ) ) {
			StartEffect( tip.x, tip.y, tip.z, "SkillTripleImpactHit.ini" );
			SetDynLight( tip.x, tip.y, tip.z, 255, 150, 80, 255, 120 , 3 );
		}
		SkillPlaySound( SKILL_SOUND_SKILL_SWING1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_BLOODY_BERSERKER:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_HALL_OF_VALHALLA , lpChar->pX,lpChar->pY,lpChar->pZ );
		// Only the caster tells the server (the original clients sent it from every watcher).
		if ( local ) SendProcessSKillToServer( play , point , 0, 0 );
		break;
	}
	return TRUE;
}

void TierFivePartyMember( smCHAR *lpChar , int play , int point )
{
	if ( play!=SKILL_PLAY_POWER_ENHANCEMENT || point<1 || point>10 ) return;
	const int seconds = Power_Enhancement_Time[point-1];
	PowerEnhancementAura( lpChar , seconds );
	if ( lpChar!=lpCurPlayer || cSkill.SearchContiueSkillIndex( SKILL_POWER_ENHANCEMENT ) ) return;

	GrantContinueSkill( SKILL_POWER_ENHANCEMENT , seconds , point , PartyBuffFlag );
	cInvenTory.SetItemToChar();
}

int TierFiveMotionSpeedPercent( DWORD weaponCode )
{
	return TierFiveSpeedWeapon( weaponCode ) ? ContinueSkillValue( SKILL_HYPER_SONIC , Hyper_Sonic_Speed ) : 0;
}
