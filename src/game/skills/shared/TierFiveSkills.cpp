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
#include "presentation/effects/AssaParticle.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/skills/shared/TierFiveSkills.h"
#include "game/combat/damage.h"
#include "game/skills/CompanionSkills.h"

#include "game/skills/shared/ClassSkillTable.h"

using namespace ClassSkillTable;

namespace
{
constexpr int PowerDashApproach = 190;
constexpr int EvadeShotApproach = 300;
// Evade Shot and Nature Splash draw at this motion speed; Soul Breaker strikes at it.
constexpr int ArcherShotMotionSpeed = 100;
constexpr int CrescentMoonMotionSpeed = 80;
constexpr int SummonMotionSpeed = 80;
constexpr int TalariaApproach = 200;
constexpr int HolyBenedicPartyRange = 200;

constexpr int PowerEnhancementMotionSpeed = 60;
// Party members received Power Enhancement (ContinueSkill Flag), as Force of Nature's.
constexpr int PartyBuffFlag = 2;

const DWORD tierFiveSkills[] = {
	SKILL_LAND_MINING , SKILL_HYPER_SONIC , SKILL_ROLLING_SMASH , SKILL_POWER_ENHANCEMENT ,
	SKILL_DOWN_HIT , SKILL_POWER_DASH , SKILL_MORTAL_BLOW , SKILL_BLOODY_BERSERKER ,
	SKILL_DANCING_REAPER , SKILL_FINAL_SPEAR , SKILL_AMPLIFIED , SKILL_SIDE_SPIN_ATTACK ,
	SKILL_EVADE_SHOT , SKILL_THUNDER_ROOP , SKILL_NATURE_SPLASH , SKILL_CIRCLE_TRAP ,
	SKILL_SOUL_BREAKER , SKILL_CRESCENT_MOON , SKILL_SAINT_BLADE , SKILL_HOLY_BENEDIC ,
	SKILL_TALARIA , SKILL_GALAXY_COUP , SKILL_SUMMON_ARCUDA , SKILL_SNIPPY_FEAR ,
	SKILL_SPIRIT_IMPACT , SKILL_PIERCING_ICE , SKILL_SUMMON_RAMIEL , SKILL_BLESSING_KRISHNA ,
	SKILL_SILRAPHIM , SKILL_VIS_TENUS , SKILL_PRIMA_IGNIS , SKILL_THIRD_ANIMA ,
};

const int tierFivePlays[] = {
	SKILL_PLAY_LAND_MINING , SKILL_PLAY_HYPER_SONIC , SKILL_PLAY_ROLLING_SMASH , SKILL_PLAY_POWER_ENHANCEMENT ,
	SKILL_PLAY_DOWN_HIT , SKILL_PLAY_POWER_DASH , SKILL_PLAY_MORTAL_BLOW , SKILL_PLAY_BLOODY_BERSERKER ,
	SKILL_PLAY_DANCING_REAPER , SKILL_PLAY_FINAL_SPEAR , SKILL_PLAY_AMPLIFIED , SKILL_PLAY_SIDE_SPIN_ATTACK ,
	SKILL_PLAY_EVADE_SHOT , SKILL_PLAY_THUNDER_ROOP , SKILL_PLAY_NATURE_SPLASH , SKILL_PLAY_CIRCLE_TRAP ,
	SKILL_PLAY_SOUL_BREAKER , SKILL_PLAY_CRESCENT_MOON , SKILL_PLAY_SAINT_BLADE , SKILL_PLAY_HOLY_BENEDIC ,
	SKILL_PLAY_TALARIA , SKILL_PLAY_GALAXY_COUP , SKILL_PLAY_SUMMON_ARCUDA , SKILL_PLAY_SNIPPY_FEAR ,
	SKILL_PLAY_SPIRIT_IMPACT , SKILL_PLAY_PIERCING_ICE , SKILL_PLAY_SUMMON_RAMIEL , SKILL_PLAY_BLESSING_KRISHNA ,
	SKILL_PLAY_SILRAPHIM , SKILL_PLAY_VIS_TENUS , SKILL_PLAY_PRIMA_IGNIS , SKILL_PLAY_THIRD_ANIMA ,
};

// The caster's own Vis Tenus runs until this time; the next one waits for it.
DWORD visTenusUntil = 0;

// Holy Benedic and Talaria go on the caster, or on a clicked player.
bool OnPlayer( DWORD code )
{
	return code==SKILL_HOLY_BENEDIC || code==SKILL_TALARIA || code==SKILL_THIRD_ANIMA;
}

// Cast without a target: Land Mining's area, the buffs and the summon.
bool SelfCast( DWORD code )
{
	switch( code ) {
		case SKILL_LAND_MINING: case SKILL_HYPER_SONIC: case SKILL_POWER_ENHANCEMENT: case SKILL_BLOODY_BERSERKER:
		case SKILL_AMPLIFIED: case SKILL_HOLY_BENEDIC: case SKILL_TALARIA: case SKILL_SUMMON_ARCUDA:
		case SKILL_SUMMON_RAMIEL: case SKILL_BLESSING_KRISHNA: case SKILL_THIRD_ANIMA:
			return true;
	}
	return false;
}

bool Targeted( DWORD code )
{
	return !SelfCast( code ) || OnPlayer( code );
}

// The aura that marks a running Holy Benedic, Talaria or Third Anima.
bool HasPlayerBuff( smCHAR *lpChar , DWORD code )
{
	if ( code==SKILL_THIRD_ANIMA ) return sinHasEffect( lpChar , SKILL_THIRD_ANIMA )!=FALSE;
	return AssaSkillParticleAura::Find( lpChar , code )!=nullptr;
}

// Third Anima goes on a Magician, Priestess or Shaman.
bool ThirdAnimaTakes( smCHAR *lpChar )
{
	const int job = lpChar->smCharInfo.JOB_CODE;
	return job==JOBCODE_MAGICIAN || job==JOBCODE_PRIESTESS || job==JOBCODE_SHAMAN;
}

// Power Dash, Evade Shot and Vis Tenus are used on monsters only; Vis Tenus not on the bosses either.
bool MonsterOnly( DWORD code , smCHAR *lpTarget )
{
	if ( code!=SKILL_POWER_DASH && code!=SKILL_EVADE_SHOT && code!=SKILL_VIS_TENUS ) return false;
	if ( lpTarget->smCharInfo.State!=smCHAR_STATE_ENEMY || lpTarget->smCharInfo.Brood==smCHAR_MONSTER_USER ) return true;
	return code==SKILL_VIS_TENUS && VisTenusRefused( lpTarget->smCharInfo.dwCharSoundCode );
}

// The right hand's weapon damage, which the spells send.
void WeaponDamage( int damage[2] )
{
	damage[0] = damage[1] = 0;
	if ( !sInven[0].ItemIndex ) return;
	const sITEMINFO &weapon = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo;
	damage[0] = weapon.Damage[0];
	damage[1] = weapon.Damage[1];
}

void SendSpellArea( smCHAR *lpCenter , int radius , DWORD skillCode )
{
	int weapon[2];
	WeaponDamage( weapon );
	dm_SelectRange( lpCenter->pX, lpCenter->pY, lpCenter->pZ, radius , FALSE );
	dm_SendRangeDamage( lpCenter->pX, lpCenter->pY, lpCenter->pZ, 0 , weapon[0], weapon[1], 0, 0, skillCode );
}

// Piercing Ice and Prima Ignis never miss.
void SendSpellHit( smCHAR *lpTarget , DWORD skillCode )
{
	int weapon[2];
	WeaponDamage( weapon );
	const int damage = dm_SendTransDamage( lpTarget , weapon[0],weapon[1] , 0, 0, skillCode , FALSE );
	if ( damage ) DamageExp( lpTarget , damage );
}

void CastingCircle( smCHAR *lpChar , int kind )
{
	POINT3D pos = { lpChar->pX , lpChar->pY , lpChar->pZ };
	sinEffect_StartMagic( &pos , kind );
}

void TalariaOn( smCHAR *lpChar , int point )
{
	AssaParticle_CharParticle( "Skill5_Atalanta_Talaria_EndEffect" , lpChar );
	AssaParticle_CharAura( "Skill5_Atalanta_Talaria_KeepEffect" , lpChar , SkillLevels<SKILL_TALARIA, SkillColumn::Time>()[point-1] , SKILL_TALARIA );
}

void HolyBenedicOn( smCHAR *lpChar , int point )
{
	AssaParticle_CharParticle( "Skill5_Knight_HolyBenedic2" , lpChar );
	AssaParticle_CharAura( "Skill5_Knight_HolyBenedic" , lpChar , SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>()[point-1] , SKILL_HOLY_BENEDIC );
}

void FinalSpearOn( smCHAR *lpTarget )
{
	SetAssaEffect( 0 , "pk5_FinalSpear.ASE" , lpTarget , 0 , 0 );
	AssaParticle_CharParticle( "Skill5_PikeMan_FinalSpear3" , lpTarget );
	AssaParticle_CharParticle( "Skill5_PikeMan_FinalSpear4" , lpTarget );
}

void SendArea( smCHAR *lpCenter , int radius , DWORD skillCode )
{
	dm_SelectRange( lpCenter->pX, lpCenter->pY, lpCenter->pZ, radius , FALSE );
	dm_SendRangeDamage( lpCenter->pX, lpCenter->pY, lpCenter->pZ, 0 ,0, 0, 0, 0, skillCode );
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

void PowerEnhancementAura( smCHAR *lpChar , int seconds )
{
	AssaParticle_CharParticle( "Skill5_Meca_PowerEnhance_Start" , lpChar );
	AssaParticle_CharAura( { "Skill5_Mecanician_PowerEnhance1" , "Skill5_Mecanician_PowerEnhance2" } , lpChar , seconds ,
		SKILL_POWER_ENHANCEMENT , AuraAnchor::Weapon );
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
	if ( !play || !SelfCast( lpSkill->CODE ) || !lpSkill->Point ) return FALSE;
	// The buffs and the summon are refused mid-motion and while they run; Land Mining only needs its cost.
	if ( lpSkill->CODE!=SKILL_LAND_MINING && lpCurPlayer->MotionInfo->State>=0x100 ) return FALSE;
	if ( OnPlayer( lpSkill->CODE ) ) {
		// With a player selected, Talaria and Third Anima go to that player through the attack path.
		if ( HasPlayerBuff( lpCurPlayer , lpSkill->CODE ) || (lpSkill->CODE!=SKILL_HOLY_BENEDIC && lpCharSelPlayer) ||
			(lpSkill->CODE==SKILL_THIRD_ANIMA && cSkill.SearchContiueSkill( lpSkill->CODE )) ) return FALSE;
	}
	else if ( lpSkill->CODE!=SKILL_LAND_MINING && cSkill.SearchContiueSkill( lpSkill->CODE ) ) return FALSE;
	// Summon Ramiel and Summon Muspell exclude each other.
	if ( lpSkill->CODE==SKILL_SUMMON_RAMIEL && cSkill.SearchContiueSkill( SKILL_SUMMON_MUSPELL ) ) return FALSE;
	if ( lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	int speed = CastMotionSpeed;
	if ( lpSkill->CODE==SKILL_POWER_ENHANCEMENT ) speed = PowerEnhancementMotionSpeed;
	if ( lpSkill->CODE==SKILL_SUMMON_ARCUDA ) speed = SummonMotionSpeed;
	StartSkillMotion( play , lpSkill , 0 , speed );
	if ( OnPlayer( lpSkill->CODE ) ) {
		SendProcessSKillToServer( play , lpSkill->Point , 0, 0 );
		lpCurPlayer->chrAttackTarget = 0;
	}
	if ( lpSkill->CODE==SKILL_SUMMON_RAMIEL || lpSkill->CODE==SKILL_BLESSING_KRISHNA ) SendProcessSKillToServer( play , lpSkill->Point , 0, 0 );
	// The caster's Third Anima ends a running Spirit Elemental.
	if ( lpSkill->CODE==SKILL_THIRD_ANIMA ) {
		SwitchSkill( lpSkill );
		GrantContinueSkill( SKILL_THIRD_ANIMA , SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>()[lpSkill->Point-1] , lpSkill->Point );
		cInvenTory.SetItemToChar();
	}
	// The caster's Holy Benedic icon; Talaria's comes from the server.
	if ( lpSkill->CODE==SKILL_HOLY_BENEDIC && !cSkill.SearchContiueSkillIndex( SKILL_HOLY_BENEDIC ) )
		GrantContinueSkill( SKILL_HOLY_BENEDIC , SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>()[lpSkill->Point-1] , lpSkill->Point );
	return TRUE;
}

int PlayTierFiveSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const int play = PlayOf( lpSkill->CODE );
	if ( !play || !Targeted( lpSkill->CODE ) ) return TRUE;
	if ( MonsterOnly( lpSkill->CODE , lpChar ) ) return TRUE;
	if ( OnPlayer( lpSkill->CODE ) ) {
		// On another player: the server gives it to them unless it already runs.
		if ( lpChar->smCharInfo.State!=smCHAR_STATE_USER || HasPlayerBuff( lpChar , lpSkill->CODE ) || !lpSkill->Point ||
			(lpSkill->CODE==SKILL_THIRD_ANIMA && !ThirdAnimaTakes( lpChar )) || lpSkill->Skill_Info.FuncPointer()!=TRUE ) return TRUE;
		StartSkillMotion( play , lpSkill , lpChar , CastMotionSpeed );
		SendProcessSKillToServer( play , lpSkill->Point , lpChar->dwObjectSerial , 0 );
		return TRUE;
	}

	// Vis Tenus waits for the caster's last one to end.
	if ( lpSkill->CODE==SKILL_VIS_TENUS && dwPlayTime<visTenusUntil ) return TRUE;
	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	RetryPlayAttack( lpChar );
	const int attackSpeed = lpCurPlayer->smCharInfo.Attack_Speed;
	switch( play ) {
		case SKILL_PLAY_ROLLING_SMASH:
		case SKILL_PLAY_DANCING_REAPER:
		case SKILL_PLAY_FINAL_SPEAR:
		case SKILL_PLAY_SIDE_SPIN_ATTACK:
		case SKILL_PLAY_GALAXY_COUP:
		case SKILL_PLAY_SNIPPY_FEAR:
			StartSkillMotion( play , lpSkill , lpChar , GetAttackSpeedFrame( attackSpeed ) );
			break;
		case SKILL_PLAY_DOWN_HIT:
		case SKILL_PLAY_THUNDER_ROOP:
		case SKILL_PLAY_CIRCLE_TRAP:
		case SKILL_PLAY_SAINT_BLADE:
		case SKILL_PLAY_SPIRIT_IMPACT:
		case SKILL_PLAY_PIERCING_ICE:
		case SKILL_PLAY_PRIMA_IGNIS:
			StartSkillMotion( play , lpSkill , lpChar , GetAttackSpeedFrame( attackSpeed , 1 ) );
			break;
		case SKILL_PLAY_EVADE_SHOT:
		case SKILL_PLAY_NATURE_SPLASH:
		case SKILL_PLAY_SOUL_BREAKER:
			StartSkillMotion( play , lpSkill , lpChar , ArcherShotMotionSpeed );
			break;
		case SKILL_PLAY_CRESCENT_MOON:
			StartSkillMotion( play , lpSkill , lpChar , CrescentMoonMotionSpeed );
			break;
		default:
			StartSkillMotion( play , lpSkill , lpChar , CastMotionSpeed );
			break;
	}
	// Dancing Reaper, Soul Breaker and Saint Blade, and Thunder Roop's first arrow, hit as the cast starts.
	if ( play==SKILL_PLAY_DANCING_REAPER || play==SKILL_PLAY_SAINT_BLADE ) SendHit( lpChar );
	if ( play==SKILL_PLAY_THUNDER_ROOP ) SendRatedHit( lpChar , 0 , SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Accuracy>()[lpSkill->Point-1] );
	if ( play==SKILL_PLAY_SOUL_BREAKER ) SendRatedHit( lpChar , SkillLevels<SKILL_SOUL_BREAKER, SkillColumn::Accuracy>()[lpSkill->Point-1] , 0 );
	if ( play==SKILL_PLAY_VIS_TENUS ) visTenusUntil = dwPlayTime+SkillLevels<SKILL_VIS_TENUS, SkillColumn::Time>()[lpSkill->Point-1]*1000;
	if ( play==SKILL_PLAY_MORTAL_BLOW ) {
		// The targets are chosen at the cast and sent on the first strike, Cyclone Strike's way.
		dm_SelectRange( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::Range>()[lpSkill->Point-1] , TRUE ,
			SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::MaxHits>()[lpSkill->Point-1] );
		dm_AddRangeDamage( lpChar );
	}
	return TRUE;
}

int TierFiveSkillRange( sSKILL *lpSkill , int attackRange )
{
	if ( lpSkill->Point<1 || lpSkill->Point>10 ) return 0;
	switch( lpSkill->CODE ) {
		case SKILL_POWER_DASH:		return PowerDashApproach*fONE;
		case SKILL_EVADE_SHOT:		return EvadeShotApproach*fONE;
		case SKILL_THUNDER_ROOP:	return attackRange+SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Range>()[lpSkill->Point-1]*fONE;
		case SKILL_SNIPPY_FEAR:		return attackRange+SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Range>()[lpSkill->Point-1]*fONE;
		case SKILL_TALARIA:			return TalariaApproach*fONE;
	}
	return 0;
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
			PowerEnhancementAura( lpChar , SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Time>()[point-1] );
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
			SkillFighterBloodyBerserker( lpChar , (float)SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Time>()[point-1] );
			lpChar->AttackAnger = 200;
			break;
		case SKILL_PLAY_DANCING_REAPER:
			SkillWeaponTrail( lpChar , 2.0f , "light3_02.bmp" );
			break;
		case SKILL_PLAY_FINAL_SPEAR:
			if ( !lpChar->chrAttackTarget ) break;
			AssaParticle_BoneParticles( { "Skill5_PikeMan_FinalSpear1" , "Skill5_PikeMan_FinalSpear2" } , lpChar , AuraTicks( 2 ) , AuraAnchor::Weapon );
			break;
		case SKILL_PLAY_AMPLIFIED:
			AssaParticle_CharAura( "Skill5PikemanAmplified" , lpChar , 3 , SKILL_AMPLIFIED );
			break;
		case SKILL_PLAY_SIDE_SPIN_ATTACK:
			SkillWeaponTrail( lpChar , 2.0f , "Ray03.bmp" );
			break;
		case SKILL_PLAY_EVADE_SHOT:
			AssaParticle_BoneParticles( { "Skill5_Acher_EvadeShot2" , "Skill5_Acher_EvadeShot3" } , lpChar , AuraTicks( 3 ) , AuraAnchor::Weapon );
			AssaParticle_CharParticleAhead( "Skill5_Acher_Evade_ShotEffect" , lpChar , 25 , 0xBB8 );
			AssaParticle_CharParticle( "Skill5_Acher_EvadeShot4" , lpChar );
			SkillPlaySound( SKILL_SOUND_PHYSICAL_ABSORB1 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_THUNDER_ROOP:
			StartEffect( lpChar->pX, lpChar->pY, lpChar->pZ, "ThunderRoop2.ini" );
			SkillPlaySound( SKILL_SOUND_SKILL_FIRE_ELEMENTAL , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_CIRCLE_TRAP:
			SkillPlaySound( SKILL_SOUND_SKILL_DRASTICSPIRIT1 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_SOUL_BREAKER:
			SkillPlaySound( SKILL_SOUND_EXTREME_SHIELD , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_CRESCENT_MOON:
			AssaParticle_BoneParticles( { "Skill5_Knight_CrescentMoon1" , "Skill5_Knight_CrescentMoon1" } , lpChar , 3*70 + 40 , AuraAnchor::Weapon );
			break;
		case SKILL_PLAY_SAINT_BLADE:
			SkillPlaySound( SKILL_SOUND_SKILL_VANISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_HOLY_BENEDIC:
			AssaParticle_BoneParticles( { "Skill5KnightHolyBenedicHand1" , "Skill5KnightHolyBenedicHand2" } , lpChar , AuraTicks( 3 ) , AuraAnchor::LeftHand );
			SkillPlaySound( SKILL_SOUND_SKILL_RAGE_OF_ZECRAM3 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_TALARIA:
			AssaParticle_CharParticle( "Skill5_Atalanta_Talaria_StartEffect" , lpChar );
			SkillPlaySound( SKILL_SOUND_SKILL_HOLYREFLECTION1 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_PIERCING_ICE:
			CastingCircle( lpChar , 1 );
			SkillPlaySound( SKILL_SOUND_SKILL_GRAND_CROSS , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_BLESSING_KRISHNA:
			CastingCircle( lpChar , 1 );
			SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_CAST , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_SILRAPHIM:
			CastingCircle( lpChar , 2 );
			SkillPlaySound( SKILL_SOUND_SKILL_METAL_GOLEM , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_VIS_TENUS:
			SkillPlaySound( SKILL_SOUND_SKILL_VAGUE , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_PRIMA_IGNIS:
			CastingCircle( lpChar , 2 );
			SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE3 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_THIRD_ANIMA:
			CastingCircle( lpChar , 2 );
			SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		case SKILL_PLAY_GALAXY_COUP:
			SkillPlaySound( SKILL_SOUND_JUMPING_CRASH1 , lpChar->pX,lpChar->pY,lpChar->pZ );
			AssaParticle_CharParticle( "Skill5_Atalanta_Galaxy_CoupEffect" , lpChar );
			if ( lpChar->chrAttackTarget ) AssaParticle_CharParticle( "Skill5AtalantaGalaxyCoup" , lpChar->chrAttackTarget );
			SkillPlaySound( SKILL_SOUND_SKILL_ARROW_OF_RANGE , lpChar->pX,lpChar->pY,lpChar->pZ );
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
		StartEffect( lpChar->pX , lpChar->pY+1000 , lpChar->pZ , EFFECT_FIRE_HIT1 , point );
		if ( !local ) break;
		dm_SelectRange( lpChar->pX, lpChar->pY, lpChar->pZ, SkillLevels<SKILL_LAND_MINING, SkillColumn::Range>()[point-1] , TRUE , SkillLevels<SKILL_LAND_MINING, SkillColumn::MaxHits>()[point-1] );
		dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		break;

	case SKILL_PLAY_HYPER_SONIC:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		AssaParticle_WeaponOrbit( "Skill5_Mecanician_HyperSonic1" , "Skill5_Mecanician_HyperSonic2" , lpChar , SkillLevels<SKILL_HYPER_SONIC, SkillColumn::Time>()[point-1] , SKILL_HYPER_SONIC );
		break;

	case SKILL_PLAY_POWER_ENHANCEMENT:
		if ( lpChar->MotionEvent!=1 ) break;
		SkillPlaySound( SKILL_SOUND_SKILL_ENERGY_SHIELD , lpChar->pX,lpChar->pY,lpChar->pZ );
		if ( local ) SendPartySkillToServer( play , point , SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Range>()[point-1] , 0 , 0 , 0 , 0 );
		break;

	case SKILL_PLAY_ROLLING_SMASH:
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillPlaySound( lpChar->MotionEvent==4 ? SKILL_SOUND_SKILL_ENERGY_SHIELD : SKILL_SOUND_SKILL_DVINE_PIERCING , tip.x,tip.y,tip.z );
		g_NewParticleMgr.StartOneShot( "Skill5_Meca_RollingSmash_Hit" , tip );
		if ( lpChar->MotionEvent==3 ) AssaParticle_RollingSmashTornado( lpChar );
		if ( lpChar->MotionEvent==4 ) {
			POINT3D ground = { lpTarget->pX , lpTarget->pY+0x7D0 , lpTarget->pZ };
			g_NewParticleMgr.StartOneShot( "Skill5_Meca_RollingSmash_Down" , ground );
		}
		if ( local ) SendRatedHit( lpTarget , SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::Rating>()[point-1] , SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::RatingPercent>()[point-1] );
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
			g_NewParticleMgr.StartOneShot( "Skill5_Fighter_DownHit" , tip );
		SendRatedHit( lpTarget , 0 , SkillLevels<SKILL_DOWN_HIT, SkillColumn::Accuracy>()[point-1] );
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
		StartSkill( lpChar->pX , lpChar->pY , lpChar->pZ , 0 , 0 , 0 , EFFECT_BLOODKNIGHT_SKILL , point );
		// Only the caster tells the server (the original clients sent it from every watcher).
		if ( local ) SendProcessSKillToServer( play , point , 0, 0 );
		break;

	case SKILL_PLAY_DANCING_REAPER:
		// The hit left with the cast; the event shows whether it landed.
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		if ( lpChar->AttackCritcal<0 ) {
			PlayWaponSoundDirect( lpChar->pX, lpChar->pY, lpChar->pZ, 13 );
			break;
		}
		AssaParticle_CharParticle( "Skill3Hit7" , lpTarget );
		if ( lpChar->MotionEvent==1 ) {
			StartEffect( lpTarget->pX, lpTarget->pY, lpTarget->pZ, EFFECT_CRITICAL_HIT1 , 1 );
			SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		}
		break;

	case SKILL_PLAY_FINAL_SPEAR:
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		if ( local ) {
			dm_SelectDamageCount( lpChar , SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::MaxHits>()[point-1] , SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::Range>()[point-1] );
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 , lpChar->smCharInfo.Attack_Damage[0],
				lpChar->smCharInfo.Attack_Damage[1], 0, 0, lpChar->AttackSkil );
		}
		if ( SkillPlay_AreaTargets_Effect( lpChar , SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::Range>()[point-1] , SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::MaxHits>()[point-1] , FinalSpearOn )>0 )
			SkillPlaySound( SKILL_SOUND_SKILL_VENOM_SPEAR2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_AMPLIFIED:
		if ( !local ) break;
		// Physical Absorb's shield shows the buff.
		lpChar->dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
		StartSkill( lpChar->pX,lpChar->pY,lpChar->pZ , 0, lpChar->Angle.y , 0, lpChar , SKILL_SHIELD1 , point );
		SkillPlaySound( SKILL_SOUND_SKILL_EXTINTION , lpChar->pX,lpChar->pY,lpChar->pZ );
		SendProcessSKillToServer( play , point , 0, 0 );
		break;

	case SKILL_PLAY_SIDE_SPIN_ATTACK:
		if ( !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		if ( lpChar->AttackCritcal<0 )
			PlayWaponSoundDirect( lpChar->pX, lpChar->pY, lpChar->pZ, 13 );
		else if ( lpChar->MotionEvent==1 ) {
			SkillWarriorDestroyerHit( &tip );
			SetDynLight( tip.x, tip.y, tip.z, 100, 0,0,0, 400 , 10 );
			SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , lpChar->pX,lpChar->pY,lpChar->pZ );
		}
		else {
			StartSkill( lpTarget->pX, lpTarget->pY+0x1600, lpTarget->pZ, 0,0,0, SKILL_TRIPLE_IMPACT , 0 );
			SetDynLight( lpTarget->pX, lpTarget->pY+0x1600, lpTarget->pZ, 100, 0,0,0, 400 , 10 );
			SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		}
		if ( local && lpChar->MotionEvent<3 ) SendHit( lpTarget );
		break;

	case SKILL_PLAY_EVADE_SHOT:
		if ( !lpTarget ) break;
		if ( lpChar->MotionEvent==1 ) {
			AssaParticle_CharParticle( "Skill3Hit3" , lpTarget );
			SkillPlaySound( SKILL_SOUND_SKILL_EXTREM_RAGE1 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		}
		if ( !local || lpChar->MotionEvent!=2 || !WeaponTip( lpChar , tip ) ) break;
		StartSkillDest( tip.x,tip.y,tip.z , lpTarget->pX,lpTarget->pY+0x1800,lpTarget->pZ , SKILL_AVALANCHE , 0 );
		SendHit( lpTarget );
		SkillPlaySound( SKILL_SOUND_PERFECT_AIM , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_THUNDER_ROOP:
		if ( lpChar->MotionEvent!=1 || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillPlaySound( SKILL_SOUND_PERFECT_AIM , lpChar->pX,lpChar->pY,lpChar->pZ );
		{
			// The lightning arrow leaves the weapon for 28 units above the target (ePT 0x42b8ce).
			POINT3D aim = { lpTarget->pX , lpTarget->pY+28*fONE , lpTarget->pZ };
			AssaParticle_LightingJavelin( &tip , &aim , "Skill5ArcherThubderRoopShot2" );
		}
		if ( local ) SendRatedHit( lpTarget , 0 , SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Accuracy>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_DIVINELIGHTNING2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_NATURE_SPLASH:
		if ( lpChar->MotionEvent!=1 || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillPlaySound( SKILL_SOUND_PERFECT_AIM , lpChar->pX,lpChar->pY,lpChar->pZ );
		StartSkillDest( tip.x,tip.y,tip.z , lpTarget->pX,lpTarget->pY+0x1800,lpTarget->pZ , SKILL_AVALANCHE , 0 );
		SetAssaEffect( 0 , "NatureSplash.ASE" , lpChar , 0 , 0x1F40 );
		AssaParticle_CharParticleAhead( "EvilMaple" , lpChar , 25 , 0 );
		if ( local ) SendArea( lpTarget , SkillLevels<SKILL_NATURE_SPLASH, SkillColumn::Range>()[point-1] , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_FIRE_ELEMENTAL , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_SOUL_BREAKER:
		// The hit left with the cast.
		if ( lpChar->MotionEvent!=1 || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SetAssaEffect( 0 , "Piercing.ASE" , lpChar , 0 , 0 );
		AssaParticle_CharParticle( "Piercing1" , lpChar );
		SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_CRESCENT_MOON:
		if ( lpChar->MotionEvent!=1 || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		AssaParticle_CharParticle( "Skill5_Knight_CrescentMoon2" , lpTarget );
		SetAssaEffect( 0 , "CresentMoon.ASE" , lpChar , 0 , 0 );
		if ( local ) SendArea( lpTarget , SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Range>()[point-1] , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_AUTOMATION2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_SAINT_BLADE:
		if ( !lpTarget ) break;
		if ( lpChar->MotionEvent==1 ) {
			// The second hit rolls with Grand Cross's attack rating bonus, by the caster's Grand Cross level.
			if ( local ) {
				const int grandCross = cSkill.GetSkillPoint( SKILL_GRAND_CROSS );
				SendRatedHit( lpTarget , 0 , grandCross>0 && grandCross<=10 ? SkillLevels<SKILL_GRAND_CROSS, SkillColumn::AttackRate>()[grandCross-1] : 0 );
			}
			SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2 , lpChar->pX,lpChar->pY,lpChar->pZ );
			break;
		}
		if ( lpChar->MotionEvent!=2 || !WeaponTip( lpChar , tip ) ) break;
		AssaParticle_CharParticle( "Skill5_Knight_SaintBlade1" , lpTarget );
		AssaParticle_CharParticle( "Skill5_Knight_SaintBlade2" , lpTarget );
		SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_HOLY_BENEDIC:
		if ( !local ) break;
		HolyBenedicOn( lpChar , point );
		SkillPlaySound( SKILL_SOUND_SKILL_FORCE_OF_NATURE , lpChar->pX,lpChar->pY,lpChar->pZ );
		SendPartySkillToServer( play , point , HolyBenedicPartyRange , 0 , 0 , 0 , 0 );
		break;

	case SKILL_PLAY_TALARIA:
		TalariaOn( lpTarget && lpTarget->smCharInfo.State==smCHAR_STATE_USER ? lpTarget : lpChar , point );
		SkillPlaySound( SKILL_SOUND_SKILL_WINDY1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_GALAXY_COUP:
		if ( !local || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		{
			// The monsters around the target are rolled with a raised attack rating.
			const int rating = lpChar->smCharInfo.Attack_Rating;
			lpChar->smCharInfo.Attack_Rating += (rating*SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Accuracy>()[point-1])/100;
			dm_SelectRange( lpTarget->pX, lpTarget->pY, lpTarget->pZ, SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Range>()[point-1] , TRUE );
			dm_SendRangeDamage( lpTarget->pX, lpTarget->pY, lpTarget->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
			lpChar->smCharInfo.Attack_Rating = rating;
		}
		SkillPlaySound( SKILL_SOUND_SCOUT_HAWK1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_SUMMON_ARCUDA:
		if ( !local ) break;
		SendProcessSKillToServer( play , point , 0, 0 );
		AssaParticle_CharParticle( "Skill5_Atalanta_SummonArcuda_Effect" , lpChar );
		break;

	case SKILL_PLAY_SNIPPY_FEAR:
		if ( !lpTarget || lpChar->MotionEvent>2 ) break;
		AssaParticle_ParticleShot( lpChar , lpTarget , "Skill5AtalantaSnippyFearShot" , nullptr , 0 , 0 );
		if ( local ) SendHit( lpTarget );
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_SPIRIT_IMPACT:
		if ( !lpTarget ) break;
		StartEffect( lpChar->pX, lpChar->pY+0x1800, lpChar->pZ, "SkillSpiritImpact1.ini" );
		StartEffect( lpTarget->pX, lpTarget->pY+0x1800, lpTarget->pZ, "SkillSpiritImpact2.ini" );
		// Both original clients select within Crescent Moon's radius; Spirit Impact's own is the server's tolerance.
		if ( local ) SendSpellArea( lpTarget , SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Range>()[point-1] , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_ASSASSIN_EYE , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_PIERCING_ICE:
		SkillPlaySound( SKILL_SOUND_SKILL_RAGE_OF_ZECRAM2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		if ( !lpTarget ) break;
		AssaParticle_ParticleShot( lpChar , lpTarget , "Skill5PriestessPiercingIce1" , "Skill5PriestessPiercingIceHit" , 0 , 0 , "Skill5PriestessPiercingIce2" );
		if ( local ) SendSpellHit( lpTarget , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_VENOM_SPEAR2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_SUMMON_RAMIEL:
		SkillCelestialRamiel( lpChar , (float)SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Time>()[point-1] , (float)SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Delay>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_GRANDHEALING , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_BLESSING_KRISHNA:
		AssaParticle_CharParticle( "S5_Pr_BlessingKrishna_Effect" , lpChar );
		AssaParticle_CharAura( "S5_Pr_BlessingKrishna" , lpChar , SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Time>()[point-1] , SKILL_BLESSING_KRISHNA );
		break;

	case SKILL_PLAY_SILRAPHIM:
		if ( !lpTarget ) break;
		StartEffect( lpTarget->pX, lpTarget->pY+0x1400, lpTarget->pZ, "SkillSilraphim1.ini" );
		if ( local ) SendSpellArea( lpTarget , SkillLevels<SKILL_SILRAPHIM, SkillColumn::Range>()[point-1] , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_SPARK3 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_VIS_TENUS:
		if ( !lpTarget ) break;
		StartEffect( lpTarget->pX, lpTarget->pY, lpTarget->pZ, "SkillVisTenus1.ini" );
		// Every client shrinks the monster to half its size (150/256 from the default) until it ends or dies.
		if ( !lpTarget->dwVisTenusTime ) {
			lpTarget->VisTenusScale = lpTarget->smCharInfo.wPlayClass[1];
			lpTarget->smCharInfo.wPlayClass[1] = lpTarget->VisTenusScale ? lpTarget->VisTenusScale/2 : 150;
		}
		lpTarget->dwVisTenusTime = dwPlayTime+SkillLevels<SKILL_VIS_TENUS, SkillColumn::Time>()[point-1]*1000;
		if ( local ) SendHit( lpTarget );
		break;

	case SKILL_PLAY_PRIMA_IGNIS:
		AssaParticle_PrimaIgnis( lpChar );
		if ( local && lpTarget ) SendSpellHit( lpTarget , lpChar->AttackSkil );
		SkillPlaySound( (rand()%2) ? SKILL_SOUND_SKILL_FLAME_WAVE1 : SKILL_SOUND_SKILL_FLAME_WAVE2 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;

	case SKILL_PLAY_THIRD_ANIMA: {
		// Every client draws the aura on the player who takes it.
		smCHAR *lpHolder = lpTarget && lpTarget->smCharInfo.State==smCHAR_STATE_USER ? lpTarget : lpChar;
		if ( !sinHasEffect( lpHolder , SKILL_THIRD_ANIMA ) ) sinEffect_ThirdAnima( lpHolder , SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_AGONY , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;
	}

	case SKILL_PLAY_CIRCLE_TRAP:
		if ( lpChar->MotionEvent!=1 || !lpTarget || !WeaponTip( lpChar , tip ) ) break;
		SkillPlaySound( SKILL_SOUND_PERFECT_AIM , lpChar->pX,lpChar->pY,lpChar->pZ );
		AssaParticle_ParticleShot( lpChar , lpTarget , "Skill5ArcherCircleTrap1" , "Skill5ArcherCircleTrapHit" , 0 , 0 );
		StartEffect( lpTarget->pX, lpTarget->pY+0xC00, lpTarget->pZ, "CircleTrap.ini" );
		if ( local ) SendArea( lpTarget , SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Range>()[point-1] , lpChar->AttackSkil );
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		break;
	}
	return TRUE;
}

void TierFivePartyMember( smCHAR *lpChar , int play , int point )
{
	if ( point<1 || point>10 ) return;
	if ( play==SKILL_PLAY_HOLY_BENEDIC ) {
		if ( lpChar==lpCurPlayer ) TierFiveBuffGranted( play , point );
		else HolyBenedicOn( lpChar , point );
		return;
	}
	if ( play!=SKILL_PLAY_POWER_ENHANCEMENT ) return;
	const int seconds = SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Time>()[point-1];
	PowerEnhancementAura( lpChar , seconds );
	if ( lpChar!=lpCurPlayer || cSkill.SearchContiueSkillIndex( SKILL_POWER_ENHANCEMENT ) ) return;

	GrantContinueSkill( SKILL_POWER_ENHANCEMENT , seconds , point , PartyBuffFlag );
	cInvenTory.SetItemToChar();
}

int TierFiveMotionSpeedPercent( DWORD weaponCode )
{
	return TierFiveSpeedWeapon( weaponCode ) ? ContinueSkillValue( SKILL_HYPER_SONIC , SkillLevels<SKILL_HYPER_SONIC, SkillColumn::Speed>().data() ) : 0;
}

void TierFiveBuffGranted( int play , int point )
{
	if ( point<1 || point>10 ) return;
	DWORD code = SKILL_HOLY_BENEDIC;
	const int *time = SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>().data();
	if ( play==SKILL_PLAY_TALARIA ) { code = SKILL_TALARIA; time = SkillLevels<SKILL_TALARIA, SkillColumn::Time>().data(); }
	if ( play==SKILL_PLAY_THIRD_ANIMA ) { code = SKILL_THIRD_ANIMA; time = SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>().data(); }
	if ( cSkill.SearchContiueSkillIndex( code ) ) return;
	if ( code==SKILL_THIRD_ANIMA ) {
		// A Magician's own Spirit Elemental ends, as when it casts Third Anima.
		sSKILL skill = {};
		skill.CODE = code;
		SwitchSkill( &skill );
	}
	GrantContinueSkill( code , time[point-1] , point );
	cInvenTory.SetItemToChar();
	if ( code==SKILL_HOLY_BENEDIC ) HolyBenedicOn( lpCurPlayer , point );
}
