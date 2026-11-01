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
#include "game/skills/tempskron/martialartist/MartialArtistSkills.h"

#include "game/skills/shared/ClassSkillTable.h"

using namespace ClassSkillTable;

namespace
{
enum class Cast
{
	Strike,			// one hit on the target per action event
	ElbowRush,		// a box in front of the caster
	TigerCannon,	// a beam to the target, then the hit
	WarCry,			// a weakening shout around the target
	LeapSmash,		// a sure hit as it leaps, then the hit on landing
	LineBreak,		// a hit per action event; the second also strikes around the target
	SelfBuff,
	PartyBuff,
};

struct MartialSkill
{
	DWORD		Code;
	int			Play;
	Cast		Kind;
	int			ActionEvents;			// bit n: the action runs on motion event n+1
	const char	*Begin;					// at the caster when the cast starts
	const char	*Event[4];				// per action event: at the target, or at the caster for buffs
	DWORD		Sound;
	int			SoundEvents;			// the events that play the sound
	const int	*Accuracy;				// attack rating bonus (%) of the hit
};

constexpr MartialSkill martialSkills[] = {
	{ SKILL_LOW_KICK , SKILL_PLAY_LOW_KICK , Cast::Strike , Event1 , nullptr ,
		{ "Skill1_MartialArtist_LowKick" } , SKILL_SOUND_SKILL_LOW_KICK , Event1 , nullptr },
	{ SKILL_DOUBLE_BACKSPIN_BLOW , SKILL_PLAY_DOUBLE_BACKSPIN_BLOW , Cast::Strike , Events12 , nullptr ,
		{ "Skill1_MartialArtist_D_Backspin_Blow" , "Skill1_MartialArtist_D_Backspin_Blow" } , SKILL_SOUND_SKILL_DOUBLE_BACKSPIN_BLOW , Events12 , nullptr },
	{ SKILL_HYPER_PUNCH , SKILL_PLAY_HYPER_PUNCH , Cast::Strike , Event1 , nullptr ,
		{ "Skill1_MartialArtist_HyperStraight" } , SKILL_SOUND_SKILL_HYPER_PUNCH , Event1 , SkillLevels<SKILL_HYPER_PUNCH, SkillColumn::Accuracy>().data() },
	{ SKILL_RAGE , SKILL_PLAY_RAGE , Cast::SelfBuff , Event1 , "Skill2_MartialArtist_RageUp_Start" ,
		{ "Skill2_MartialArtist_RageUp_End" } , SKILL_SOUND_SKILL_RAGE , Event1 , nullptr },
	{ SKILL_TWISTER_KICK , SKILL_PLAY_TWISTER_KICK , Cast::Strike , Event1 , nullptr ,
		{ "Skill2_MartialArtist_Patriot_Hit" } , SKILL_SOUND_SKILL_TWISTER_KICK , Event1 , nullptr },
	{ SKILL_ELBOW_RUSH , SKILL_PLAY_ELBOW_RUSH , Cast::ElbowRush , Event1 , nullptr ,
		{} , SKILL_SOUND_SKILL_ELBOW_RUSH , Event1 , nullptr },
	{ SKILL_DEEP_BREATH , SKILL_PLAY_DEEP_BREATH , Cast::SelfBuff , Event1 , "Skill3_MartialArtist_I_Bulk_Up_Start" ,
		{} , SKILL_SOUND_SKILL_DEEP_BREATH , Event1 , nullptr },
	{ SKILL_TIGER_CANNON , SKILL_PLAY_TIGER_CANNON , Cast::TigerCannon , Event1 , "Skill3_MartialArtist_TigerCannon_Start" ,
		{} , SKILL_SOUND_SKILL_TIGER_CANNON , Event1 , nullptr },
	{ SKILL_WAR_CRY , SKILL_PLAY_WAR_CRY , Cast::WarCry , Event1 , "Skill3_MartialArtist_WarCry_Start" ,
		{ "Skill3_MartialArtist_WarCry_Hit" } , SKILL_SOUND_SKILL_WAR_CRY , Event1 , nullptr },
	{ SKILL_LEAP_SMASH , SKILL_PLAY_LEAP_SMASH , Cast::LeapSmash , Event1 , nullptr ,
		{ "Skill3_MartialArtist_Jumping_HeelKick2" } , SKILL_SOUND_SKILL_LEAP_SMASH , Event1 , nullptr },
	{ SKILL_BARRAGE , SKILL_PLAY_BARRAGE , Cast::Strike , Events1234 , nullptr ,
		{ "Skill4_MartialArtist_Combination_Jab" , "Skill4_MartialArtist_Combination_Jab" ,
		  "Skill4_MartialArtist_Combination_Uppercut" , "Skill4_MartialArtist_Combination_Straight" } ,
		SKILL_SOUND_SKILL_BARRAGE , Event1 , nullptr },
	{ SKILL_NERVES_OF_STEEL , SKILL_PLAY_NERVES_OF_STEEL , Cast::SelfBuff , 0 , nullptr ,
		{} , SKILL_SOUND_SKILL_NERVES_OF_STEEL , 0 , nullptr },
	{ SKILL_SHOULDER_CHARGE , SKILL_PLAY_SHOULDER_CHARGE , Cast::Strike , Events12 , nullptr ,
		{ "Skill4_MartialArtist_BodyCheckHit1" , "Skill4_MartialArtist_BodyCheckHit2" } , SKILL_SOUND_SKILL_SHOULDER_CHARGE , Event1 , nullptr },
	{ SKILL_TYPHOON_KICK , SKILL_PLAY_TYPHOON_KICK , Cast::Strike , Events123 , nullptr ,
		{ "Skill4_MartialArtist_TyphoonHit1" , "Skill4_MartialArtist_TyphoonHit2" , "Skill4_MartialArtist_TyphoonHit2" } ,
		SKILL_SOUND_SKILL_TYPHOON_KICK , Event1 , SkillLevels<SKILL_TYPHOON_KICK, SkillColumn::Accuracy>().data() },
	{ SKILL_HUNTING_HAWK , SKILL_PLAY_HUNTING_HAWK , Cast::Strike , Events123 , nullptr ,
		{ "Skill5_MartialArtist_HuntingHawkHit1" , "Skill5_MartialArtist_HuntingHawkHit2" , "Skill5_MartialArtist_HuntingHawkHit3" } ,
		SKILL_SOUND_SKILL_HUNTING_HAWK , Event1 , nullptr },
	{ SKILL_LINE_BREAK , SKILL_PLAY_LINE_BREAK , Cast::LineBreak , Events12 , nullptr ,
		{ "Skill5_MartialArtist_LineBreakingHit1" , "Skill5_MartialArtist_LineBreakingHit2" } , SKILL_SOUND_SKILL_LINE_BREAK , Event1 , nullptr },
	{ SKILL_HARD_TRAINING , SKILL_PLAY_HARD_TRAINING , Cast::PartyBuff , Event1 , "Skill5_MartialArtist_HardTrainingStart" ,
		{} , SKILL_SOUND_SKILL_HARD_TRAINING , Event1 , nullptr },
};

// Kept auras: Rage, Deep Breath, Nerves of Steel and Hard Training on players, War Cry on monsters.
constexpr struct { int Play; DWORD Code; const char *Aura; } martialAuras[] = {
	{ SKILL_PLAY_RAGE , SKILL_RAGE , "Skill2_MartialArtist_RageUp_Keep" },
	{ SKILL_PLAY_DEEP_BREATH , SKILL_DEEP_BREATH , "Skill3_MartialArtist_I_Bulk_Up_Keep" },
	{ SKILL_PLAY_NERVES_OF_STEEL , SKILL_NERVES_OF_STEEL , "Skill4_MartialArtist_Steelers" },
	{ SKILL_PLAY_WAR_CRY , SKILL_WAR_CRY , "Skill3_MartialArtist_WarCry_Keep" },
	{ SKILL_PLAY_HARD_TRAINING , SKILL_HARD_TRAINING , "Skill5_MartialArtist_HardTrainingKeep" },
};

constexpr int TigerCannonApproach = 150;
constexpr int LeapSmashSlowdown = 20;		// % slower than the weapon's attack motion (Leap Smash, Hunting Hawk)
// Elbow Rush's box in the caster's frame: x across, z ahead.
constexpr RECT ElbowRushBox = { -50 , 0 , 50 , 120 };

const char *AuraOf( int play )
{
	for ( const auto &aura : martialAuras )
		if ( aura.Play==play ) return aura.Aura;
	return nullptr;
}

bool TargetsEnemy( Cast kind )
{
	return kind!=Cast::SelfBuff && kind!=Cast::PartyBuff;
}

int BuffTime( int play , int point )
{
	switch( play ) {
		case SKILL_PLAY_RAGE:				return SkillLevels<SKILL_RAGE, SkillColumn::Time>()[point-1];
		case SKILL_PLAY_DEEP_BREATH:		return SkillLevels<SKILL_DEEP_BREATH, SkillColumn::Time>()[point-1];
		case SKILL_PLAY_NERVES_OF_STEEL:	return SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Time>()[point-1];
		case SKILL_PLAY_HARD_TRAINING:		return SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Time>()[point-1];
	}
	return 0;
}

int SendHit( smCHAR *lpTarget , int useAccuracy )
{
	const int damage = dm_SendTransDamage( lpTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , useAccuracy );
	if ( !damage )
		lpCurPlayer->AttackCritcal = -1;
	else {
		DamageExp( lpTarget , damage );
		lpCurPlayer->AttackCritcal = 0;
	}
	return damage;
}

// Hyper Punch and Typhoon Kick roll their hit with a raised attack rating.
int SendAccurateHit( smCHAR *lpTarget , int percent )
{
	const int rating = lpCurPlayer->smCharInfo.Attack_Rating;
	lpCurPlayer->smCharInfo.Attack_Rating += (rating*percent)/100;
	const int damage = SendHit( lpTarget , TRUE );
	lpCurPlayer->smCharInfo.Attack_Rating = rating;
	return damage;
}

void StartSkillMotion( const MartialSkill &skill , sSKILL *lpSkill , smCHAR *lpTarget )
{
	lpCurPlayer->AttackSkil = skill.Play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , skill.Kind==Cast::WarCry ? 0 : lpTarget , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	if ( skill.Kind==Cast::LeapSmash || skill.Play==SKILL_PLAY_HUNTING_HAWK ) {
		const int speed = GetAttackSpeedFrame( lpCurPlayer->smCharInfo.Attack_Speed );
		lpCurPlayer->MotionLoopSpeed = speed-(speed*LeapSmashSlowdown)/100;
	}
	else
		lpCurPlayer->MotionLoopSpeed = CastMotionSpeed;
	lpCurPlayer->MotionLoop = 1;
}

int UseBuffSkill( sSKILL *lpSkill , const int *time )
{
	lpSkill->UseTime = time[lpSkill->Point-1];
	sinContinueSkillSet( lpSkill );
	sinUseManaStamina( lpSkill );
	cInvenTory.SetItemToChar();
	return TRUE;
}
}

int F_Low_Kick()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Strength_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Double_Backspin_Blow()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Hyper_Punch()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Rage()
{
	return UseBuffSkill( pUseSkill , SkillLevels<SKILL_RAGE, SkillColumn::Time>().data() );
}

int F_Twister_Kick()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Elbow_Rush()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Stamina_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Deep_Breath()
{
	return UseBuffSkill( pUseSkill , SkillLevels<SKILL_DEEP_BREATH, SkillColumn::Time>().data() );
}

int F_Tiger_Cannon()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_War_Cry()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Leap_Smash()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Barrage()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Nerves_Of_Steel()
{
	return UseBuffSkill( pUseSkill , SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Time>().data() );
}

int F_Shoulder_Charge()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Typhoon_Kick()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Defense_Mastery()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Hunting_Hawk()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Line_Break()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Hard_Training()
{
	return UseBuffSkill( pUseSkill , SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Time>().data() );
}

int IsMartialArtistSkill( DWORD code )
{
	return FindByCode( martialSkills , code )!=nullptr;
}

int IsMartialArtistPlay( int play )
{
	return FindByPlay( martialSkills , play )!=nullptr;
}

int OpenPlayMartialArtistSkill( sSKILL *lpSkill )
{
	const MartialSkill *skill = FindByCode( martialSkills , lpSkill->CODE );
	if ( !skill || TargetsEnemy( skill->Kind ) || !lpSkill->Point ) return FALSE;
	// A running buff is not cast again.
	if ( lpCurPlayer->MotionInfo->State>=0x100 || cSkill.SearchContiueSkill( skill->Code ) ) return FALSE;
	if ( lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	StartSkillMotion( *skill , lpSkill , 0 );
	// The server keeps Nerves of Steel's absorption; Rage and Deep Breath act on the client's stats.
	if ( skill->Play==SKILL_PLAY_NERVES_OF_STEEL )
		SendProcessSKillToServer( SKILL_PLAY_NERVES_OF_STEEL , lpSkill->Point , 0, 0 );
	return TRUE;
}

int PlayMartialArtistSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const MartialSkill *skill = FindByCode( martialSkills , lpSkill->CODE );
	if ( !skill || !TargetsEnemy( skill->Kind ) ) return TRUE;

	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	RetryPlayAttack( lpChar );
	if ( skill->Play==SKILL_PLAY_TWISTER_KICK )
		AssaParticle_CharParticle( "Skill2_MartialArtist_Patriot_Start" , lpCurPlayer );
	if ( skill->Kind==Cast::LeapSmash )
		AssaParticle_CharParticle( "Skill3_MartialArtist_Jumping_HeelKick1" , lpChar );
	StartSkillMotion( *skill , lpSkill , lpChar );
	// Leap Smash's leap lands its first hit at once and never misses.
	if ( skill->Kind==Cast::LeapSmash )
		SendHit( lpChar , FALSE );
	return TRUE;
}

int MartialArtistSkillRange( sSKILL *lpSkill )
{
	return lpSkill->CODE==SKILL_TIGER_CANNON && lpSkill->Point>=1 && lpSkill->Point<=10 ? TigerCannonApproach*fONE : 0;
}

void BeginMartialArtistSkill( smCHAR *lpChar , int skillCode )
{
	const MartialSkill *skill = FindByPlay( martialSkills , skillCode&0xFF );
	if ( !skill ) return;
	const int point = (skillCode>>8)&0xF;

	if ( skill->Begin ) AssaParticle_CharParticle( skill->Begin , lpChar );
	if ( skill->Kind==Cast::ElbowRush ) sinSkillEffect_ElbowRush_Start( lpChar );
	if ( skill->Play==SKILL_PLAY_NERVES_OF_STEEL && point>=1 && point<=10 ) {
		SkillPlaySound( skill->Sound , lpChar->pX,lpChar->pY,lpChar->pZ );
		AssaParticle_CharAura( AuraOf( skill->Play ) , lpChar , SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Time>()[point-1] , skill->Code );
	}
}

int EventMartialArtistSkill( smCHAR *lpChar )
{
	const MartialSkill *skill = FindByPlay( martialSkills , lpChar->AttackSkil&0xFF );
	const int point = (lpChar->AttackSkil>>8)&0xF;
	if ( !skill || point<1 || point>10 ) return TRUE;
	if ( !ActsOnEvent( skill->ActionEvents , lpChar->MotionEvent ) ) return TRUE;

	const bool local = lpChar==lpCurPlayer;
	const int event = lpChar->MotionEvent-1;
	smCHAR *lpTarget = lpChar->chrAttackTarget;
	if ( TargetsEnemy( skill->Kind ) && !lpTarget ) return TRUE;

	const smCHAR *lpSound = TargetsEnemy( skill->Kind ) ? lpTarget : lpChar;
	if ( ActsOnEvent( skill->SoundEvents , lpChar->MotionEvent ) )
		SkillPlaySound( skill->Sound , lpSound->pX,lpSound->pY,lpSound->pZ );

	switch( skill->Kind ) {
	case Cast::Strike:
	case Cast::LeapSmash:
		AssaParticle_CharParticle( skill->Event[event] , lpTarget );
		if ( !local ) break;
		if ( skill->Accuracy ) SendAccurateHit( lpTarget , skill->Accuracy[point-1] );
		else SendHit( lpTarget , TRUE );
		break;

	case Cast::ElbowRush:
		sinSkillEffect_ElbowRush_Attack( lpChar );
		if ( !local ) break;
		{
			RECT box = ElbowRushBox;
			dm_SelectRangeBox( lpChar , &box , TRUE );
			dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		break;

	case Cast::TigerCannon:
		AssaParticle_TigerCannon( lpChar , lpTarget );
		if ( local ) SendHit( lpTarget , TRUE );
		break;

	case Cast::WarCry:
		AssaParticle_CharParticle( skill->Event[0] , lpTarget );
		if ( !local ) break;
		dm_SelectRange( lpTarget->pX, lpTarget->pY, lpTarget->pZ, SkillLevels<SKILL_WAR_CRY, SkillColumn::Range>()[point-1] , FALSE );
		dm_SendRangeDamage( lpTarget->pX, lpTarget->pY, lpTarget->pZ, lpTarget ,0, 0, 0, 0, lpChar->AttackSkil );
		break;

	case Cast::LineBreak:
		AssaParticle_CharParticle( skill->Event[event] , lpTarget );
		if ( !local ) break;
		SendHit( lpTarget , TRUE );
		if ( lpChar->MotionEvent==2 ) {
			dm_SelectRange( lpTarget->pX, lpTarget->pY, lpTarget->pZ, SkillLevels<SKILL_LINE_BREAK, SkillColumn::Range>()[point-1] , TRUE , SkillLevels<SKILL_LINE_BREAK, SkillColumn::MaxHits>()[point-1] );
			dm_SendRangeDamage( lpTarget->pX, lpTarget->pY, lpTarget->pZ, 0 ,0, 0, 0, 0, lpChar->AttackSkil );
		}
		break;

	case Cast::SelfBuff:
		if ( skill->Event[0] ) AssaParticle_CharParticle( skill->Event[0] , lpChar );
		if ( local ) AssaParticle_CharAura( AuraOf( skill->Play ) , lpChar , BuffTime( skill->Play , point ) , skill->Code );
		break;

	case Cast::PartyBuff:
		if ( !local ) break;
		AssaParticle_CharAura( AuraOf( skill->Play ) , lpChar , BuffTime( skill->Play , point ) , skill->Code );
		SendPartySkillToServer( skill->Play , point , SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Range>()[point-1] , 0 , 0 , 0 , 0 );
		break;
	}
	return TRUE;
}

int MartialArtistMotionSpeedPercent( DWORD weaponCode )
{
	return (weaponCode&sinITEM_MASK2)==sinWV1 ? ContinueSkillValue( SKILL_RAGE , SkillLevels<SKILL_RAGE, SkillColumn::Speed>().data() ) : 0;
}

int KeepMartialArtistSkill( smCHAR *lpChar , DWORD play , int remainingMs )
{
	for ( const auto &aura : martialAuras ) {
		if ( static_cast<DWORD>( aura.Play )!=play || remainingMs<=0 ) continue;
		AssaParticle_CharAura( aura.Aura , lpChar , KeptAuraSeconds , aura.Code );
		return TRUE;
	}
	return FALSE;
}

void MartialArtistPartyMember( smCHAR *lpChar , int point )
{
	if ( point<1 || point>10 ) return;
	const int seconds = SkillLevels<SKILL_HARD_TRAINING, SkillColumn::Time>()[point-1];
	if ( lpChar!=lpCurPlayer ) {
		AssaParticle_CharAura( AuraOf( SKILL_PLAY_HARD_TRAINING ) , lpChar , seconds , SKILL_HARD_TRAINING );
		return;
	}
	// A running Hard Training is kept, not refreshed.
	if ( cSkill.SearchContiueSkillIndex( SKILL_HARD_TRAINING ) ) return;
	AssaParticle_CharAura( AuraOf( SKILL_PLAY_HARD_TRAINING ) , lpChar , seconds , SKILL_HARD_TRAINING );

	GrantContinueSkill( SKILL_HARD_TRAINING , seconds , point );
	cInvenTory.SetItemToChar();
}

int HardTrainingStat( int value , const int *percent )
{
	const int bonus = ContinueSkillValue( SKILL_HARD_TRAINING , percent );
	return bonus ? (int)( value*(1.0f+bonus/100.0f) ) : value;
}
