#include "platform/Types.h"
#include "game/skills/CompanionSkills.h"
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
#include "app/sinLinkHeader.h"
#include "game/combat/damage.h"
#include "game/skills/SkillSub.h"
#include "presentation/audio/effectsnd.h"

smCHAR *FindNearMonster( smCHAR *lpCurChar )
{
	int cnt;
	smCHAR *lpChar;
	int dist,x,y,z;
	int	NearDist;

	lpChar = 0;
	NearDist = 300*300;

	if ( !lpCurChar ) return NULL;

	if ( lpCurChar!=lpCurPlayer ) {
		x = (lpCurChar->pX-lpCurPlayer->pX)>>FLOATNS;
		y = (lpCurChar->pY-lpCurPlayer->pY)>>FLOATNS;
		z = (lpCurChar->pZ-lpCurPlayer->pZ)>>FLOATNS;

		dist = x*x+z*z+y*y;
		if ( dist<NearDist ) {
			if ( !lpCurChar->smCharInfo.ClassClan || lpCurChar->smCharInfo.ClassClan!=lpCurPlayer->smCharInfo.ClassClan ) {
				lpChar = lpCurPlayer;
				NearDist = dist;
			}
		}
	}

	for( cnt=Priston::Actors::ActorSlots::Next(0);cnt<OTHER_PLAYER_MAX;cnt=Priston::Actors::ActorSlots::Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_ENEMY && lpCurChar!=&chrOtherPlayer[cnt] ) {
			if (chrOtherPlayer[cnt].smCharInfo.Brood!=smCHAR_MONSTER_USER && chrOtherPlayer[cnt].smCharInfo.Life[0]>0 &&
				(!chrOtherPlayer[cnt].smCharInfo.ClassClan || chrOtherPlayer[cnt].smCharInfo.ClassClan!=lpCurChar->smCharInfo.ClassClan ) )
			{
				x = (lpCurChar->pX-chrOtherPlayer[cnt].pX)>>FLOATNS;
				y = (lpCurChar->pY-chrOtherPlayer[cnt].pY)>>FLOATNS;
				z = (lpCurChar->pZ-chrOtherPlayer[cnt].pZ)>>FLOATNS;

				dist = x*x+z*z+y*y;

				if ( dist<NearDist ) {
					lpChar = &chrOtherPlayer[cnt];
					NearDist = dist;
				}
			}
		}
	}

	return lpChar;
}

int SendFalconDamage( smCHAR *lpChar )
{
	DWORD point;
	int cnt;

	if ( lpChar==lpCurPlayer && lpChar->chrAttackTarget ) {
		point = (SkillFalconPoint + 1) << 8;
		point |= SKILL_PLAY_FALCON;
		cnt = dm_SendTransDamage( lpChar->chrAttackTarget  , 0,0 , 0, 0, point , FALSE );
		DamageExp( lpChar->chrAttackTarget , cnt );
		return cnt;
	}
	return NULL;
}

// The damage range of the weapon in the right hand; none without one.
static void EquippedWeaponDamage( int damage[2] )
{
	const int index = sInven[0].ItemIndex;
	damage[0] = index > 0 ? cInvenTory.InvenItem[ index-1 ].sItemInfo.Damage[0] : 0;
	damage[1] = index > 0 ? cInvenTory.InvenItem[ index-1 ].sItemInfo.Damage[1] : 0;
}

int SendDancingSwordDamage( smCHAR *lpChar )
{
	DWORD point;
	int cnt;
	int wpDamage[2];

	if ( lpChar ) {

		EquippedWeaponDamage( wpDamage );

		point = 1<<8;
		point |= SKILL_PLAY_DANCING_SWORD;
		cnt = dm_SendTransDamage( lpChar  , wpDamage[0],wpDamage[1] , 0, 0, point , FALSE );
		DamageExp( lpChar , cnt );

		if ( (rand()%2)==0 )
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		else
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK2 , lpChar->pX,lpChar->pY,lpChar->pZ );

		return cnt;
	}
	return FALSE;
}

int SendMegneticSphereDamage( smCHAR *lpChar )
{
	DWORD point;
	int cnt;
	int wpDamage[2];

	if ( lpChar ) {

		EquippedWeaponDamage( wpDamage );

		point = 1<<8;
		point |= SKILL_PLAY_MAGNETIC_SPHERE;
		cnt = dm_SendTransDamage( lpChar  , wpDamage[0],wpDamage[1] , 0, 0, point , FALSE );
		DamageExp( lpChar , cnt );

		if ( (rand()%2)==0 )
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		else
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK2 , lpChar->pX,lpChar->pY,lpChar->pZ );

		return cnt;
	}
	return FALSE;
}

int SendCompanionDamage( smCHAR *lpChar , int play )
{
	DWORD point;
	int cnt;
	int wpDamage[2];

	if ( lpChar ) {

		EquippedWeaponDamage( wpDamage );

		point = 1<<8;
		point |= play;
		cnt = dm_SendTransDamage( lpChar  , wpDamage[0],wpDamage[1] , 0, 0, point , FALSE );
		DamageExp( lpChar , cnt );

		if ( (rand()%2)==0 )
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK1 , lpChar->pX,lpChar->pY,lpChar->pZ );
		else
			SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD_ATK2 , lpChar->pX,lpChar->pY,lpChar->pZ );

		return cnt;
	}
	return FALSE;
}
