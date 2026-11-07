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
#include "presentation/effects/MonsterParticles.h"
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

int smCHAR::BeginAttack_Monster()
{
	MonsterParticles::Play( this , MonsterParticles::Moment::AttackBegin );
	switch( smCharInfo.dwCharSoundCode ) {
		case snCHAR_SOUND_DARKKNIGHT:
			//둠 가드
			if ( smCharInfo.Level>=65 )
				AssaParticle_DoomGuardHit1( this );
			break;

		case snCHAR_SOUND_GUARDIAN_SAINT:
			//가디안 - 세인트
			//AssaParticleClanMonsterHit2( this );
			break;

		case snCHAR_SOUND_DEATHKNIGHT:			//발렌토
			if ( MotionInfo->KeyCode!='L' ) 
				ParkValentSwordShow( this, 70 );
			break;

		case snCHAR_SOUND_DEVIL_BIRD:			//데블버드
			if ( MotionInfo->KeyCode!='B' ) 
				ParkDevilBirdAttackBlur( this );
			break;


		case snCHAR_SOUND_KELVEZU:
			if ( MotionInfo->KeyCode=='P' ) {
				ParkKelvezuWingShow( this, 70 );
			}
			else {
				ParkKelvezuFingerShow( this, 70 );
			}

			break;

		case snCHAR_SOUND_CHIMERA:
			ParkAssaParticle_ChimeraNormal( this );
			break;
		case snCHAR_SOUND_REVIVED_ARCHER:
			//화살 시위 당기기
			break;
	}

	return TRUE;
}

int smCHAR::BeginSkill_Monster()
{
	POINT3D	pos;

	MonsterParticles::Play( this , MonsterParticles::Moment::SkillBegin );
	switch( smCharInfo.dwCharSoundCode ) {
		case snCHAR_SOUND_NAZ:
			GetMoveLocation( 0 , 0, 100*fONE , 0, Angle.y , 0 );
			StartSkillDest( pX,pY,pZ, pX+GeoResult_X,pY,pZ+GeoResult_Z, SKILL_TORNADO2 , 1 );
			break;

		case snCHAR_SOUND_FURY:
			StartEffectMonster(pX,pY,pZ, 0, Angle.y, 0, MONSTER_FURY_MAGIC1);
			break;

		case snCHAR_SOUND_DARKKNIGHT:
			//둠 가드
			if ( smCharInfo.Level>=65 )
				AssaParticle_DoomGuardHit2( this );
			break;

		case snCHAR_SOUND_HEAVYGOBLIN:
			//헤비 고블린
			AssaParticle_HeavyGoblinHit1( this );
			break;

		case snCHAR_SOUND_ICEGOBLIN:			//아이스 고블린
			ParkAssaParticle_IceGoblinHit1(this);
			break;

		case snCHAR_SOUND_COLDEYE:
			ParkParticle_ColdEyeSkill(this);
			break;

		case snCHAR_SOUND_CHAOSCARA:
		case snCHAR_SOUND_HESTIAN:
			if ( MotionInfo->KeyCode=='J' ) {
				if (chrAttackTarget) {
					ParkAssaParticle_ChaosKara2(chrAttackTarget);
				}
				LastSkillParam = 0;
			}
			else {
				ParkAssaParticle_ChaosKaraSkill_Monster(this);
				//몬스터 스킬 이펙트 실현 ( 이펙트 실현 )
				SkillPlay_Monster_Effect( this , SKILL_PLAY_CHAOSCARA_VAMP, 220 );
				LastSkillParam = 1;
			}
			break;

		case snCHAR_SOUND_DEATHKNIGHT:			//발렌토
			ParkValentSwordShow( this, 70 );
			break;

		case snCHAR_SOUND_DEVIL_BIRD:
			DevilBird_Skill(this);
			break;

		case snCHAR_SOUND_KELVEZU:
			if ( MotionInfo->KeyCode=='I' ) {
				ParkKelvezuWingShow( this , 200 );
			}
			else {
				ParkKelvezuTaleShow( this , 90 );
				ParkKelvezuSkill2( this );
			}
			break;

		case snCHAR_SOUND_NPC_SKILLMASTER:
			switch( MotionInfo->KeyCode ) {
				case 'A':	//스파크
					break;
				case 'B':	//본 크래쉬
				case 'N':	//체인 랜스
				case 'Y':	//디스트로이어
					AssaMotionBlur( this , "Bip01 R Hand","bip01 weapon", 80 );
					break;
				case 'M':	//골든팰컨
					break;

				case 'L':	//차징스트라이크
					SkillLancelotChargingStrike( this );
					break;

			}
			break;

		case snCHAR_SOUND_NPC_MAGICMASTER:
			SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
			pos.x = pX;	pos.y = pY;	pos.z = pZ;
			sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
			break;


		case snCHAR_SOUND_CASTLE_SOLDER_A:
			AssaMotionBlur( this , "Bip01_w","Bip01 Effect", 80 );
			break;
		case snCHAR_SOUND_CASTLE_SOLDER_B:
			AssaMotionBlur( this , "Bip01 waraxe","Bip01 Effect", 80 );
			break;
		case snCHAR_SOUND_CASTLE_SOLDER_C:
			AssaMotionBlur( this , "Bip01 Sword","Bip01 Effect", 80 );
			break;
		case snCHAR_SOUND_REVIVED_KNIGHT:	// pluto 신규필드 몬스터 되살아난 나이트
			if( chrAttackTarget )
			{
				if( MotionInfo->KeyCode == 'H')
				{
					//피어싱
					//sinSkillEffect_Piercing( this );
					SkillPlaySound( SKILL_SOUND_SKILL_PIERCING			 , pX,pY,pZ );
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_PRIESTESS:	// pluto 신규필드 몬스터 되살아난 프리스티스
			SkillPlaySound( SKILL_SOUND_SKILL_CASTING_MAGICIAN	 , pX,pY,pZ );		//마법 소리
			pos.x = pX;	pos.y = pY;	pos.z = pZ;
			sinEffect_StartMagic( &pos , 2 );			//마법진 이펙트
			break;
		case snCHAR_SOUND_REVIVED_PIKEMAN:		// pluto 신규필드 몬스터 되살아난 파이크맨
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'Z':	//체인 랜스
						AssaMotionBlur( this , "Bip01 R Hand","bip01 wea", 80 );
						break;
				}
			}
			break;
	}

	return TRUE;
}

int smCHAR::EventSkill_Monster()
{
	POINT3D	pos,pos2;
	RECT rect;
	int x,y,z;

	MonsterParticles::Play( this , MonsterParticles::Moment::SkillEvent );
	switch( smCharInfo.dwCharSoundCode ) {
		case snCHAR_SOUND_NAZ:

			break;

		case snCHAR_SOUND_HEADCUTTER:
			GetMoveLocation( 0 , 0, 60*fONE , 0, Angle.y , 0 );
			StartEffectMonster(pX+GeoResult_X,pY+GeoResult_Y,pZ+GeoResult_Z, 0, Angle.y, 0, MONSTER_HEADER_CUTTER_HIT1);
			break;

		case snCHAR_SOUND_TEMPLEGUARD:
		case snCHAR_SOUND_DMACHINE:
		case snCHAR_SOUND_TURTLE_CANNON:
			//디머신
			if (chrAttackTarget) {
				GetMoveLocation( 0 , 40*fONE, 0 , 0, Angle.y , 0 );
				StartEffectMonsterDest(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z, 
					chrAttackTarget->pX , chrAttackTarget->pY+24*fONE , chrAttackTarget->pZ ,
					MONSTER_DMACHINE_MISSILE2);
			}
			break;
		case snCHAR_SOUND_REVIVED_KNIGHT:	// pluto 신규필드 몬스터 되살아난 나이트
			switch( MotionInfo->KeyCode )
			{
				case 'H':		// 피어싱
					if( chrAttackTarget )
					{
						sinSkillEffect_Piercing_Attack( this );
					}
					break;
				case 'Z':		// 그랜드크로스
					if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE )
					{
						pos.x = x;
						pos.y = y;
						pos.z = z;
						if ( MotionEvent==1 )
						{
							AssaParticle_GrandCrossHorz( &pos, Angle.y );
							SkillPlaySound( SKILL_SOUND_SKILL_SWING2	 , pX,pY,pZ );
						}
						else
						{
							AssaParticle_GrandCrossVert( &pos, Angle.y );
							SkillPlaySound( SKILL_SOUND_SKILL_GRAND_CROSS	 , pX,pY,pZ );
						}
					}
					else
					{
						//미스 소리
						//무기 소리 직접 연주
						PlayWaponSoundDirect( pX,pY,pZ , 13 );
					}
					break;

			}
			break;

		case snCHAR_SOUND_OMICRON:
			//오미크론
			if (chrAttackTarget) {
				GetMoveLocation( 0 , 20*fONE, 20*fONE , 0, Angle.y , 0 );
				StartEffectMonster(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z, 
					0,Angle.y , 0, MONSTER_OMICRON_HIT1);
			}
			break;

		case snCHAR_SOUND_RATOO:
			//라투
			if (chrAttackTarget) {
				AssaParticle_RatooHit1( this );
			}
			break;

		case snCHAR_SOUND_MOKOVA:			//모코바
		case snCHAR_SOUND_STYGIANLORD:
			//스티지언로드
			if (chrAttackTarget) {
				StartEffectMonster(pX, pY,pZ, MONSTER_STYGIANLORD_MAGIC1);
			}
			break;

		case snCHAR_SOUND_DMYSTERY:
			// ePT EventSkill 0x428db6: the Shadow's skill shot with D-Mystery's scripts.
			if (chrAttackTarget && MotionInfo->KeyCode=='J') {
				GetMoveLocation( 0 , 140*fONE, 32*fONE , 0, Angle.y , 0 );
				StartEffectMonsterDest(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z,
					chrAttackTarget->pX , chrAttackTarget->pY+24*fONE , chrAttackTarget->pZ ,
					Angle.x , Angle.y , Angle.z , MONSTER_DMYSTERY_SHOT2 );
			}
			break;

		case snCHAR_SOUND_IBOMBER:
			// ePT 0x428b16: the larger bomb, thrown from 60 up.
			if (chrAttackTarget && MotionInfo->KeyCode=='J')
				StartSkillDest( pX, pY+60*fONE, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ,
					MONSTER_IBOMBER_SHOT, 10 );
			break;

		case snCHAR_SOUND_SHOGOTH:
			// ePT 0x42906f: Mortal Blow's burst on the target.
			if (chrAttackTarget && MotionInfo->KeyCode=='J') {
				StartSkill( chrAttackTarget->pX, chrAttackTarget->pY+10*fONE, chrAttackTarget->pZ, 0,0,0, SKILL_MORTAL_BLOW, 0 );
				SkillPlaySound( SKILL_SOUND_SKILL_SWING1 , pX,pY,pZ );
			}
			break;

		case snCHAR_SOUND_SHADOW:
			//쉐도우 스킬
			if (chrAttackTarget) {
				GetMoveLocation( 0 , 140*fONE, 32*fONE , 0, Angle.y , 0 );
				StartEffectMonsterDest(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z, 
					chrAttackTarget->pX , chrAttackTarget->pY+24*fONE , chrAttackTarget->pZ ,
					Angle.x , Angle.y , Angle.z , MONSTER_SHADOW_SHOT1 );
			}
			break;

		case snCHAR_SOUND_SUCCUBUS:
			//써큐버스
			if (chrAttackTarget ) {
			
				if ( smCharInfo.Level<=75 ) {	//휘치
					StartEffectMonster( pX,pY,pZ, MONSTER_SERQBUS_MAGIC1);
					StartEffect_Serqbus_Skill1( chrAttackTarget , SUCCUBUS_CURSE_TIME );
					StartEffectMonster(chrAttackTarget->pX, chrAttackTarget->pY+chrAttackTarget->PatHeight, chrAttackTarget->pZ, MONSTER_SERQBUS_MAGIC_ATTACK1);

					if ( chrAttackTarget==lpCurPlayer ) {		//흡수 약화 출력
						if ( !sDisplayState[0].Absorb )
							sDisplayState[0].Absorb = -GetRandomPos( 2,6 );
						sDisplayState[0].MaxTime = dwPlayTime+SUCCUBUS_CURSE_TIME*1000;
					}

				}
				else if ( smCharInfo.Level<80 ) {	//서큐버스
					if ( chrAttackTarget->smCharInfo.State!=smCHAR_STATE_USER ) {
						StartEffectMonster( pX,pY,pZ, MONSTER_SERQBUS_MAGIC2 );
						StartEffectMonster(chrAttackTarget->pX, chrAttackTarget->pY+chrAttackTarget->PatHeight, chrAttackTarget->pZ, MONSTER_SERQBUS_MAGIC_ATTACK2);
					}
				}
				else if ( smCharInfo.Level<90 ){	//인큐버스
					StartEffectMonster( pX,pY,pZ, MONSTER_SERQBUS_MAGIC3);
					StartEffect_Serqbus_Skill3( chrAttackTarget , SUCCUBUS_CURSE_TIME );
					StartEffectMonster(chrAttackTarget->pX, chrAttackTarget->pY+chrAttackTarget->PatHeight, chrAttackTarget->pZ, MONSTER_SERQBUS_MAGIC_ATTACK3);

					if ( chrAttackTarget==lpCurPlayer ) {		//공격 약화 출력
						if ( !sDisplayState[1].PercentDamage[0] ) {
							sDisplayState[1].PercentDamage[0] = -GetRandomPos( 10,15 );
							sDisplayState[1].PercentDamage[1] = sDisplayState[1].PercentDamage[0];
						}
						sDisplayState[1].MaxTime = dwPlayTime+SUCCUBUS_CURSE_TIME*1000;
					}
				}
				else {	//인큐버스 서머너
					ParkIncubusSummonerSkill( this );
				}
			}
			break;


		case snCHAR_SOUND_EVILPLANT:
			//이블 플랜트 메이플
			if ( smCharInfo.Level>=60 ) {
				//이블 플랜트
				AssaParticle_EvilPlantShot( this );
			}
			else {
				//이블 메이플
				AssaParticle_EvilMapleShot( this );
			}
			break;

		case snCHAR_SOUND_STONEGOLEM:
			//스톤 고렘
			AssaParticle_StoneGolemShot( this );
			break;


		case snCHAR_SOUND_SOLIDSNAIL:
			//나이트 메어
			if ( chrAttackTarget ) {
				pos.x = chrAttackTarget->pX;
				pos.y = chrAttackTarget->pY;
				pos.z = chrAttackTarget->pZ;

				AssaParticle_SnailShot( this , &pos );
			}

		case snCHAR_SOUND_SCORPION:
			//이블 스네일
			if ( chrAttackTarget && smCharInfo.Level==50 ) {
				pos.x = chrAttackTarget->pX;
				pos.y = chrAttackTarget->pY;
				pos.z = chrAttackTarget->pZ;

				AssaParticle_SnailShot( this , &pos );
			}
			break;

		case snCHAR_SOUND_THORNCRAWLER:
			//숀 크로울러
			if ( chrAttackTarget ) {
				pos.x = chrAttackTarget->pX;
				pos.y = chrAttackTarget->pY;
				pos.z = chrAttackTarget->pZ;

				AssaParticle_ThornCrawlerShot( this , &pos );
			}
			break;

		case snCHAR_SOUND_NIGHTMARE:
		case snCHAR_SOUND_HEST: // 박재원 - 저주받은 신전 3층(신규필드 몬스터) - 헤스트
			//나이트 메어
			AssaParticle_NightMare( this );
			break;

		case snCHAR_SOUND_GUARDIAN_SAINT:
			//가디안 - 세인트
			AssaParticleClanMonsterHit1( this );
			/*
			if ( smConfig.DebugMode ) {
				AddChatBuff( "Guardian Power" , 0 );
			}
			*/
			break;

		case snCHAR_SOUND_HYPERMACHINE:
			//하이퍼머신
			if ( chrAttackTarget ) {
				pos.x = chrAttackTarget->pX;
				pos.y = chrAttackTarget->pY;
				pos.z = chrAttackTarget->pZ;
				AssaParticle_MonsterIronHyperSkill1( this , &pos );
			}
			break;

		case snCHAR_SOUND_RUNICGUARDIAN:		//루닉가디안
			if ( chrAttackTarget ) {
				AssaParticle_MonsterIronRunicGuardian( this , chrAttackTarget );
			}
			break;

		case snCHAR_SOUND_BABEL:				//바벨 (루닉가디안 보스)
			if ( chrAttackTarget ) {
				AssaParticle_MonsterRunicGrardianBossSkill( this );
			}
			break;


		case snCHAR_SOUND_MOUNTAIN:			//마운틴
			AssaParticle_MonsterIronMountainSkill1( this  );
			break;

		case snCHAR_SOUND_TOWERGOLEM:		//타워고렘
			AssaParticle_MonsterIronTowerGolemSkill1( this  );
			break;

		case snCHAR_SOUND_SADNESS:			//새드니스
			AssaParticle_MonsterIronSadNessSkill1( this );
			break;

		case snCHAR_SOUND_IRONFIST:
			AssaParticle_MonsterIronFist(this);
			break;

		case snCHAR_SOUND_MORGON:
		case snCHAR_SOUND_GORGON: // pluto 추가 몬스터 고르곤
			AssaParticle_MonsterIronMorgonHit(this);
			break;

		///////////////// 아이스 몬스터 ///////////////

		case snCHAR_SOUND_ICEGOLEM:
			ParkAssaParticle_IceGolemShot( this );
			break;
		case snCHAR_SOUND_FROST:
			ParkAssaParticle_AcientDia( this );
			break;
		case snCHAR_SOUND_FROZEN:
			if ( chrAttackTarget ) {
				ParkAssaParticle_MistIceBall(this , chrAttackTarget);
			}
			break;

		case snCHAR_SOUND_MYSTIC:
			if ( chrAttackTarget ) {
				StartEffectMonster( pX,pY,pZ, MONSTER_SERQBUS_MAGIC2 );
				StartEffect_Serqbus_Skill1( chrAttackTarget , SUCCUBUS_CURSE_TIME );
				StartEffectMonster(chrAttackTarget->pX, chrAttackTarget->pY+chrAttackTarget->PatHeight, chrAttackTarget->pZ, MONSTER_SERQBUS_MAGIC_ATTACK1);

				if ( chrAttackTarget==lpCurPlayer ) {		//흡수 약화 출력
					if ( !sDisplayState[0].Absorb )
						sDisplayState[0].Absorb = -GetRandomPos( 10,16 );
					sDisplayState[0].MaxTime = dwPlayTime+SUCCUBUS_CURSE_TIME*1000;
				}
			}
			break;

		case snCHAR_SOUND_DEATHKNIGHT:			//발렌토
			if ( MotionInfo->KeyCode=='N' ) 
				ParkAssaParticle_Valento1( this );
			break;


		////////////////// 그리디호수 몬스터 /////////////////////
		case snCHAR_SOUND_SPIDER:
			ParkAssaParticle_SpiderTrooperHit1(this);
			break;

		case snCHAR_SOUND_STINGRAY:
			ParkAssaParticle_StingRay(this);
			break;

		case snCHAR_SOUND_M_LORD:
			SkillPlay_MummyLord_Effect( this , 200 );
			break;

		case snCHAR_SOUND_GOBLINSHAMAN:	// 박재원 - 저주받은 신전 3층(신규필드 몬스터) - 고블린샤먼
			SkillPlay_MummyLord_Effect( this , 200 );
			break;


		///////////////////////////////////////////////

		case snCHAR_SOUND_BLIZZARD_GIANT:
			if ( chrAttackTarget ) {
				ParkBlizzardGiantSkillToTarget( chrAttackTarget );
			}
			break;
		case snCHAR_SOUND_DEVIL_BIRD:
			if ( chrAttackTarget ) {
				ParkDevilBirdSkillToTarget( chrAttackTarget );
			}
			break;

		case snCHAR_SOUND_KELVEZU:
			if ( chrAttackTarget ) {
				if ( MotionInfo->KeyCode=='I' ) {
					ParkKelvezuSkillHit( chrAttackTarget );
					ParkKelvezuSkill1( this );
				}
				else {
					ParkKelvezuSkillHit( chrAttackTarget );
				}
			}
			break;

		///////////////////////////////////////////////

		case snCHAR_SOUND_DARKPHALANX:
			ParkAssaParticle_DarkPhalanx( this );
			break;
		case snCHAR_SOUND_FIREWORM:
			if ( chrAttackTarget ) {
				ParkAssaParticle_FireWorm( chrAttackTarget , 1 );
			}
			break;

		case snCHAR_SOUND_CHIMERA:
			if ( chrAttackTarget ) {
				ParkAssaParticle_ChimeraSkill( chrAttackTarget );
			}
			break;

		case snCHAR_SOUND_BLOODYKNIGHT:
			ParkAssaParticle_BloodySkill( this );
			break;
		case snCHAR_SOUND_HELLHOUND:
			ParkAssaParticle_HellHoundSkillAttack( this );
			break;
		case snCHAR_SOUND_DARKGUARD:
			if ( chrAttackTarget ) {
				ParkAssaParticle_DarkGuardSkill( this , chrAttackTarget );
			}
			break;
		case snCHAR_SOUND_DARKMAGE:
			if ( chrAttackTarget ) {
				ParkAssaParticle_DarkMageSkill( chrAttackTarget );
			}
			break;

		case snCHAR_SOUND_SETO:
			SkillArchMageFlameWave(this);
			break;

		case snCHAR_SOUND_KINGSPIDER:
			//헐크 꺼랑 동일
			if (chrAttackTarget) {
				GetMoveLocation( 0 , 0, 68*fONE , 0, Angle.y , 0 );
				StartEffectMonster( pX+GeoResult_X, pY+22*fONE,pZ+GeoResult_Z, MONSTER_HULK_HIT1);
			}
			break;
		///////////////////////////////////////////////


		case snCHAR_SOUND_S_METALGOLEM:		//소환몹 메탈고렘
			if (chrAttackTarget) {
				if ( !smCharInfo.wPlayClass[1] )
					GetMoveLocation( 0 , 0, 54*fONE , 0, Angle.y , 0 );
				else
					GetMoveLocation( 0 , 0, 54*smCharInfo.wPlayClass[1] , 0, Angle.y , 0 );

				StartEffectMonster( pX+GeoResult_X, pY+48*fONE,pZ+GeoResult_Z, MONSTER_HULK_HIT1);
			}
			break;

		case snCHAR_SOUND_S_WOLVERLIN:		//소환몹 울버린
			if (chrAttackTarget) {
				if ( !smCharInfo.wPlayClass[1] )
					GetMoveLocation( 0,0,50*fONE , 0,Angle.y,0 );
				else
					GetMoveLocation( 0,0,50*smCharInfo.wPlayClass[1] , 0, Angle.y , 0 );

				x = pX+GeoResult_X;
				z = pZ+GeoResult_Z;
				y = pY+18*fONE;
				StartEffectMonster(x,y,z, MONSTER_PIGON_PARTICLE1);
				StartEffectMonster(x,y,z, MONSTER_PIGON_PARTICLE1);
				StartEffectMonster(x,y,z, MONSTER_PIGON_PARTICLE1);
				StartEffectMonster(x,y,z, MONSTER_PIGON_PARTICLE1);
			}
			break;

		case snCHAR_SOUND_NPC_SKILLMASTER:
			if ( chrAttackTarget ) {
				switch( MotionInfo->KeyCode ) {
					case 'A':	//스파크
						StartSkillDest( pX,pY+24*fONE,pZ , chrAttackTarget->pX,chrAttackTarget->pY+24*fONE,chrAttackTarget->pZ, SKILL_SPARK , 8 );
						SkillPlaySound( SKILL_SOUND_SKILL_SPARK2	 , pX,pY,pZ);
						break;
					case 'B':	//본 크래쉬
						if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
							StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
							SetDynLight( x,y,z , 100, 0,0,0, 300 );
							SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
						}
						break;
					case 'N':	//체인 랜스
						if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
							pos.x = x;
							pos.y = y;
							pos.z = z;
							AssaParticle_ChainLance( &pos );
						}
						break;
					case 'M':	//골든팰컨
						GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
						pos.x = pX+GeoResult_X;
						pos.y = pY+GeoResult_Y;
						pos.z = pZ+GeoResult_Z;
						pos2.x = chrAttackTarget->pX;
						pos2.y = chrAttackTarget->pY+24*fONE;
						pos2.z = chrAttackTarget->pZ;
						SkillSagittarionPhoneixShot( this, &pos , &pos2 );
						SkillPlaySound( SKILL_SOUND_SKILL_PHOENIX_SHOT	 , pX,pY,pZ );
						break;
					case 'Y':	//디스트로이어
						if ( GetAttackPoint( &pos.x,&pos.y,&pos.z )==TRUE ) {
							SkillWarriorDestroyerHit(&pos);                       //타격
							if ( MotionEvent<3 )
								SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
							else
								SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION2	 , pX,pY,pZ );
						}
						break;
					case 'L':	//차징스트라이크
						if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
							StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
							SetDynLight( x,y,z , 100, 0,0,0, 400 );
							switch( MotionEvent ) {
								case 1:
									SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2	 , pX,pY,pZ );
									break;
								case 2:
									SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
									break;
								case 3:
								case 4:
									SkillPlaySound( SKILL_SOUND_SKILL_CHARGING_STRIKE	 , pX,pY,pZ );
									break;
							}
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_NPC_MAGICMASTER:
			if ( chrAttackTarget ) {
				switch( MotionInfo->KeyCode ) {
					case 'R':	//에너지 쉴드
						AssaParticle_EnergyShield( this , 5 );
						SkillPlaySound( SKILL_SOUND_SKILL_ENERGY_SHIELD	 , pX,pY,pZ );
						break;
					case 'E':	//멀티 스파크
						sinEffect_MultiSpark( this , chrAttackTarget , 5 );
						SkillPlaySound( SKILL_SOUND_SKILL_MULTISPARK	 , pX,pY,pZ );
						break;
					case 'U':	//데스 레이
						GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
						pos.x = pX+GeoResult_X;
						pos.y = pY+GeoResult_Y;
						pos.z = pZ+GeoResult_Z;
						pos2.x = chrAttackTarget->pX;
						pos2.y = chrAttackTarget->pY+32*fONE;
						pos2.z = chrAttackTarget->pZ;

						AssaParticle_DeadLay( &pos, &pos2 );
						SkillPlaySound( SKILL_SOUND_SKILL_DEATHRAY	 , pX,pY,pZ );
						break;
					case 'I':	//파이어 볼
						GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
						StartEffectMonsterDest( pX+GeoResult_X,pY+GeoResult_Y,pZ+GeoResult_Z,
							chrAttackTarget->pX , chrAttackTarget->pY+20*fONE , chrAttackTarget->pZ ,
							MONSTER_PIGON_SHOT1 );

						if ( ((dwPlayTime>>4)&1)==0 ) 
							SkillPlaySound( SKILL_SOUND_SKILL_FIREBALL1	 , pX,pY,pZ );
						else
							SkillPlaySound( SKILL_SOUND_SKILL_FIREBALL2	 , pX,pY,pZ );
						break;

					case 'H':	//글래셜 스파이크
						Angle.y = GetRadian2D( pX ,pZ, chrAttackTarget->pX, chrAttackTarget->pZ );
						SkillCelestialGlacialSpike( this );

						GetMoveLocation( 0 , 0, 64*fONE , 0, Angle.y , 0 );
 						SetDynLight( pX+GeoResult_X,pY,pZ+GeoResult_Z, 0, 0,100,0, 700 );

						if ( rand()%2 ) 
							SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE1	 , pX,pY,pZ );
						else
							SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE2	 , pX,pY,pZ );

						if ( chrAttackTarget==lpCurPlayer ) {
							lpCurPlayer->PlaySlowCount = 90;			//1초동안 느리게 움직임
							lpCurPlayer->AttackIce -= 160;
						}

						break;

					case 'G':	//미티어
						pos.x = chrAttackTarget->pX;
						pos.y = chrAttackTarget->pY;
						pos.z = chrAttackTarget->pZ;
						SkillArchMageMeteo( &pos );
						SkillPlaySound( SKILL_SOUND_SKILL_METEO1 , pX,pY,pZ );
						break;

				}
			}
			break;

		case snCHAR_SOUND_CASTLE_SOLDER_A:
		case snCHAR_SOUND_CASTLE_SOLDER_B:
		case snCHAR_SOUND_CASTLE_SOLDER_C:
			if ( chrAttackTarget ) {
				if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
					StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
					SetDynLight( x,y,z , 100, 0,0,0, 300 );
					SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
				}
			}
			break;

		case snCHAR_SOUND_CASTLE_CRYSTAL_R:
			AssaParticle_CastleRed( this );
			break;

		case snCHAR_SOUND_CASTLE_CRYSTAL_G:
			AssaParticle_CastleGreen( this );
			break;

		case snCHAR_SOUND_CASTLE_CRYSTAL_B:
			AssaParticle_CastleBlue( this );
			break;
		case snCHAR_SOUND_REVIVED_MAGICIAN:		// pluto 신규필드 몬스터 되살아난 매지션
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'O':	//데스 레이
						GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
						pos.x = pX+GeoResult_X;
						pos.y = pY+GeoResult_Y;
						pos.z = pZ+GeoResult_Z;
						pos2.x = chrAttackTarget->pX;
						pos2.y = chrAttackTarget->pY+32*fONE;
						pos2.z = chrAttackTarget->pZ;

						AssaParticle_DeadLay( &pos, &pos2 );
						SkillPlaySound( SKILL_SOUND_SKILL_DEATHRAY	 , pX,pY,pZ );
						break;
					case 'Q':	// 플레임 웨이브
						SkillArchMageFlameWave(this);

						if ( rand()%2 )
							SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE1 , pX,pY,pZ );
						else
							SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE2 , pX,pY,pZ );
						break;
					case 'Z':	//미티어
						pos.x = chrAttackTarget->pX;
						pos.y = chrAttackTarget->pY;
						pos.z = chrAttackTarget->pZ;
						SkillArchMageMeteo( &pos );
						SkillPlaySound( SKILL_SOUND_SKILL_METEO1 , pX,pY,pZ );
						break;
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_ARCHER:		// pluto 신규필드 몬스터 되살아난 아처
			if ( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'O':            //윈드 애로우
						GetAttackPoint( &x,&y,&z );
						StartSkillDest( x,y,z , chrAttackTarget->pX,chrAttackTarget->pY+(24*fONE),chrAttackTarget->pZ , SKILL_WIND_ARROW );
						SkillPlaySound( SKILL_SOUND_WIND_ARROW , pX,pY,pZ );			//스킬 효과음
						break;
					case 'Z':			// 피닉스 샷
						int cnt = frame-MotionInfo->StartFrame*80;
						if ( MotionInfo->EventFrame[1]<=(DWORD)cnt )
						{
							GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
							pos.x = pX+GeoResult_X;
							pos.y = pY+GeoResult_Y;
							pos.z = pZ+GeoResult_Z;
							pos2.x = chrAttackTarget->pX;
							pos2.y = chrAttackTarget->pY+24*fONE;
							pos2.z = chrAttackTarget->pZ;
							SkillSagittarionPhoneixShot( this, &pos , &pos2 );
							SkillPlaySound( SKILL_SOUND_SKILL_PHOENIX_SHOT	 , pX,pY,pZ );
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_ATALANTA:		// pluto 신규필드 몬스터 되살아난 아탈란타
			switch( MotionInfo->KeyCode )
			{
				case 'O':	// 스톰 재블린
					if( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE )
					{
						pos.x = x;
						pos.y = y;
						pos.z = z;
						pos2.x = chrAttackTarget->pX;
						pos2.y = chrAttackTarget->pY+28*fONE;
						pos2.z = chrAttackTarget->pZ;

						AssaParticle_StormJavelin( &pos, &pos2 );

						rect.left = -30;
						rect.right = 30;
						rect.top = 0;
						rect.bottom=240;
						rect.bottom+=20;
						rect.bottom += 20;

						for(int cnt=0;cnt<dmSelected_CharCnt;cnt++)
						{
							if ( lpSelected_Char[cnt] )
							{
								AssaParticle_StormJavelinHit( lpSelected_Char[cnt] , this , 0.5f );
							}
						}
						switch( rand()%2 )
						{
						case 0:
							SkillPlaySound( SKILL_SOUND_SKILL_STORM_JAVELIN1	 , pX,pY,pZ );
							break;
						case 1:
							SkillPlaySound( SKILL_SOUND_SKILL_STORM_JAVELIN2	 , pX,pY,pZ );
							break;
						}
					}
					break;
				case 'Z':	// 벤젼스
					if( chrAttackTarget )
					{
						GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
						pos.x = pX+GeoResult_X;
						pos.y = pY+GeoResult_Y;
						pos.z = pZ+GeoResult_Z;
						pos2.x = chrAttackTarget->pX;
						pos2.y = chrAttackTarget->pY+40*fONE;
						pos2.z = chrAttackTarget->pZ;
						//if ( AttackCritcal>=0 )
							SkillVengeance( &pos , &pos2 );

						//if ( this==lpCurPlayer && MotionEvent==1 )
						//{
						//	cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, AttackSkil , TRUE );
						//	if ( !cnt )
						//		AttackCritcal = -1;				//빗나감
						//}
						if ( MotionEvent==1 )
							SkillPlaySound( SKILL_SOUND_SKILL_VENGEANCE1	 , pX,pY,pZ );
						else
							SkillPlaySound( SKILL_SOUND_SKILL_VENGEANCE2	 , pX,pY,pZ );
					}
					break;
			}
			break;
		case snCHAR_SOUND_REVIVED_FIGTHER:		// pluto 신규필드 몬스터 되살아난 파이터
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'G':
						//어벤징 크래쉬
						AssaParticle_AvangingCrash( this );
						SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
						break;
					case 'Z':	// 디스트로이어
						if ( GetAttackPoint( &pos.x,&pos.y,&pos.z )==TRUE )
						{
							SkillWarriorDestroyerHit(&pos);                       //타격
							if ( MotionEvent<3 )
								SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
							else
								SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION2	 , pX,pY,pZ );
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_MECANICIAN:	// pluto 신규필드 몬스터 되살아난 메카니션
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'O':	// 스파크
						StartSkillDest( pX,pY+24*fONE,pZ , chrAttackTarget->pX,chrAttackTarget->pY+24*fONE,chrAttackTarget->pZ, SKILL_SPARK , 8 );
						SkillPlaySound( SKILL_SOUND_SKILL_SPARK2	 , pX,pY,pZ);
						break;
					case 'Z':	// 그랜드 스매쉬
						if ( GetAttackPoint( &x,&y,&z )==TRUE )
						{
							// 도구 공격
							StartSkill( x,y,z, 0,Angle.y,0, SKILL_GREAT_SMASH );
							SkillPlaySound( SKILL_SOUND_SKILL_SWING1	 , pX,pY,pZ );
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_PIKEMAN:		// pluto 신규필드 몬스터 되살아난 파이크맨
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'G':	// 점핑 크래쉬
						if( GetAttackPoint( &x,&y,&z )==TRUE )
						{
							StartEffect( x,y,z , EFFECT_CRITICAL_HIT1 );
							SetDynLight( x,y,z , 100, 0,0,0, 400 );
							SkillPlaySound( SKILL_SOUND_JUMPING_CRASH2 , pX,pY,pZ );			//스킬 효과음
						}
						break;
					case 'Z':	// 체인 랜스
						if ( GetAttackPoint( &x,&y,&z )==TRUE )
						{
							pos.x = x;
							pos.y = y;
							pos.z = z;
							AssaParticle_ChainLance( &pos );
							switch(MotionEvent)
							{
								case 1:
									SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE1 , pX,pY,pZ );			//스킬 효과음
									break;
								case 2:
									SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2 , pX,pY,pZ );			//스킬 효과음
									break;
								case 3:
									SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE3 , pX,pY,pZ );			//스킬 효과음
									break;
							}
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_REVIVED_PRIESTESS:	// pluto 신규필드 몬스터 되살아난 프리스티스
			if( chrAttackTarget )
			{
				switch( MotionInfo->KeyCode )
				{
					case 'O':	// 멀티 스파크
						sinEffect_MultiSpark( this , chrAttackTarget , 5 );
						SkillPlaySound( SKILL_SOUND_SKILL_MULTISPARK	 , pX,pY,pZ );
						break;
					case 'H':	// 비거볼
						AssaParticle_VigorBall( this , chrAttackTarget );
						switch( rand()%2 )
						{
							case 0:
								SkillPlaySound( SKILL_SOUND_SKILL_VIGOR_BALL1	 , pX,pY,pZ );
								break;
							case 1:
								SkillPlaySound( SKILL_SOUND_SKILL_VIGOR_BALL2	 , pX,pY,pZ );
								break;
						}
						break;
					case 'Z':	// 글래셜 스파이크
						Angle.y = GetRadian2D( pX ,pZ, chrAttackTarget->pX, chrAttackTarget->pZ );
						SkillCelestialGlacialSpike( this );
						GetMoveLocation( 0 , 0, 64*fONE , 0, Angle.y , 0 );
						SetDynLight( pX+GeoResult_X,pY,pZ+GeoResult_Z, 0, 0,100,0, 700 );
						if( rand()%2 ) 
							SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE1	 , pX,pY,pZ );
						else
							SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE2	 , pX,pY,pZ );

						if( chrAttackTarget==lpCurPlayer )
						{
							lpCurPlayer->PlaySlowCount = 90;			//1초동안 느리게 움직임
							lpCurPlayer->AttackIce -= 160;
						}
						break;
				}
			}
			break;
		case snCHAR_SOUND_HOBOGOLEM:	// pluto 추가 몬스터 호보고렘
            if (chrAttackTarget)
			{
				GetMoveLocation( 7000 , 30*fONE, 50*fONE , 0, Angle.y , 0 );
				StartEffectMonsterDest(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z, 
					chrAttackTarget->pX , chrAttackTarget->pY+24*fONE , chrAttackTarget->pZ ,
					MONSTER_DMACHINE_MISSILE1);
			}
            break;

		////////////////// // 박재원 - 끝없는 탑 3층(신규필드 몬스터) /////////////////////
		case snCHAR_SOUND_SPRIN: // 스프린 : 스킬 공격
			if (chrAttackTarget && MotionInfo->KeyCode=='J')
			{
				ParkAssaParticle_HellHoundSkillAttack( this );
			}
			break;
		case snCHAR_SOUND_XETAN: // 제탄 : 스킬 공격
			if(chrAttackTarget && MotionInfo->KeyCode=='J') 
			{
				ParkAssaParticle_DarkMageSkill( chrAttackTarget );
			}
			break;
		case snCHAR_SOUND_RUCA: // 루카 : 스킬 공격
			if(chrAttackTarget && MotionInfo->KeyCode=='J') 
			{
				GetMoveLocation( 0 , 0, 64*fONE , 0, Angle.y , 0 );
				pos.x = pX+GeoResult_X;
				pos.y = pY+GeoResult_Y+32*fONE;
				pos.z = pZ+GeoResult_Z;
				AssaParticle_MonsterIronHit1( &pos );
			}
			break;
		case snCHAR_SOUND_NAZSENIOR: // 나즈 시니어 : 스킬 공격
			if (chrAttackTarget && MotionInfo->KeyCode=='k')
			{
				GetMoveLocation( 0 , 0, 100*fONE , 0, Angle.y , 0 );
				StartSkillDest( pX,pY,pZ, pX+GeoResult_X,pY,pZ+GeoResult_Z, SKILL_TORNADO2 , 1 );
			}
			break;
		case snCHAR_SOUND_UNDEADMAPLE: // 언데드 메이플 : 스킬 공격
			if (chrAttackTarget && MotionInfo->KeyCode=='J') 
			{
				AssaParticle_EvilPlantShot( this );
			}
			break;
			

		// 장별 - 수박몬스터 기술동작
		case snCHAR_SOUND_WATERMELON:	

			pos.x = pX;
			pos.y = pY;
			pos.z = pZ;
			pos2.x = chrAttackTarget->pX;
			pos2.y = chrAttackTarget->pY+32*fONE;
			pos2.z = chrAttackTarget->pZ;

			AssaParticle_IceShot( &pos, &pos2 );
		break;
		/////////////////////////////////////////////////////////////////////////////////////
	}

	PlayAttack();									//공격 적용
	CharPlaySound( this );

	return TRUE;
}

