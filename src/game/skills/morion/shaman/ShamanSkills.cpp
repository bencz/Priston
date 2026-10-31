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
#include "game/combat/damage.h"
#include "presentation/effects/controllers/HoNewEffectFunction.h"
#include "game/skills/morion/shaman/ShamanSkills.h"


#include "game/skills/shared/ClassSkillTable.h"

using namespace ClassSkillTable;

namespace
{
enum class Cast
{
	Bolt,			// homing projectiles; one hit per action event
	Strike,			// one hit on the target per action event
	TargetArea,		// an area around the target per action event
	CasterArea,		// an area around the caster
	SelfBuff,
	PartyBuff,
	Summon,
};

struct ShamanSkill
{
	DWORD		Code;
	int			Play;
	Cast		Kind;
	int			ActionEvents;	// bit n: the action runs on motion event n+1
	const int	*Approach;		// cast distance by point; nullptr: SpellApproach
	const int	*Area;			// area radius by point
	const char	*Begin;			// at the caster when the cast starts
	const char	*Event;			// on the action events: projectile, at the target, or at the caster
	const char	*Hit;			// where a projectile lands; otherwise at the caster with the event
	DWORD		BeginSound;		// at the caster
	DWORD		EventSound;		// at the target for targeted spells, else at the caster
	bool		Weapon;			// the packets carry the weapon damage
};

constexpr ShamanSkill shamanSkills[] = {
	{ SKILL_DARK_BOLT , SKILL_PLAY_DARK_BOLT , Cast::Bolt , Event1 , Dark_Bolt_Range , nullptr ,
		nullptr , "DarkBolt" , "DarkBoltHit" , SKILL_SOUND_SKILL_DARK_BOLT1 , SKILL_SOUND_SKILL_DARK_BOLT2 , true },
	{ SKILL_DARK_WAVE , SKILL_PLAY_DARK_WAVE , Cast::TargetArea , Events12 , Dark_Wave_Range , Dark_Wave_Area ,
		nullptr , "DarkWave1" , "DarkWaveHit" , SKILL_SOUND_SKILL_DARK_WAVE1 , SKILL_SOUND_SKILL_DARK_WAVE2 , true },
	{ SKILL_CURSE_LAZY , SKILL_PLAY_CURSE_LAZY , Cast::CasterArea , Event1 , nullptr , Curse_Lazy_Area ,
		"CurseLazy1" , nullptr , nullptr , SKILL_SOUND_SKILL_CURSE_LAZY1 , SKILL_SOUND_SKILL_CURSE_LAZY2 , false },
	{ SKILL_SPIRITUAL_FLARE , SKILL_PLAY_SPIRITUAL_FLARE , Cast::TargetArea , Event1 , Spiritual_Flare_Range , Spiritual_Flare_Area ,
		nullptr , "SpiritualFlare" , nullptr , SKILL_SOUND_SKILL_SPIRITUAL_FLARE1 , SKILL_SOUND_SKILL_SPIRITUAL_FLARE2 , true },
	{ SKILL_SOUL_MANACLE , SKILL_PLAY_SOUL_MANACLE , Cast::Strike , Event1 , nullptr , nullptr ,
		nullptr , "SoulManacle" , nullptr , SKILL_SOUND_SKILL_SOUL_MANACLE1 , SKILL_SOUND_SKILL_SOUL_MANACLE2 , false },
	{ SKILL_CHASING_HUNT , SKILL_PLAY_CHASING_HUNT , Cast::CasterArea , Event1 , nullptr , Chasing_Hunt_Range ,
		nullptr , "ChasingHunt" , nullptr , SKILL_SOUND_SKILL_CHASING_HUNT1 , SKILL_SOUND_SKILL_CHASING_HUNT2 , false },
	{ SKILL_ADVENT_MIGAL , SKILL_PLAY_ADVENT_MIGAL , Cast::PartyBuff , Event1 , nullptr , nullptr ,
		nullptr , "MigalMember" , nullptr , SKILL_SOUND_SKILL_ADVENT_MIGAL1 , SKILL_SOUND_SKILL_ADVENT_MIGAL2 , false },
	{ SKILL_RAIN_MAKER , SKILL_PLAY_RAIN_MAKER , Cast::SelfBuff , Event1 , nullptr , nullptr ,
		"RainMaker1" , "RainMaker2" , nullptr , SKILL_SOUND_SKILL_RAIN_MAKER1 , SKILL_SOUND_SKILL_RAIN_MAKER2 , false },
	{ SKILL_LAND_OF_GHOST , SKILL_PLAY_LAND_OF_GHOST , Cast::CasterArea , Event1 , nullptr , Land_Of_Ghost_Area ,
		"LandOfGhost1" , "LandOfGhost2" , nullptr , SKILL_SOUND_SKILL_LAND_OF_GHOST1 , SKILL_SOUND_SKILL_LAND_OF_GHOST2 , true },
	{ SKILL_HAUNT , SKILL_PLAY_HAUNT , Cast::Strike , Event1 , nullptr , nullptr ,
		nullptr , "Haunt1" , "Haunt2" , SKILL_SOUND_SKILL_HAUNT1 , SKILL_SOUND_SKILL_HAUNT2 , false },
	{ SKILL_SCRATCH , SKILL_PLAY_SCRATCH , Cast::Strike , Events12 , nullptr , nullptr ,
		"ScratchAura" , "Scratch1" , nullptr , SKILL_SOUND_SKILL_SCRATCH1 , SKILL_SOUND_SKILL_SCRATCH2 , true },
	{ SKILL_RECALL_BLOODYKNIGHT , SKILL_PLAY_RECALL_BLOODYKNIGHT , Cast::Summon , Event1 , nullptr , nullptr ,
		"RecallBloodyKnight" , nullptr , nullptr , SKILL_SOUND_SKILL_RECALL_BLOODYKNIGHT1 , SKILL_SOUND_SKILL_RECALL_BLOODYKNIGHT2 , false },
	{ SKILL_JUDGEMENT , SKILL_PLAY_JUDGEMENT , Cast::Strike , Event1 , Judgement_Range , nullptr ,
		nullptr , "JudgementHit" , "JudgementStart" , SKILL_SOUND_SKILL_JUDGEMENT1 , SKILL_SOUND_SKILL_JUDGEMENT2 , true },
	{ SKILL_ADVENT_MIDRANDA , SKILL_PLAY_ADVENT_MIDRANDA , Cast::PartyBuff , Event1 , nullptr , nullptr ,
		nullptr , "MidrandaMember" , nullptr , SKILL_SOUND_SKILL_ADVENT_MIDRANDA1 , SKILL_SOUND_SKILL_ADVENT_MIDRANDA2 , false },
	{ SKILL_MOURNING_OF_PRAY , SKILL_PLAY_MOURNING_OF_PRAY , Cast::CasterArea , Event1 , nullptr , Mourning_Of_Pray_Area ,
		"MourningOfPreyStart" , "MourningOfPreyHit" , nullptr , SKILL_SOUND_SKILL_MOURNING_OF_PRAY1 , SKILL_SOUND_SKILL_MOURNING_OF_PRAY2 , true },
	{ SKILL_CREED , SKILL_PLAY_CREED , Cast::SelfBuff , Event1 , nullptr , nullptr ,
		"CreedStart" , "CreedKeep" , nullptr , SKILL_SOUND_SKILL_CREED , 0 , false },
	// The original clients select Press Of Deity's targets within Mourning Of Pray's radius.
	{ SKILL_PRESS_OF_DEITY , SKILL_PLAY_PRESS_OF_DEITY , Cast::TargetArea , Event1 , nullptr , Mourning_Of_Pray_Area ,
		nullptr , nullptr , nullptr , SKILL_SOUND_SKILL_PRESS_OF_DEITY , 0 , true },
	{ SKILL_GHOSTLY_NAIL , SKILL_PLAY_GHOSTLY_NAIL , Cast::Strike , Event1 , nullptr , nullptr ,
		"GhostyNail1" , "GhostyNail2" , nullptr , SKILL_SOUND_SKILL_GHOSTLY_NAIL1 , SKILL_SOUND_SKILL_GHOSTLY_NAIL2 , true },
};

// Cast distance of the single-target curses without a range table.
constexpr int SpellApproach = 150;
constexpr int PartyBuffRange = 400;
// sinEffect_StartMagic's Shaman circle.
constexpr int ShamanMagicCircle = 10;

bool TargetsEnemy( Cast kind )
{
	return kind==Cast::Bolt || kind==Cast::Strike || kind==Cast::TargetArea;
}

void WeaponDamage( const ShamanSkill &skill , int damage[2] )
{
	damage[0] = damage[1] = 0;
	if ( !skill.Weapon || !sInven[0].ItemIndex ) return;
	const sITEMINFO &weapon = cInvenTory.InvenItem[sInven[0].ItemIndex-1].sItemInfo;
	damage[0] = weapon.Damage[0];
	damage[1] = weapon.Damage[1];
}

int BuffTime( int play , int point )
{
	return play==SKILL_PLAY_CREED ? Creed_Time[point-1] : Rain_Maker_Time[point-1];
}

int CompanionTime( int play , int point )
{
	return play==SKILL_PLAY_ADVENT_MIGAL ? Advent_Migal_Time[point-1] : Advent_Midranda_Time[point-1];
}

bool CompanionActive()
{
	return cSkill.SearchContiueSkillIndex( SKILL_ADVENT_MIGAL ) || cSkill.SearchContiueSkillIndex( SKILL_ADVENT_MIDRANDA );
}

void SendArea( smCHAR *lpCenter , smCHAR *lpMain , int radius , const int weapon[2] , DWORD skillCode )
{
	dm_SelectRange( lpCenter->pX, lpCenter->pY, lpCenter->pZ, radius , FALSE );
	dm_SendRangeDamage( lpCenter->pX, lpCenter->pY, lpCenter->pZ, lpMain , weapon[0], weapon[1], 0, 0, skillCode );
}

// Curse Lazy's mark on the monsters it reached, for every client watching the cast.
void MarkCursedMonsters( smCHAR *lpCaster , int radius , int seconds )
{
	for ( int cnt=0 ; cnt<OTHER_PLAYER_MAX ; cnt++ ) {
		smCHAR &monster = chrOtherPlayer[cnt];
		if ( !monster.Flag || monster.smCharInfo.State!=smCHAR_STATE_ENEMY || monster.smCharInfo.Life[0]<=0 ) continue;
		const int dx = (monster.pX-lpCaster->pX)>>FLOATNS, dz = (monster.pZ-lpCaster->pZ)>>FLOATNS;
		if ( dx*dx+dz*dz<radius*radius )
			AssaParticle_CharAura( "CurseLazy2" , &monster , seconds , SKILL_CURSE_LAZY );
	}
}
}

int F_Dark_Bolt()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Dark_Wave()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Curse_Lazy()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Inner_Peace()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Spiritual_Flare()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Soul_Manacle()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Chasing_Hunt()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Advent_Migal()
{
	pUseSkill->UseTime = Advent_Migal_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Creed()
{
	pUseSkill->UseTime = Creed_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Press_Of_Deity()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Ghostly_Nail()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_High_Regeneration()
{
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Rain_Maker()
{
	pUseSkill->UseTime = Rain_Maker_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Land_Of_Ghost()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Haunt()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Scratch()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Recall_BloodyKnight()
{
	pUseSkill->UseTime = SUMMON_SKILL_TIME;
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	ResetSummonMode( SKILL_RECALL_BLOODYKNIGHT );
	return TRUE;
}

int F_Judgement()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int F_Advent_Midranda()
{
	pUseSkill->UseTime = Advent_Midranda_Time[pUseSkill->Point-1];
	sinContinueSkillSet(pUseSkill);
	sinUseManaStamina(pUseSkill);
	cInvenTory.SetItemToChar();
	return TRUE;
}

int F_Mourning_Of_Pray()
{
	sinUseManaStamina(pUseSkill);
	return TRUE;
}

int IsShamanSkill( DWORD code )
{
	return FindByCode( shamanSkills , code )!=nullptr;
}

int IsShamanPlay( int play )
{
	return FindByPlay( shamanSkills , play )!=nullptr;
}

int OpenPlayShamanSkill( sSKILL *lpSkill )
{
	const ShamanSkill *skill = FindByCode( shamanSkills , lpSkill->CODE );
	if ( !skill || TargetsEnemy( skill->Kind ) || !lpSkill->Point ) return FALSE;
	if ( skill->Play==SKILL_PLAY_MOURNING_OF_PRAY && !CompanionActive() ) return FALSE;
	if ( skill->Play==SKILL_PLAY_CREED &&
		( lpCurPlayer->MotionInfo->State>=0x100 || cSkill.SearchContiueSkill( SKILL_CREED ) ) ) return FALSE;
	if ( lpSkill->Skill_Info.FuncPointer()!=TRUE ) return FALSE;

	lpCurPlayer->AttackSkil = skill->Play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , 0 , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	lpCurPlayer->MotionLoopSpeed = CastMotionSpeed;
	lpCurPlayer->MotionLoop = 1;
	return TRUE;
}

int PlayShamanSkillAttack( sSKILL *lpSkill , smCHAR *lpChar )
{
	const ShamanSkill *skill = FindByCode( shamanSkills , lpSkill->CODE );
	if ( !skill || !TargetsEnemy( skill->Kind ) ) return TRUE;

	if ( !lpSkill->Point || lpSkill->Skill_Info.FuncPointer()!=TRUE ) {
		if ( lpSkill==sinSkill.pLeftSkill && RetryPlayAttack( lpChar ) ) return FALSE;
		return TRUE;
	}

	lpCurPlayer->AttackSkil = skill->Play | (lpSkill->Point<<8);
	lpCurPlayer->BeginSkill( lpCurPlayer->AttackSkil , 0 , lpChar , 0,0,0 );
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	lpCurPlayer->MotionLoopSpeed = CastMotionSpeed;
	lpCurPlayer->MotionLoop = 1;
	return TRUE;
}

int ShamanSkillRange( sSKILL *lpSkill )
{
	const ShamanSkill *skill = FindByCode( shamanSkills , lpSkill->CODE );
	if ( !skill || !TargetsEnemy( skill->Kind ) || lpSkill->Point<1 || lpSkill->Point>10 ) return 0;
	return ( skill->Approach ? skill->Approach[lpSkill->Point-1] : SpellApproach )*fONE;
}

void BeginShamanSkill( smCHAR *lpChar , int skillCode )
{
	const ShamanSkill *skill = FindByPlay( shamanSkills , skillCode&0xFF );
	if ( !skill ) return;

	POINT3D pos = { lpChar->pX , lpChar->pY , lpChar->pZ };
	SkillPlaySound( skill->BeginSound , pos.x,pos.y,pos.z );
	if ( skill->Play!=SKILL_PLAY_PRESS_OF_DEITY ) sinEffect_StartMagic( &pos , ShamanMagicCircle );
	AssaParticle_CharParticle( skill->Begin , lpChar );
}

int EventShamanSkill( smCHAR *lpChar )
{
	const ShamanSkill *skill = FindByPlay( shamanSkills , lpChar->AttackSkil&0xFF );
	const int point = (lpChar->AttackSkil>>8)&0xF;
	if ( !skill || point<1 || point>10 ) return TRUE;
	if ( !ActsOnEvent( skill->ActionEvents , lpChar->MotionEvent ) ) return TRUE;

	const bool local = lpChar==lpCurPlayer;
	smCHAR *lpTarget = lpChar->chrAttackTarget;
	int weapon[2];
	WeaponDamage( *skill , weapon );

	if ( TargetsEnemy( skill->Kind ) ) {
		if ( !lpTarget ) return TRUE;
		if ( skill->Play==SKILL_PLAY_PRESS_OF_DEITY )
			AssaParticle_PressOfDeity( lpTarget );
		else if ( skill->Kind==Cast::Bolt || (skill->Kind==Cast::TargetArea && skill->Hit) ) {
			// Dark Wave's two waves leave 45 degrees to either side of the target.
			const bool wave = skill->Play==SKILL_PLAY_DARK_WAVE;
			const char *flight = wave && lpChar->MotionEvent==2 ? "DarkWave2" : skill->Event;
			const int yaw = !wave ? 0 : lpChar->MotionEvent==1 ? -ANGLE_45 : ANGLE_45;
			AssaParticle_ParticleShot( lpChar , lpTarget , flight , skill->Hit , skill->EventSound , yaw );
		}
		else {
			SkillPlaySound( skill->EventSound , lpTarget->pX,lpTarget->pY,lpTarget->pZ );
			const char *onTarget = skill->Play==SKILL_PLAY_SCRATCH && lpChar->MotionEvent==2 ? "Scratch2" : skill->Event;
			AssaParticle_CharParticle( onTarget , lpTarget );
			if ( skill->Play==SKILL_PLAY_JUDGEMENT ) {
				// Judgement's beam starts at the casting hand.
				GetMoveLocation( 0 , 24*fONE , 24*fONE , 0 , lpChar->Angle.y , 0 );
				POINT3D hand = { lpChar->pX+GeoResult_X , lpChar->pY+GeoResult_Y , lpChar->pZ+GeoResult_Z };
				g_NewParticleMgr.StartOneShot( const_cast<char *>(skill->Hit) , hand );
			}
			else
				AssaParticle_CharParticle( skill->Hit , lpChar );
		}
		if ( !local ) return TRUE;

		if ( skill->Kind==Cast::TargetArea )
			SendArea( lpTarget , lpTarget , skill->Area[point-1] , weapon , lpChar->AttackSkil );
		else {
			const int damage = dm_SendTransDamage( lpTarget , weapon[0],weapon[1] , 0, 0, lpChar->AttackSkil , FALSE );
			if ( damage ) DamageExp( lpTarget , damage );
		}
		return TRUE;
	}

	if ( skill->Kind!=Cast::Summon || local )
		SkillPlaySound( skill->EventSound , lpChar->pX,lpChar->pY,lpChar->pZ );
	switch( skill->Kind ) {
	case Cast::CasterArea:
		AssaParticle_CharParticle( skill->Event , lpChar );
		if ( skill->Play==SKILL_PLAY_CURSE_LAZY )
			MarkCursedMonsters( lpChar , skill->Area[point-1] , Curse_Lazy_Time[point-1] );
		if ( !local ) break;
		SendArea( lpChar , 0 , skill->Area[point-1] , weapon , lpChar->AttackSkil );
		if ( skill->Play==SKILL_PLAY_MOURNING_OF_PRAY )
			SendPartySkillToServer( skill->Play , point , PartyBuffRange , weapon[0] , weapon[1] , 0 , 0 );
		break;

	case Cast::SelfBuff:
		AssaParticle_CharAura( skill->Event , lpChar , BuffTime( skill->Play , point ) , skill->Code );
		// The server keeps Rain Maker's absorption; Creed acts on the client's stats only.
		if ( local && skill->Play==SKILL_PLAY_RAIN_MAKER ) SendProcessSKillToServer( skill->Play , point , 0, 0 );
		break;

	case Cast::PartyBuff:
		SkillShamanCompanion( lpChar , (float)CompanionTime( skill->Play , point ) , skill->Code );
		if ( local ) SendPartySkillToServer( skill->Play , point , PartyBuffRange , 0 , 0 , 0 , 0 );
		break;

	case Cast::Summon:
		if ( local ) SendProcessSKillToServer( skill->Play , point , 0, 0 );
		break;

	default:
		break;
	}
	return TRUE;
}

void ShamanPartyMember( smCHAR *lpChar , int play , int point , int weaponMin , int weaponMax )
{
	const ShamanSkill *skill = FindByPlay( shamanSkills , play );
	if ( !skill || point<1 || point>10 ) return;
	const bool self = lpChar==lpCurPlayer;

	if ( play==SKILL_PLAY_MOURNING_OF_PRAY ) {
		// Members with Migal or Midranda strike around themselves with the caster's weapon.
		if ( !self || !CompanionActive() ) return;
		AssaParticle_CharParticle( skill->Event , lpChar );
		dm_SelectRange( lpChar->pX, lpChar->pY, lpChar->pZ, Mourning_Of_Pray_Area[point-1] , FALSE );
		dm_SendRangeDamage( lpChar->pX, lpChar->pY, lpChar->pZ, 0 , weaponMin, weaponMax, 0, 0, play|(point<<8) );
		return;
	}
	if ( skill->Kind!=Cast::PartyBuff ) return;

	const int seconds = CompanionTime( play , point );
	if ( !self ) {
		AssaParticle_CharAura( skill->Event , lpChar , seconds , skill->Code );
		return;
	}
	if ( CompanionActive() ) return;
	AssaParticle_CharAura( skill->Event , lpChar , seconds , skill->Code );

	GrantContinueSkill( skill->Code , seconds , point );
	cInvenTory.SetItemToChar();
}

int ShamanMotionSpeedBonus()
{
	return ContinueSkillValue( SKILL_ADVENT_MIDRANDA , Advent_Midranda_Speed );
}

int KeepShamanSkill( smCHAR *lpChar , DWORD play , int remainingMs )
{
	const ShamanSkill *skill = FindByPlay( shamanSkills , play );
	if ( !skill || remainingMs<=0 ) return FALSE;
	const int seconds = remainingMs/1000;
	if ( skill->Kind==Cast::PartyBuff ) {
		AssaParticle_CharAura( skill->Event , lpChar , KeptAuraSeconds , skill->Code );
		SkillShamanCompanion( lpChar , (float)seconds , skill->Code );
	}
	else if ( skill->Kind==Cast::SelfBuff )
		AssaParticle_CharAura( skill->Event , lpChar , KeptAuraSeconds , skill->Code );
	return TRUE;
}
