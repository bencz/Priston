#include "platform/Types.h"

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
#include "Sound/Dxwav.h"
#include "presentation/effects/particle.h"
#include "app/config/fileread.h"
#include "app/playmain.h"
#include "presentation/ui/drawing/drawsub.h"
#include "network/dispatch/netplay.h"
#include "game/world/field.h"
#include "app/HoLinkHeader.h"
#include "app/sinLinkHeader.h"

#include "presentation/audio/effectsnd.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "Language/language.h"

#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"

#include "game/combat/damage.h"
#include "Server/svr_Damage.h"
#include "Server/onserver.h"
#include "presentation/ui/maps/FullZoomMap.h"		// pluto Try to not open the map when he died

#include "game/actors/ActorLoadingState.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "game/actors/ActorGameplayState.h"

int smCHAR::ChargingSkill()
{
	DWORD dwFrame;

	if (this != lpCurPlayer) return FALSE;

	dwFrame = frame - MotionInfo->StartFrame * 160;

	if (SkillChargingFlag && MouseButton[1] == 0) SkillChargingFlag = 0;

	switch (AttackSkil & 0xFF) {
	case SKILL_PLAY_PHOENIX_SHOT:
		if (dwFrame >= MotionInfo->EventFrame[0] && dwFrame<MotionInfo->EventFrame[1]) {
			if (SkillChargingFlag == 0) {
				frame = MotionInfo->StartFrame * 160 + MotionInfo->EventFrame[1];
				ChargingFlag = 1;
			}
		}
		break;
	case SKILL_PLAY_CHARGING_STRIKE:
		if (dwFrame >= MotionInfo->EventFrame[0] && dwFrame<MotionInfo->EventFrame[1]) {
			if (SkillChargingFlag == 0) {
				frame = MotionInfo->StartFrame * 160 + MotionInfo->EventFrame[1];
				ChargingFlag = 1;
			}
		}
		break;
	}

	return TRUE;
}

int smCHAR::BeginSkill( int SkilCode , int Level , smCHAR *lpTarChar , int x, int y, int z )
{
	int point;
	int param;
	POINT3D pos;
	int cnt;
	POINT3D	Pos1,Pos2;

	if ( smCharInfo.State==smCHAR_STATE_ENEMY && PkMode_CharState!=smCHAR_STATE_USER ) {
		return BeginSkill_Monster();
	}

	AttackEffect = 0;
	//point = SkilCode>>8;
	point = (SkilCode>>8)&0xF;
	param = (SkilCode>>12)&0xF;

	switch( SkilCode&0xFF )
	{

	case SKILL_PLAY_EXTREME_SHIELD:
		SkillPlaySound( SKILL_SOUND_EXTREME_SHIELD , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_MECHANIC_BOMB:
		//메카닉 붐
//		StartSkillDest(pX,pY+12*fONE,pZ , lpTarChar->pX,lpTarChar->pY,lpTarChar->pZ, SKILL_MECHANIC_BOMB , 1 );
//		Skil_RangeAttack( lpTarChar->pX, lpTarChar->pY, lpTarChar->pZ, 100*fONE , 20 , 0 );
		HideWeapon = TRUE;
		break;

	case SKILL_PLAY_PHYSICAL_ABSORB:
		//픽지클 옵져브
		dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, SKILL_PHYSICAL_ABSORB );
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, this , SKILL_SHIELD1 , point );
		SkillPlaySound( SKILL_SOUND_PHYSICAL_ABSORB1 , pX,pY,pZ );			//스킬 효과음
		//SkillPlaySound( SKILL_SOUND_PHYSICAL_ABSORB2 , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_POISON_ATTRIBUTE:
		//포이즌 어트리븃
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, SKILL_UP1 );
		SetMotionFromCode( CHRMOTION_STATE_ATTACK );
		break;


	case SKILL_PLAY_RAVING:
	case SKILL_PLAY_IMPACT:
		//임팩트
		AttackEffect = TRUE;					//타격시 효과
		break;

	case SKILL_PLAY_PIKEWIND:
		//파이크 윈드
		break;

	case SKILL_PLAY_JUMPING_CRASH:
		//점핑 크래시
		AttackEffect = TRUE;
		SkillPlaySound( SKILL_SOUND_JUMPING_CRASH1 , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_SCOUT_HAWK:
		//스카우트 호크
		if ( HoSkillCode ) {
			//기존 스킬 이펙트 강제로 종료
			HoSkillCode = 0;
			EffectMgr.Main();
		}

		StartSkill( pX,pY,pZ , 0, Angle.y , 0, this , SKILL_SCOUT_HAWK , point );
		SkillPlaySound( SKILL_SOUND_SCOUT_HAWK1 , pX,pY,pZ );			//스킬 효과음
		SkillPlaySound( SKILL_SOUND_SCOUT_HAWK2 , pX,pY,pZ );			//스킬 효과음
		HideWeapon = TRUE;
		break;

	case SKILL_PLAY_WIND_ARROW:
		break;

	case SKILL_PLAY_PERFECT_AIM:
		break;

	case SKILL_PLAY_MAXIMIZE:
		//맥시마이즈
		dwDispAppSkill |= SKILL_APPMASK_AUTOMATION;
		StartSkill( pX,pY,pZ, Angle.x , Angle.y , Angle.z , SKILL_MAXIMIZE ); 
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, this , SKILL_SHIELD2 , point );
		SkillPlaySound( SKILL_SOUND_SKILL_MAXIMIZE1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_AUTOMATION:
		//오토메이션
		dwDispAppSkill |= SKILL_APPMASK_AUTOMATION;
		StartSkill( pX,pY,pZ, Angle.x , Angle.y , Angle.z , SKILL_AUTOMATION ); 
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, this , SKILL_SHIELD2 , point );
		SkillPlaySound( SKILL_SOUND_SKILL_AUTOMATION1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_SPARK:
		//스파크
		HideWeapon = TRUE;
		SkillPlaySound( SKILL_SOUND_SKILL_SPARK1	 , pX,pY,pZ );
		break;


	case SKILL_PLAY_METAL_ARMOR:
		//메탈아머
		AssaParticle_MetalArmor( this, SkillLevels<SKILL_METAL_ARMOR, SkillColumn::Time>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_METAL_ARMOR	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_SPARK_SHIELD:
		//스파크쉴드
		SkillPlaySound( SKILL_SOUND_SKILL_SPARK1	 , pX,pY,pZ );
		break;

//	case SKILL_PLAY_GROUND_PIKE:
//		break;

/*
	case SKILL_PLAY_SPARK:
		//스파크
		StartSkillDest( pX,pY,pZ, Angle.x , Angle.y , Angle.z , SKILL_AUTOMATION ); 
		break;
*/

	case SKILL_PLAY_GROUND_PIKE:
		//그라운드 파이크
		//if( chrAttackTarget ) {
		//StartSkill( pX,pY,pZ, 0, Angle.y,0, SKILL_GROUND_PIKE , point );
		//}
		break;

	case SKILL_PLAY_TORNADO:
		//토네이도
		//StartSkillDest( pX,pY,pZ, lpTarChar->pX,lpTarChar->pY,lpTarChar->pZ, SKILL_TORNADO , point );
		break;

	case SKILL_PLAY_EXPANSION:
		SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_VENOM_SPEAR:
		AssaParticle_VeonmSpearPike( this );
		SkillPlaySound( SKILL_SOUND_JUMPING_CRASH1 , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_CHAIN_LANCE:
		//SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE1 , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_VANISH:
		AssaParticle_Vanish(this);
		SkillPlaySound( SKILL_SOUND_SKILL_VANISH1	 , pX,pY,pZ );
		break;


	case SKILL_PLAY_FALCON:
		//팔콘
		if ( HoSkillCode ) {
			//기존 스킬 이펙트 강제로 종료
			HoSkillCode = 0;
			EffectMgr.Main();
		}

		StartSkill( pX,pY,pZ, 0,0,0, this , SKILL_FALCON , point-1 );
		HideWeapon = TRUE;
		SkillPlaySound( SKILL_SOUND_SKILL_FALCON	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_GOLDEN_FALCON:
		//골든 팔콘
		if ( HoSkillCode ) {
			//기존 스킬 이펙트 강제로 종료
			HoSkillCode = 0;
			EffectMgr.Main();
		}

		AssaParticle_GoldenFalcon( this , SkillLevels<SKILL_GOLDEN_FALCON, SkillColumn::Time>()[point-1] );
		HideWeapon = TRUE;
		SkillPlaySound( SKILL_SOUND_SKILL_GOLDEN_FALCON	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_RAGEOF_ZECRAM:
		StartSkill( pX,pY+24*fONE,pZ, 0,0,0, SKILL_RAGE_OF_ZECRAM_POWER1 );
		SkillPlaySound( SKILL_SOUND_SKILL_RAGE_OF_ZECRAM3 , pX,pY,pZ );			//스킬 효과음
		break;

	case SKILL_PLAY_ROAR:
		//로어
		StartSkill( pX,pY,pZ, 0,0,0, SKILL_ROAR, point );

		if ( (dwPlayTime&1)==0 )
			SkillPlaySound( SKILL_SOUND_SKILL_ROAR1	 , pX,pY,pZ );
		else
			SkillPlaySound( SKILL_SOUND_SKILL_ROAR2	 , pX,pY,pZ );

		break;

	case SKILL_PLAY_CONCENTRATION:
		AssaParticle_Concentration( this , SkillLevels<SKILL_CONCENTRATION, SkillColumn::Time>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_CONCENTRATION1 , pX,pY,pZ );
		break;

	case SKILL_PLAY_SWIFT_AXE:
		AssaParticle_SwiftAxe( this , SkillLevels<SKILL_SWIFT_AXE, SkillColumn::Time>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_SWIFT_AXE1 , pX,pY,pZ );
		break;

/*
	case SKILL_PLAY_METEO:
		//메테오
		if ( lpTarChar ) {
			Skil_RangeAttack( lpTarChar->pX, lpTarChar->pY, lpTarChar->pZ, 160*fONE , 20 , 0 );
			SetMotionFromCode( CHRMOTION_STATE_ATTACK );
			StartSkillDest( pX,pY,pZ , lpTarChar->pX,lpTarChar->pY,lpTarChar->pZ , SKILL_METEO );
		}
		else
			return FALSE;
*/
		break;



		//////////////////////////// 나이트 ///////////////////////////

	case SKILL_PLAY_SWORD_BLAST:
		SkillPlaySound( SKILL_SOUND_SKILL_SWORDBLAST1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_BRANDISH:
		//sinSkillEffect_Brandish( this );
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH1			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_HOLY_BODY:
		//홀리바디
		dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
		sinEffect_Holy_Body( this );
		StartSkill( pX,pY,pZ , 0, Angle.y , 0, this , SKILL_SHIELD1 , point );
		SkillPlaySound( SKILL_SOUND_SKILL_HOLYBODY			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_HOLY_VALOR:
		AssaParticle_HolyValor_Jang( this , SkillLevels<SKILL_HOLY_VALOR, SkillColumn::Time>()[ point-1 ] );
		SkillPlaySound( SKILL_SOUND_SKILL_HOLY_VALOR1			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_PIERCING:
		//피어싱
		sinSkillEffect_Piercing( this );
		SkillPlaySound( SKILL_SOUND_SKILL_PIERCING			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_FLAME_BRANDISH:
		//프레임 브랜디시
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH1			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DRASTIC_SPIRIT:
		//드래스틱스피리트
		AssaParticle_DrasticSpirit_Jang( this , SkillLevels<SKILL_DRASTIC_SPIRIT, SkillColumn::Time>()[ point-1 ] );
		SkillPlaySound( SKILL_SOUND_SKILL_DRASTICSPIRIT1			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DIVINE_INHALATION:
		//디바인인홀레이션
		SkillPlaySound( SKILL_SOUND_SKILL_DIVINE_INHALATION	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_HOLY_INCANTATION:
		AssaParticle_HolyIncantationHand( this );
		break;

		////////////////////////// 아탈란타 ////////////////////////////
	case SKILL_PLAY_WINDY:
		//윈디
		sinSkillEffect_Windy( this );
		AssaParticle_Windy( this , SkillLevels<SKILL_WINDY, SkillColumn::Time>()[ point-1 ] );
		SkillPlaySound( SKILL_SOUND_SKILL_WINDY1			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_SPLIT_JAVELIN:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_SplitJavelin( &Pos1, &Pos2 , param );
		}

		SkillPlaySound( SKILL_SOUND_SKILL_SPLIT_JAVELIN1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_TRIUMPH_OF_VALHALLA:
		SkillPlaySound( SKILL_SOUND_SKILL_TRIUMPH_OF_VALHALLA1 , pX,pY,pZ );
		break;

		////////////////////////// 프리스티스 ///////////////////////////

	case SKILL_PLAY_HEALING:
		if ( !lpTarChar && this==lpCurPlayer ) {
			sinEffect_Healing2( this );		//힐링 이펙트
			SkillPlaySound( SKILL_SOUND_SKILL_HEALING	 , pX,pY,pZ );		//힐링 사운드
		}
		else {
			if ( lpTarChar ) {
				sinEffect_Healing2( lpTarChar );		//힐링 이펙트
				SkillPlaySound( SKILL_SOUND_SKILL_HEALING	 , lpTarChar->pX,lpTarChar->pY,lpTarChar->pZ );		//힐링 사운드
			}
		}

		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_HOLY_MIND:
		if ( lpTarChar ) {
			cnt = lpTarChar->smCharInfo.Resistance[sITEMINFO_BIONIC];
			if ( cnt<0 ) cnt=0;
			if ( cnt>100 ) cnt=100;
			cnt = (15*(100-cnt))/100;
			if ( cnt>0 )
				AssaParticle_HolyMind_Attack( lpTarChar , cnt );
		}

		SkillPlaySound( SKILL_SOUND_SKILL_HOLYMIND			 , pX,pY,pZ );		//홀리 마인드소리
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_HOLY_BOLT:
	case SKILL_PLAY_MULTI_SPARK:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_DIVINE_LIGHTNING:
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리
		break;
	case SKILL_PLAY_HOLY_REFLECTION:
		sinSkillEffect_Holy_Reflection( this , SkillLevels<SKILL_HOLY_REFLECTION, SkillColumn::Time>()[point-1] );
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리
		SkillPlaySound( SKILL_SOUND_SKILL_HOLYREFLECTION1	 , pX,pY,pZ );
		break;
	case SKILL_PLAY_GREAT_HEALING:
		sinSkillEffect_Great_Healing( this );
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리
		SkillPlaySound( SKILL_SOUND_SKILL_GRANDHEALING	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_VIGOR_BALL:
	case SKILL_PLAY_RESURRECTION:
	case SKILL_PLAY_EXTINCTION:
	case SKILL_PLAY_VIRTUAL_LIFE:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;


		//////////////////////////// 매지션 /////////////////////////////////////

	case SKILL_PLAY_AGONY:
		sinEffect_Agony( this );
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		SkillPlaySound( SKILL_SOUND_SKILL_AGONY	 , pX,pY,pZ );

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;
	case SKILL_PLAY_ZENITH:
		sinEffect_Zenith( this , SkillLevels<SKILL_ZENITH, SkillColumn::Time>()[ point-1 ] );
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		SkillPlaySound( SKILL_SOUND_SKILL_ZENITH	 , pX,pY,pZ );

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_FIRE_BALL:
	case SKILL_PLAY_FIRE_BOLT:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_COLUMN_OF_WATER:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;
	case SKILL_PLAY_ENCHANT_WEAPON:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트

		pos.x = pX;
		pos.y = pY;
		pos.z = pZ;

		if ( this==lpCurPlayer ) {
			if ( !chrAttackTarget ) {
				cnt = SkillLevels<SKILL_ENCHANT_WEAPON, SkillColumn::Time>()[point-1];
				EnchantEffect_Point = point;
				switch( (param) ) {
					case 0:
						AssaParticle_EnchantWeaponIceJang( this , cnt );
						WeaponEffect = sITEMINFO_ICE+1;
						dwWeaponEffectTime = dwPlayTime + cnt*1000;
						break;
					case 1:
						AssaParticle_EnchantWeaponLightJang( this , cnt );
						WeaponEffect = sITEMINFO_LIGHTING+1;
						dwWeaponEffectTime = dwPlayTime + cnt*1000;
						break;
					case 2:
						AssaParticle_EnchantWeaponFireJang( this , cnt );
						WeaponEffect = sITEMINFO_FIRE+1;
						dwWeaponEffectTime = dwPlayTime + cnt*1000;
						break;
				}
			}
		}
		SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_CAST	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DEAD_RAY:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_ENERGY_SHIELD:
	case SKILL_PLAY_DIASTROPHISM:
	case SKILL_PLAY_SPIRIT_ELEMENTAL:
	case SKILL_PLAY_DANCING_SWORD:

		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;


	case SKILL_PLAY_COMPULSION:
		SkillPlaySound( SKILL_SOUND_SKILL_COMPULSION1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_IMPULSION:
		SkillImpulsionLight( this , 2 );
		break;

	case SKILL_PLAY_MAGNETIC_SPHERE:
		SkillPlaySound( SKILL_SOUND_SKILL_SPARK1	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_METAL_GOLEM:
		SkillPlaySound( SKILL_SOUND_SKILL_METAL_GOLEM	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DESTROYER:
		SkillWeaponTrail( this , 3.0f );          //잔상
		break;

	case SKILL_PLAY_BERSERKER:
		SkillPlaySound( SKILL_SOUND_SKILL_BERSERKER	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_CYCLONE_STRIKE:
		SkillWeaponTrail( this , 3 );
		SkillPlaySound( SKILL_SOUND_SKILL_CYCLONE_STRIKE , pX,pY,pZ );
		break;

	case SKILL_PLAY_ASSASSIN_EYE:
		SkillPlaySound( SKILL_SOUND_SKILL_ASSASSIN_EYE	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_CHARGING_STRIKE:
	case SKILL_PLAY_SHADOW_MASTER:
		if ( this==lpCurPlayer ) SkillEventDamageCount = 0;
		break;

	case SKILL_PLAY_PHOENIX_SHOT:
		//SkillPlaySound( SKILL_SOUND_SKILL_CHARGING	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_VAGUE:
		SkillPlaySound( SKILL_SOUND_SKILL_VAGUE	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_GODS_BLESS:
		SkillSaintGodBless( this , (float)SkillLevels<SKILL_GOD_BLESS, SkillColumn::Time>()[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_GODS_BLESS	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_RECALL_WOLVERIN:
		break;

	case SKILL_PLAY_FORCE_OF_NATURE:
		SkillPlaySound( SKILL_SOUND_SKILL_FORCE_OF_NATURE , pX,pY,pZ );
		break;

	case SKILL_PLAY_GODLY_SHIELD:
		SkillPlaySound( SKILL_SOUND_SKILL_GODLY_SHIELD	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_SWORD_OF_JUSTICE:
		SkillPlaySound( SKILL_SOUND_SKILL_SWORD_OF_JUSTICE	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_HALL_OF_VALHALLA:
		SkillPlaySound( SKILL_SOUND_SKILL_HALL_OF_VALHALLA	 , pX,pY,pZ );
		break;
	case SKILL_PLAY_FROST_JAVELIN:
		SkillPlaySound( SKILL_SOUND_SKILL_FROST_JAVELIN	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_GLACIAL_SPIKE:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_REGENERATION_FIELD:
		SkillPlaySound( SKILL_SOUND_SKILL_REGEN_FIELD2	 , pX,pY,pZ );
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_CHAIN_LIGHTNING:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_PRIEST	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_SUMMON_MUSPELL:
		SkillPlaySound( SKILL_SOUND_SKILL_MUSPELL1	 , pX,pY,pZ );		//마법 소리

		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 1 );			//마법진 이펙트
		break;

	case SKILL_PLAY_FIRE_ELEMENTAL:
		SkillPlaySound( SKILL_SOUND_SKILL_FIRE_ELEMENTAL , pX,pY,pZ );
		//SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_FLAME_WAVE:
		SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE3 , pX,pY,pZ );
		//SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_DISTORTION:
		SkillPlaySound( SKILL_SOUND_SKILL_DISTORTION , pX,pY,pZ );
		//SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	case SKILL_PLAY_METEO:
		SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
		pos.x = pX;	pos.y = pY;	pos.z = pZ;
		sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
		break;

	default:
		BeginAssassinSkill( this , SkilCode );
		BeginShamanSkill( this , SkilCode );
		BeginMartialArtistSkill( this , SkilCode );
		BeginTierFiveSkill( this , SkilCode );
		break;
	}

	//AttackSkil = SkilCode;

	return TRUE;
}

int smCHAR::EndSkill()
{
	int	point;
	int	param;

	point = (AttackSkil>>8)&0xF;
	param = (AttackSkil>>12)&0xF;

	switch( AttackSkil&0xFF )
	{
	case SKILL_PLAY_DIASTROPHISM:
		if ( this==lpCurPlayer && MotionEvent<3 ) {
			//범위형 공격 범위 선정 (원)
			dm_SelectRange( pX, pY, pZ, SkillLevels<SKILL_DIASTROPHISM, SkillColumn::Area>()[point-1] , FALSE );

			//범위공격 설정후 전송
			dm_SendRangeDamage( pX, pY, pZ, 0,
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0] ,
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1] ,
				0, 0, AttackSkil );
		}
		break;
	case SKILL_PLAY_METEO:
		if ( chrAttackTarget && point ) {
			if ( this==lpCurPlayer && MotionEvent<4 ) {
				//범위형 공격 범위 선정 (원)
				dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, SkillLevels<SKILL_M_METEO, SkillColumn::Area>()[point-1] , FALSE );
				//범위공격 설정후 전송
				dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ,  0 , 0 , 0 ,0,0, lpCurPlayer->AttackSkil );
			}
		}
		break;
	}

	MotionEvent++;

	return TRUE;
}

