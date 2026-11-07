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

int smCHAR::EventAttack(int Flag)
{
	int shootFlag;
	DWORD compFrame;
	int x, y, z;
	int wp;
	DWORD NearFrame;
	POINT3D	pos, pos2;

	int	cnt, ChrCnt;
	smCHAR *lpCharList[32];

	//	if ( MotionInfo->State<0x100 ) return FALSE;

	ChargingSkill();

	if (AttackSkil>0 || (smCharInfo.State == smCHAR_STATE_ENEMY && MotionInfo->State == CHRMOTION_STATE_SKILL)) {
		if (Flag || ((MotionInfo->State == CHRMOTION_STATE_ATTACK || MotionInfo->State == CHRMOTION_STATE_SKILL) && MotionInfo->EventFrame[0])) {
			compFrame = frame - (MotionInfo->StartFrame * 160);
			//if ( MotionInfo->EventFrame[0]>(compFrame-FrameStep) && MotionInfo->EventFrame[0]<=compFrame ) {
			if ((MotionInfo->EventFrame[0]>(compFrame - FrameStep) && MotionInfo->EventFrame[0] <= compFrame) ||
				(MotionInfo->EventFrame[1] && MotionInfo->EventFrame[1]>(compFrame - FrameStep) && MotionInfo->EventFrame[1] <= compFrame) ||
				(MotionInfo->EventFrame[2] && MotionInfo->EventFrame[2]>(compFrame - FrameStep) && MotionInfo->EventFrame[2] <= compFrame) ||
				(MotionInfo->EventFrame[3] && MotionInfo->EventFrame[3]>(compFrame - FrameStep) && MotionInfo->EventFrame[3] <= compFrame) ||

				(dwEventFrameExt[0] && dwEventFrameExt[0]>(frame - FrameStep) && dwEventFrameExt[0] <= frame) ||
				(dwEventFrameExt[1] && dwEventFrameExt[1]>(frame - FrameStep) && dwEventFrameExt[1] <= frame) ||
				(dwEventFrameExt[2] && dwEventFrameExt[2]>(frame - FrameStep) && dwEventFrameExt[2] <= frame) ||
				(dwEventFrameExt[3] && dwEventFrameExt[3]>(frame - FrameStep) && dwEventFrameExt[3] <= frame) ||

				(MotionEvent == 0 && MotionInfo->EventFrame[0] <= compFrame)) {

				//스킬이벤트
				MotionEvent++;

				//경험치 일부 상승 ( 주인공 만 )
				if (this == lpCurPlayer) {//&& AttackExp>0 ) { 
					//AddExp( AttackExp );
					//SetTotalAddExp( AttackExp );			//경험치 증가 기록
					AttackExp = 0;

					if (chrAttackTarget && abs(chrAttackTarget->smCharInfo.Level - smCharInfo.Level) <= AGING_SUB_LEVEL) {
						//레벨 7차이 이하는 에이징 적용
						if (AttackCritcal == TRUE)
							sinCheckAgingLevel(SIN_AGING_CRITICAL, false);
						else
							sinCheckAgingLevel(SIN_AGING_ATTACK, false);
					}
				}

				if (EventSkill() == TRUE)
					return TRUE;
			}
		}
	}


	if (MotionInfo->State != CHRMOTION_STATE_ATTACK && MotionInfo->State != CHRMOTION_STATE_SKILL) return FALSE;

	if (ActionPattern)
		shootFlag = 0;
	else {
		shootFlag = ShootingFlag;
	}

	if (MotionInfo->EventFrame[0]) {
		compFrame = frame - (MotionInfo->StartFrame * 160);
		NearFrame = compFrame - FrameStep;

		if (Flag || (MotionInfo->EventFrame[0]>NearFrame && MotionInfo->EventFrame[0] <= compFrame) ||
			(MotionInfo->EventFrame[1] && MotionInfo->EventFrame[1]>NearFrame && MotionInfo->EventFrame[1] <= compFrame)) {

			MotionEvent++;

			if (smCharInfo.State == smCHAR_STATE_ENEMY) {
				CharPlaySound(this);
			}
			else {
				WeaponPlaySound(this);
				if (AttackCritcal<0) return FALSE;			//공격 실패시
			}

			//경험치 일부 상승 ( 주인공 만 )
			if (this == lpCurPlayer && AttackExp>0) {

				//AttackExp = 500000;

				//AddExp( AttackExp );
				//SetTotalAddExp( AttackExp );			//경험치 증가 기록
				AttackExp = 0;

				//SaveGameData();					

				if (chrAttackTarget && abs(chrAttackTarget->smCharInfo.Level - smCharInfo.Level) <= AGING_SUB_LEVEL) {
					//레벨 7차이 이하는 에이징 적용
					if (AttackCritcal == TRUE)
						sinCheckAgingLevel(SIN_AGING_CRITICAL, false);
					else
						sinCheckAgingLevel(SIN_AGING_ATTACK, false);
				}

			}

			//주인공을 향한 공격
			if (chrAttackTarget == lpCurPlayer) {
				//공격 받은 모션 카운터
				AttackMotionCountUp();
			}

			MonsterParticles::Play(this, MonsterParticles::Moment::AttackEvent);
			switch (smCharInfo.dwCharSoundCode) {
			case snCHAR_SOUND_MUSHROOM:
				//버섯 독가스 발사
				StartEffect(pX, pY + (24 * fONE), pZ, EFFECT_GAS1);
				break;

			case snCHAR_SOUND_IMP:
				//임프 매핏
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {

						GetMoveLocation(0, 0, 10 * fONE, 0, Angle.y, 0);
						x = pX + GeoResult_X;
						y = pY + 8 * fONE;
						z = pZ + GeoResult_Z;

						if (smCharInfo.Level<15) {
							//임프
							StartEffectMonsterDest(x, y, z,
								chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
								MONSTER_IMP_SHOT1);
						}
						else {
							//메핏
							StartEffectMonsterDest(x, y, z,
								chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
								MONSTER_MEPHIT_SHOT1);
						}
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_INFERNO:
			case snCHAR_SOUND_DMYSTERY:
			case snCHAR_SOUND_WLORD:
				// ePT EventAttack 0x4320d9, 0x432183, 0x432285: a shot from 32 above the feet to 24 above the target's.
				if (chrAttackTarget) {
					int shot = 0;
					if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_INFERNO) {
						if (MotionInfo->KeyCode == 'H' || MotionInfo->KeyCode == 'J')
							shot = MONSTER_INFERNO_SHOT1;
					}
					else if (MotionInfo->KeyCode == 'H')
						shot = smCharInfo.dwCharSoundCode == snCHAR_SOUND_DMYSTERY ? MONSTER_DMYSTERY_SHOT1 : MONSTER_WLORD_SHOT1;
					if (!shot)
						break;
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {
						StartEffectMonsterDest(pX, pY + 32 * fONE, pZ,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ, shot);
					}
					else {
						ResetAttackTrans();
					}
				}
				break;

			case snCHAR_SOUND_IBOMBER:
				// ePT 0x431ecb: a bomb thrown from 30 up onto the target's feet.
				if (chrAttackTarget && MotionInfo->KeyCode == 'H')
					StartSkillDest(pX, pY + 30 * fONE, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ,
						MONSTER_IBOMBER_SHOT, 1);
				break;

			case snCHAR_SOUND_SHOGOTH:
				// ePT 0x432498
				if (chrAttackTarget && MotionInfo->KeyCode == 'H') {
					const int x = chrAttackTarget->pX;
					const int y = chrAttackTarget->pY + 10 * fONE;
					const int z = chrAttackTarget->pZ;
					StartEffect(x, y, z, EFFECT_NORMAL_HIT1, 1);
					SetDynLight(x, y, z, 40, 0, 0, 0, 400, 10);
				}
				break;

			case snCHAR_SOUND_NAJAN:
				// ePT 0x432226: a homing shot.
				if (chrAttackTarget && MotionInfo->KeyCode == 'H')
					AssaParticle_ParticleShot(this, chrAttackTarget, "MonsterNajanHit", "MonsterNajanHitEffect", 0, 0);
				break;

			case snCHAR_SOUND_SHADOW:
				//쉐도우 공격
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {

						StartEffectMonsterDest(pX, pY + 32 * fONE, pZ,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
							MONSTER_IMP_SHOT3);
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_FIGON:
				//파이곤 공격
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {

						StartEffectMonsterDest(pX, pY + 32 * fONE, pZ,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
							MONSTER_PIGON_SHOT1);
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_WEB:
				//눈튀어나온 거미
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {

						GetMoveLocation(0, 0, 32 * fONE, 0, Angle.y, 0);
						StartEffectMonsterDest(pX + GeoResult_X, pY + 12 * fONE, pZ + GeoResult_Z,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
							MONSTER_WEB_SHOT1);
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_SKELETONRANGE:
				//활쏘는 해골
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget)) {
						ShootingPosi.x = pX;
						ShootingPosi.y = pY + 28 * fONE;
						ShootingPosi.z = pZ;
						GetRadian3D(pX, pY + 28 * fONE, pZ, chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ);
						ShootingAngle.x = GeoResult_X;
						ShootingAngle.y = GeoResult_Y;
						ShootingAngle.z = Angle.z;
						ShootingFlag = TRUE;
						ShootingCount = 0;
						dwActionItemCode = sinWS1;
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_WOLVERLIN:
				//을버린
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 50 * fONE, 0, Angle.y, 0);
					x = pX + GeoResult_X;
					z = pZ + GeoResult_Z;
					y = pY + 18 * fONE;
					//StartEffect( x,y,z, EFFECT_FIRE_HIT2 );
					//StartEffect( x,y,z , EFFECT_NORMAL_HIT1 );
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);

				}
				break;

			case snCHAR_SOUND_EGAN:
				//이간
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget)) {
						GetMoveLocation(0, 0, 10 * fONE, 0, Angle.y, 0);
						x = pX + GeoResult_X;
						y = pY + 8 * fONE;
						z = pZ + GeoResult_Z;

						StartEffectMonsterDest(x, y, z,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
							MONSTER_IMP_SHOT1);
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_MUTANTTREE:
				//뮤턴트 트리
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget)) {
						GetMoveLocation(0, 0, 24 * fONE, 0, Angle.y, 0);
						x = pX + GeoResult_X;
						y = pY + 8 * fONE;
						z = pZ + GeoResult_Z;

						sinEffect_MutentTree_Attack(this, chrAttackTarget);
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_HULK:
				//헐크
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 54 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 48 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;


			case snCHAR_SOUND_DMACHINE:
				//디머신
				if (chrAttackTarget) {
					GetMoveLocation(0, 30 * fONE, 10 * fONE, 0, Angle.y, 0);
					StartEffectMonsterDest(pX + GeoResult_X, pY + GeoResult_Y, pZ + GeoResult_Z,
						chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
						MONSTER_DMACHINE_MISSILE1);
				}
				break;

			case snCHAR_SOUND_TURTLE_CANNON:
				//터틀캐논
				if (chrAttackTarget) {
					ParkAssaParticle_MonsterTurtleCanonNormal(this, chrAttackTarget);
				}
				break;

			case snCHAR_SOUND_SUCCUBUS:
				//써큐버스
				if (chrAttackTarget) {

					if (smCharInfo.Level <= 75)
						wp = MONSTER_SERQBUS_SHOT1;	//휘치
					else if (smCharInfo.Level<80)
						wp = MONSTER_SERQBUS_SHOT2;	//써큐버스
					else
						wp = MONSTER_SERQBUS_SHOT3;	//인큐버스

					GetMoveLocation(0, 20 * fONE, 20 * fONE, 0, Angle.y, 0);
					StartEffectMonsterDest(pX + GeoResult_X, pY + GeoResult_Y, pZ + GeoResult_Z,
						chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
						wp);
				}
				break;

			case snCHAR_SOUND_STYGIANLORD:
				//스티지언로드
				if (chrAttackTarget) {
					//GetMoveLocation( 0 , 20*fONE, 20*fONE , 0, Angle.y , 0 );
					//StartEffectMonsterDest(pX+GeoResult_X, pY+GeoResult_Y,pZ+GeoResult_Z, 
					StartEffectMonsterDest(pX, pY, pZ,
						chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
						0, Angle.y, 0, MONSTER_STYGIANLORD_SHOT1);
				}
				break;

			case snCHAR_SOUND_MOKOVA:				//모코바
			case snCHAR_SOUND_OMICRON:
				//헐크 꺼랑 동일
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 68 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 22 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

			case snCHAR_SOUND_GUARDIAN_SAINT:
				//가디안 - 세인트
				AssaParticleClanMonsterHit2(this);
				break;

			case snCHAR_SOUND_HYPERMACHINE:		//하이퍼 머신
				if (chrAttackTarget) {
					pos.x = chrAttackTarget->pX;
					pos.y = chrAttackTarget->pY + 20 * fONE;
					pos.z = chrAttackTarget->pZ;
					AssaParticle_MonsterIronHyperHit1(this, &pos);
				}
				break;

			case snCHAR_SOUND_MOUNTAIN:			//마운틴
				AssaParticle_MonsterIronMountainHit1(this);
				break;

			case snCHAR_SOUND_TOWERGOLEM:
				AssaParticle_MonsterIronTowerGolemHit1(this);
				break;

			case snCHAR_SOUND_OMU:
				AssaParticle_MonsterIronOmuHit1(this);
				break;

			case snCHAR_SOUND_CHAINGOLEM:
			case snCHAR_SOUND_DEADZONE:
			case snCHAR_SOUND_IRONFIST:
			case snCHAR_SOUND_MORGON:
			case snCHAR_SOUND_RAMPAGE:
			case snCHAR_SOUND_VAMPRICBEE:
			case snCHAR_SOUND_IRONGUARD:
			case snCHAR_SOUND_GORGON:	// pluto 추가 몬스터 고르곤
			case snCHAR_SOUND_HOBOGOLEM: // pluto 추가 몬스터 호보고렘

				GetMoveLocation(0, 0, 54 * fONE, 0, Angle.y, 0);
				pos.x = pX + GeoResult_X;
				pos.y = pY + GeoResult_Y + 32 * fONE;
				pos.z = pZ + GeoResult_Z;
				AssaParticle_MonsterIronHit1(&pos);
				break;

			case snCHAR_SOUND_GOBLINSHAMAN: // 박재원 - 저주받은 신전 3층(신규필드 몬스터) - 고블린샤먼
				if (chrAttackTarget)
				{
					ParkAssaParticle_MummyShot(this, chrAttackTarget);	// 머미로드 통상공격
				}
				break;

			case snCHAR_SOUND_GROTESQUE:
				GetMoveLocation(0, 0, 75 * fONE, 0, Angle.y, 0);
				pos.x = pX + GeoResult_X;
				pos.y = pY + GeoResult_Y + 32 * fONE;
				pos.z = pZ + GeoResult_Z;
				AssaParticle_MonsterIronHit1(&pos);
				break;


			case snCHAR_SOUND_AVELIN_ARCHER:
				if (chrAttackTarget) {
					AssaParticle_MonsterAvelArcher(this, chrAttackTarget); //아벨리스크 아처
				}
				break;

			case snCHAR_SOUND_AVELIN_QUEEN:
				if (chrAttackTarget) {
					AssaParticle_MonsterAvelQueen(this, chrAttackTarget); //아벨리스크 아처
				}
				break;

			case snCHAR_SOUND_RUNICGUARDIAN:
				if (chrAttackTarget) {
					AssaParticle_MonsterRunicGuardianShot(this, chrAttackTarget);	//루닉가디안
				}
				break;

			case snCHAR_SOUND_BABEL:				//바벨 (루닉가디안 보스)

				if (chrAttackTarget) {
					if (Trans_SplashCharList.code == smTRANSCODE_ATTACK_SLASH_LIST && Trans_SplashCharList.TargetCount>1) {
						ChrCnt = 0;
						for (cnt = 0; cnt<Trans_SplashCharList.TargetCount; cnt++) {
							if (cnt >= 32) break;
							lpCharList[ChrCnt] = FindChrPlayer(Trans_SplashCharList.dwTarObjectSerial[cnt]);
							if (lpCharList[ChrCnt]) ChrCnt++;
						}
						AssaParticle_MonsterRunicGuardianBossHit(this, chrAttackTarget, lpCharList, ChrCnt);	//바벨
						Trans_SplashCharList.code = 0;
					}
					else
						AssaParticle_MonsterRunicGuardianBossHit(this, chrAttackTarget);	//바벨
				}
				break;

			case snCHAR_SOUND_SADNESS:			//새드니스
				if (chrAttackTarget) {
					AssaParticle_MonsterIronSadNessHit1(this);
				}
				break;

				// 장별 - 수박몬스터 일반공격동작
			case snCHAR_SOUND_WATERMELON:
				if (chrAttackTarget)
				{
					GetMoveLocation(0, 0, 54 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;
					AssaParticle_MonsterIronHit1(&pos);
				}
				break;


				////////////////// 아이스 몬스터 /////////////////////
			case snCHAR_SOUND_COLDEYE:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 24 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + 64 * fONE;
					pos.z = pZ + GeoResult_Z;
					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 64 * fONE;
					pos2.z = chrAttackTarget->pZ;
					ParkAssaParticle_ColdEye(&pos, &pos2);
				}
				break;

			case snCHAR_SOUND_FROZEN:
				if (chrAttackTarget) {
					ParkAssaParticle_MistIceBolt(this, chrAttackTarget);
				}
				break;

			case snCHAR_SOUND_FROST:
				if (chrAttackTarget && MotionInfo->KeyCode == 'U') {
					ParksinSkillEffect_AcientPiercing(this);
				}
				break;

			case snCHAR_SOUND_CHAOSCARA:
				if (chrAttackTarget) {
					ParkAssaParticle_ChaosKara1(chrAttackTarget);
				}
				break;

			case snCHAR_SOUND_HESTIAN:
				if (chrAttackTarget && MotionInfo->KeyCode == 'H') {
					GetMoveLocation(0, 0, 64 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;
					AssaParticle_MonsterIronHit1(&pos);
				}
				break;

			case snCHAR_SOUND_DEATHKNIGHT:			//발렌토
				if (MotionInfo->KeyCode == 'P') {
					if (MotionEvent == 1)
						ParkAssaParticle_Valento1(this);
					else
						ParkAssaParticle_Valento3_1(this);
				}
				else if (MotionInfo->KeyCode == 'L') {
					if (MotionEvent == 1)
						ParkAssaParticle_Valento2_1(this);
					else
						ParkAssaParticle_Valento2_2(this);
				}
				break;


				////////////////// 그리디호수 몬스터 /////////////////////
			case snCHAR_SOUND_GREATE_GREVEN:
			case snCHAR_SOUND_LIZARDFOLK:
			case snCHAR_SOUND_SPIDER:
			case snCHAR_SOUND_STRIDER:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 68 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 22 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

			case snCHAR_SOUND_M_LORD:
				if (chrAttackTarget) {
					ParkAssaParticle_MummyShot(this, chrAttackTarget);	// 머미로드 통상공격
				}
				break;


				////////////////// // 박재원 - 끝없는 탑 3층(신규필드 몬스터) /////////////////////
			case snCHAR_SOUND_IGOLATION: // 이골라티온 : 일반 공격
				if (chrAttackTarget && MotionInfo->KeyCode == 'H')
				{
					GetMoveLocation(0, 0, 68 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 22 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;
			case snCHAR_SOUND_NIKEN:  // 니켄 : 일반 공격
				if (chrAttackTarget)
				{
					pos.x = chrAttackTarget->pX;
					pos.y = chrAttackTarget->pY;
					pos.z = chrAttackTarget->pZ;

					AssaParticle_SnailShot(this, &pos);
				}
				break;
			case snCHAR_SOUND_XETAN: // 제탄 : 일반 공격
				if (chrAttackTarget && MotionInfo->KeyCode == 'G')
				{
					GetMoveLocation(0, 40 * fONE, 20 * fONE, 0, Angle.y, 0);
					StartEffectMonsterDest(pX + GeoResult_X, pY + GeoResult_Y, pZ + GeoResult_Z,
						chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
						MONSTER_SERQBUS_SHOT2);
				}
				break;
			case snCHAR_SOUND_SPRIN: // 스프린 : 일반 공격
				if (chrAttackTarget && (MotionInfo->KeyCode == 'G' || MotionInfo->KeyCode == 'H'))
				{
					if (CheckShootingTest_LastAttackTime(chrAttackTarget) ||
						CheckLocateBox(pX, pY, pZ, chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 * fONE)) {

						GetMoveLocation(0, 0, 32 * fONE, 0, Angle.y, 0);
						StartEffectMonsterDest(pX + GeoResult_X, pY + 12 * fONE, pZ + GeoResult_Z,
							chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
							MONSTER_WEB_SHOT1);
					}
					else {
						ResetAttackTrans();
					}
				}
				break;


				////////////////// // 박재원 - 복날 이벤트 몬스터 추가 /////////////////////

			case snCHAR_SOUND_BEBECHICK:	// 아기 꼬꼬
				if (chrAttackTarget && (MotionInfo->KeyCode == 'H' || MotionInfo->KeyCode == 'J'))
				{
					//  이펙트 정의 안함.(모션만 설정)
				}
				break;
			case snCHAR_SOUND_PAPACHICK:	// 아빠 꼬꼬
				if (chrAttackTarget && MotionInfo->KeyCode == 'H')
				{
					//  이펙트 정의 안함.(모션만 설정)
				}
				break;

				/////////////////////////////////////////////////////////////////////////////////////

			case snCHAR_SOUND_KELVEZU:
				if (chrAttackTarget) {

					if (MotionInfo->KeyCode != 'P') {
						ParkKelvezuNormal2(this);
						ParkKelvezuHit(chrAttackTarget);
					}
					else {
						ParkKelvezuNormal1(chrAttackTarget);
					}
				}
				break;

				////////////////////////////////////////////////////
				/*
				if (chrAttackTarget) {
				GetMoveLocation( 0 , 0, 54*fONE , 0, Angle.y , 0 );
				StartEffectMonster( pX+GeoResult_X, pY+48*fONE,pZ+GeoResult_Z, MONSTER_HULK_HIT1);
				}
				*/
			case snCHAR_SOUND_DARKPHALANX:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 70 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 42 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;
			case snCHAR_SOUND_BLOODYKNIGHT:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 70 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 42 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

			case snCHAR_SOUND_CHIMERA:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 70 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 42 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

			case snCHAR_SOUND_FIREWORM:
				if (chrAttackTarget) {
					ParkAssaParticle_FireWorm(chrAttackTarget, 0);
				}
				break;
			case snCHAR_SOUND_HELLHOUND:
				if (chrAttackTarget) {
					ParkAssaParticle_HellHoundNormal(chrAttackTarget);

					GetMoveLocation(0, 0, 70 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 42 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;
			case snCHAR_SOUND_DARKMAGE:
				if (chrAttackTarget) {
					ParkAssaParticle_DarkMageNormal(this, chrAttackTarget);
				}
				break;
			case snCHAR_SOUND_DARKGUARD:
				//활쏘는 다크가드
				if (chrAttackTarget) {
					if (CheckShootingTest_LastAttackTime(chrAttackTarget)) {
						ShootingPosi.x = pX;
						ShootingPosi.y = pY + 38 * fONE;
						ShootingPosi.z = pZ;
						GetRadian3D(pX, pY + 38 * fONE, pZ, chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ);
						ShootingAngle.x = GeoResult_X;
						ShootingAngle.y = GeoResult_Y;
						ShootingAngle.z = Angle.z;
						ShootingFlag = TRUE;
						ShootingCount = 0;
						dwActionItemCode = sinWS1;
					}
					else {
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			case snCHAR_SOUND_TEMPLEGUARD:
				if (MotionInfo->KeyCode != 'I') {
					AssaParticle_MonsterIronMorgonHit(this);
				}
				else {
					GetMoveLocation(0, 0, 54 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;
					AssaParticle_MonsterIronHit1(&pos);
				}
				break;

			case snCHAR_SOUND_SETO:
				if (chrAttackTarget) {
					GetMoveLocation(0, 24 * fONE, 24 * fONE, 0, Angle.y, 0);
					StartEffectMonsterDest(pX + GeoResult_X, pY + GeoResult_Y, pZ + GeoResult_Z,
						chrAttackTarget->pX, chrAttackTarget->pY + 20 * fONE, chrAttackTarget->pZ,
						MONSTER_PIGON_SHOT1);

					if (((dwPlayTime >> 4) & 1) == 0)
						SkillPlaySound(SKILL_SOUND_SKILL_FIREBALL1, pX, pY, pZ);
					else
						SkillPlaySound(SKILL_SOUND_SKILL_FIREBALL2, pX, pY, pZ);
				}
				break;

			case snCHAR_SOUND_KINGSPIDER:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 70 * fONE, 0, Angle.y, 0);
					StartEffectMonster(pX + GeoResult_X, pY + 42 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

				////////////////////////////////////////////////////

			case snCHAR_SOUND_NPC_MORIF:		//믹스장인 모리프
				if (chrAttackTarget) {

					GetMoveLocation(0, 0, 25 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;

					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;

					AssaParticle_ShelltomShot(&pos, &pos2, rand() % 3);
				}
				break;

			case snCHAR_SOUND_NPC_MOLLYWOLF:		//송편훔친늑대
				if (chrAttackTarget) {

					GetMoveLocation(0, 0, 25 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;

					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;

					AssaParticle_BamShot(&pos, &pos2);
				}
				break;

			case snCHAR_SOUND_WORLDCUP:				//월드컵 몬스터
				if (chrAttackTarget) {
					ParkAssaParticle_WorldCupMonsterAttack(this, chrAttackTarget);
				}
				break;

			case snCHAR_SOUND_S_F_ELEMENTAL:		//소환몹 화이어엘리멘탈
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 25 * fONE, 0, Angle.y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 32 * fONE;
					pos.z = pZ + GeoResult_Z;

					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;

					SkillArchMageFireElementalShot(&pos, &pos2);
				}
				break;

			case snCHAR_SOUND_S_METALGOLEM:		//소환몹 메탈고렘
				if (chrAttackTarget) {
					if (!smCharInfo.wPlayClass[1])
						GetMoveLocation(0, 0, 54 * fONE, 0, Angle.y, 0);
					else
						GetMoveLocation(0, 0, 54 * smCharInfo.wPlayClass[1], 0, Angle.y, 0);

					StartEffectMonster(pX + GeoResult_X, pY + 48 * fONE, pZ + GeoResult_Z, MONSTER_HULK_HIT1);
				}
				break;

			case snCHAR_SOUND_S_WOLVERLIN:		//소환몹 울버린
				if (chrAttackTarget) {
					if (!smCharInfo.wPlayClass[1])
						GetMoveLocation(0, 0, 50 * fONE, 0, Angle.y, 0);
					else
						GetMoveLocation(0, 0, 50 * smCharInfo.wPlayClass[1], 0, Angle.y, 0);

					x = pX + GeoResult_X;
					z = pZ + GeoResult_Z;
					y = pY + 18 * fONE;
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
					StartEffectMonster(x, y, z, MONSTER_PIGON_PARTICLE1);
				}
				break;

			case snCHAR_SOUND_NPC_SKILLMASTER:
				if (chrAttackTarget && GetAttackPoint(&x, &y, &z) == TRUE) {
					StartEffect(x, y, z, EFFECT_CRITICAL_HIT1);
					SetDynLight(x, y, z, 40, 0, 0, 0, 400);
				}
				break;

			case snCHAR_SOUND_NPC_MAGICMASTER:
				if (chrAttackTarget) {
					GetMoveLocation(0, 0, 25 * fONE, 0, Angle.y, 0);
					StartEffectMonsterDest(pX + GeoResult_X, pY + 32 * fONE, pZ + GeoResult_Z,
						chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
						MONSTER_IMP_SHOT1);
				}
				break;

			case snCHAR_SOUND_CASTLE_CRYSTAL_R:	//빨간 크리스탈 타워
				if (chrAttackTarget) {
					y = GetRadian2D(pX, pZ, chrAttackTarget->pX, chrAttackTarget->pZ);
					GetMoveLocation(0, 0, 16 * fONE, 0, y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 136 * fONE;
					pos.z = pZ + GeoResult_Z;
					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;
					AssaParticle_FireShot(&pos, &pos2);

					if ((rand() % 2) == 0)
						SkillPlaySound(SKILL_SOUND_SKILL_FIREBOLT1, pos.x, pos.y, pos.z);			//스킬 효과음
					else
						SkillPlaySound(SKILL_SOUND_SKILL_FIREBOLT2, pos.x, pos.y, pos.z);			//스킬 효과음

				}
				break;

			case snCHAR_SOUND_CASTLE_CRYSTAL_G:	//그린 크리스탈 타워
				if (chrAttackTarget) {
					y = GetRadian2D(pX, pZ, chrAttackTarget->pX, chrAttackTarget->pZ);
					GetMoveLocation(0, 0, 16 * fONE, 0, y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 136 * fONE;
					pos.z = pZ + GeoResult_Z;
					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;
					AssaParticle_LightShot(&pos, &pos2);

					if ((rand() % 2) == 0)
						SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_LIGHTNING1, pos.x, pos.y, pos.z);			//스킬 효과음
					else
						SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_LIGHTNING2, pos.x, pos.y, pos.z);			//스킬 효과음
				}
				break;

			case snCHAR_SOUND_CASTLE_CRYSTAL_B:	//파랑 크리스탈 타워
				if (chrAttackTarget) {
					y = GetRadian2D(pX, pZ, chrAttackTarget->pX, chrAttackTarget->pZ);
					GetMoveLocation(0, 0, 16 * fONE, 0, y, 0);
					pos.x = pX + GeoResult_X;
					pos.y = pY + GeoResult_Y + 136 * fONE;
					pos.z = pZ + GeoResult_Z;
					pos2.x = chrAttackTarget->pX;
					pos2.y = chrAttackTarget->pY + 12 * fONE;
					pos2.z = chrAttackTarget->pZ;
					AssaParticle_IceShot(&pos, &pos2);

					if ((rand() % 2) == 0)
						SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_ICE1, pos.x, pos.y, pos.z);			//스킬 효과음
					else
						SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_ICE2, pos.x, pos.y, pos.z);			//스킬 효과음

				}
				break;

			case snCHAR_SOUND_CASTLE_SOLDER_A:
			case snCHAR_SOUND_CASTLE_SOLDER_B:
			case snCHAR_SOUND_CASTLE_SOLDER_C:
				if (chrAttackTarget && GetAttackPoint(&x, &y, &z) == TRUE) {
					StartEffect(x, y, z, EFFECT_CRITICAL_HIT1);
					SetDynLight(x, y, z, 40, 0, 0, 0, 400);
				}
				break;
			case snCHAR_SOUND_REVIVED_ARCHER:
				if (chrAttackTarget)
				{
					if (CheckShootingTest_LastAttackTime(chrAttackTarget))
					{
						ShootingPosi.x = pX;
						ShootingPosi.y = pY + 38 * fONE;
						ShootingPosi.z = pZ;
						GetRadian3D(pX, pY + 38 * fONE, pZ, chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ);
						ShootingAngle.x = GeoResult_X;
						ShootingAngle.y = GeoResult_Y;
						ShootingAngle.z = Angle.z;
						ShootingFlag = TRUE;
						ShootingCount = 0;
						dwActionItemCode = sinWS1;
					}
					else
					{
						ResetAttackTrans();		//AttackTrans.code = 0;
					}
				}
				break;

			}

			if (this != lpCurPlayer) {
				PlayAttack();									//공격 적용
			}
			if (smCharInfo.State != smCHAR_STATE_USER && PkMode_CharState != smCHAR_STATE_USER) return TRUE;

			if (!ShootingMode) {
				if (GetAttackPoint(&x, &y, &z) == TRUE) {
					if (WeaponEffect) {
						pos.x = x;
						pos.y = y;
						pos.z = z;

						switch (WeaponEffect) {
						case (sITEMINFO_LIGHTING + 1) :
							AssaParticle_LightHit1(&pos);
							SetDynLight(x, y, z, 0, 0, 100, 0, 200);
							if ((rand() % 2) == 0)
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_LIGHTNING1, pX, pY, pZ);
							else
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_LIGHTNING2, pX, pY, pZ);

							break;
						case (sITEMINFO_FIRE + 1) :
							AssaParticle_FireHit1(&pos);
							SetDynLight(x, y, z, 100, 0, 0, 0, 200);
							if ((rand() % 2) == 0)
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_FIRE1, pX, pY, pZ);
							else
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_FIRE2, pX, pY, pZ);
							break;
						case (sITEMINFO_ICE + 1) :
							AssaParticle_IceHit1(&pos);
							SetDynLight(x, y, z, 0, 0, 100, 0, 200);
							if ((rand() % 2) == 0)
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE1, pX, pY, pZ);
							else
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE2, pX, pY, pZ);
							break;
						}
					}
					else {
						if (dwActionItemCode) {		//HvRightHand.Model ) {
							// 도구 공격
							if (AttackCritcal == TRUE || AttackEffect) {
								StartEffect(x, y, z, EFFECT_CRITICAL_HIT1);
								SetDynLight(x, y, z, 100, 0, 0, 0, 400);
							}
							else {
								StartEffect(x, y, z, EFFECT_NORMAL_HIT1);
								SetDynLight(x, y, z, 40, 0, 0, 0, 400);
							}

						}
						else {
							StartEffect(x, y, z, EFFECT_NORMAL_HIT1);
						}

						if (dwForceOrbTime>dwPlayTime) {		//포스오브 공격 이펙트
							pos.x = x;
							pos.y = y;
							pos.z = z;

							AssaParticle_ShelltomWeaponHit(&pos);
						}
					}
				}
			}
			else {
				//발사형 공격
				wp = (dwActionItemCode&sinITEM_MASK2);
				if (!shootFlag && chrAttackTarget) {
					GetAttackPoint(&x, &y, &z);

					if (wp == sinWS1 || wp == sinWT1) {


						if (smCharInfo.JOB_CODE == JOBCODE_ATALANTA &&
							(dwDispAppSkill&SKILL_APPMASK_GODLY_SHIELD) && wp == sinWT1) {
							//프로스트 제블린 스킬 이펙트 (아탈란타)
							pos.x = x;
							pos.y = y;
							pos.z = z;
							pos2.x = chrAttackTarget->pX;
							pos2.y = chrAttackTarget->pY + 24 * fONE;
							pos2.z = chrAttackTarget->pZ;
							SkillFrostJavelin(&pos, &pos2);

							if ((rand() % 2) == 0)
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE1, pX, pY, pZ);			//스킬 효과음
							else
								SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE2, pX, pY, pZ);			//스킬 효과음

							return TRUE;
						}

						ShootingPosi.x = x;
						ShootingPosi.y = y;
						ShootingPosi.z = z;

						if (chrAttackTarget) {
							GetRadian3D(x, y, z, chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ);
							ShootingAngle.x = GeoResult_X;
							ShootingAngle.y = GeoResult_Y;
							ShootingAngle.z = Angle.z;
						}
						else {
							ShootingAngle.x = Angle.x;
							ShootingAngle.y = Angle.y;
							ShootingAngle.z = Angle.z;
						}

						ShootingCount = 0;
						ShootingFlag = TRUE;

						if (AttackSkil)
							ShootingKind = AttackSkil & 0xFF;
						else
							ShootingKind = TRUE;

					}

					if (wp == sinWM1 || wp == sinWN1) {
						//마법 지팡이

						if (WeaponEffect) {
							switch (WeaponEffect) {
							case (sITEMINFO_LIGHTING + 1) :
								pos.x = x;
								pos.y = y;
								pos.z = z;
								pos2.x = chrAttackTarget->pX;
								pos2.y = chrAttackTarget->pY + 24 * fONE;
								pos2.z = chrAttackTarget->pZ;
								AssaParticle_LightShot(&pos, &pos2);
								if ((rand() % 2) == 0)
									SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_LIGHTNING1, pX, pY, pZ);			//스킬 효과음
								else
									SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_LIGHTNING2, pX, pY, pZ);			//스킬 효과음
								break;
							case (sITEMINFO_FIRE + 1) :
								pos.x = x;
								pos.y = y;
								pos.z = z;
								pos2.x = chrAttackTarget->pX;
								pos2.y = chrAttackTarget->pY + 24 * fONE;
								pos2.z = chrAttackTarget->pZ;
								AssaParticle_FireShot(&pos, &pos2);
								if ((rand() % 2) == 0)
									SkillPlaySound(SKILL_SOUND_SKILL_FIREBOLT1, pX, pY, pZ);			//스킬 효과음
								else
									SkillPlaySound(SKILL_SOUND_SKILL_FIREBOLT2, pX, pY, pZ);			//스킬 효과음
								break;
							case (sITEMINFO_ICE + 1) :
								pos.x = x;
								pos.y = y;
								pos.z = z;
								pos2.x = chrAttackTarget->pX;
								pos2.y = chrAttackTarget->pY + 24 * fONE;
								pos2.z = chrAttackTarget->pZ;
								AssaParticle_IceShot(&pos, &pos2);
								if ((rand() % 2) == 0)
									SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_ICE1, pX, pY, pZ);			//스킬 효과음
								else
									SkillPlaySound(SKILL_SOUND_SKILL_ENCHANTWEAPON_MAGIC_ICE2, pX, pY, pZ);			//스킬 효과음
								break;
							}
						}
						else {
							//임프 화이어볼
							StartEffectMonsterDest(x, y, z,
								chrAttackTarget->pX, chrAttackTarget->pY + 24 * fONE, chrAttackTarget->pZ,
								MONSTER_IMP_SHOT1);
						}
					}

				}
			}
		}
	}

	return TRUE;
}

