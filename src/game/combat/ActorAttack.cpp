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

int GetResistancePower( int power , int ResCode )
{
	int rs,result;

	rs = lpCurPlayer->smCharInfo.Resistance[ResCode];

	if ( rs<0 ) rs = 0;
	if ( rs>=100 ) rs=100;
	rs = 100-rs;

	result = (power*rs)/100;

	if ( result<=0 ) result=4;

	return result;
}

int smCHAR::CheckShootingTest_LastAttackTime( smCHAR *lpChar )
{
	if ( dwLastRecvAttackTime<dwPlayTime && (dwLastRecvAttackTime+2000)>dwPlayTime ) 
		return TRUE;

	return CheckShootingTest(lpChar);
}

int smCHAR::CheckShootingTest(smCHAR *lpChrTarget)
{
//	POINT3D Posi;
	int x,y,z;
	int he;//,hy;
	int step;
	int cnt;

	int angX,angY;
	int	SucessCnt;

	if ( lpChrTarget->smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_TOWER_B ) 	//발할라타워 제외
		return TRUE;

	GetRadian3D( pX,pY,pZ , lpChrTarget->pX,lpChrTarget->pY,lpChrTarget->pZ );
	angX = GeoResult_X;
	angY = GeoResult_Y;

	ShootingPosi.x = pX;
	ShootingPosi.y = pY+34*fONE;
	ShootingPosi.z = pZ;
	
	ShootingAngle.x = angX;
	ShootingAngle.y = angY;
	ShootingAngle.z = 0;

	SucessCnt = 0;

	step = 16*fONE;

	GetMoveLocation( 0, 0, step, angX, angY, 0 );

	for ( cnt=0;cnt<40;cnt++ ) {
		ShootingPosi.x += GeoResult_X;
		ShootingPosi.y += GeoResult_Y;
		ShootingPosi.z += GeoResult_Z;

		he = TRUE;

		//지정된 방향의 거리를 잇는 선분에 폴리건이 충돌하는지 확인 
		
		if ( lpStage ) {
			he = lpStage->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );
		}
		else {
			if ( smGameStage[0] ) {
				he = smGameStage[0]->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );	
			}

			if ( he==TRUE && smGameStage[1] ) {
				he = smGameStage[1]->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );
			}
		}

		if ( chrAttackTarget ) {

			x = abs( ShootingPosi.x-lpChrTarget->pX );
			z = abs( ShootingPosi.z-lpChrTarget->pZ );
			y = abs( ShootingPosi.y-lpChrTarget->pY );

			if ( x<48*fONE && z<48*fONE && y<64*fONE && !SucessCnt ) {
				//return TRUE;
				SucessCnt = cnt+2;
			}
		}

		if ( SucessCnt && SucessCnt<cnt ) 
			return TRUE;


		if ( he==FALSE ) 
			return FALSE;


	}

	return TRUE;


}

int smCHAR::ShootingMain()
{

	POINT3D Posi,pos;
	int x,y,z;
	int he;//,hy;
	int ShootSize;
	int step;
	int r,g,b;
	int EffectFlag;

	he = CLIP_OUT;
	EffectFlag = 0;

	ShootSize = 512;

//	step = 1*fONE;
	if ( (dwActionItemCode&sinITEM_MASK2)==sinWS1 )
		step = 8*fONE;				//화살
	else
		step = 6*fONE;				//창이나 기타 던지는 무기

	Posi.x = x = ShootingPosi.x;
	Posi.y = y = ShootingPosi.y;
	Posi.z = z = ShootingPosi.z;

	GetMoveLocation( 0, 0, step, ShootingAngle.x, ShootingAngle.y, ShootingAngle.z );
	ShootingPosi.x += GeoResult_X;
	ShootingPosi.y += GeoResult_Y;
	ShootingPosi.z += GeoResult_Z;

	if ( smCharInfo.State==smCHAR_STATE_USER ) {

		if (dwActionItemCode==HvRightHand.dwItemCode ) {
			if ( HvRightHand.Model && HvRightHand.ColorBlink && !HvRightHand.EffectKind ) {

				r = (HvRightHand.sColors[SMC_R]>>1)+128;
				g = (HvRightHand.sColors[SMC_G]>>1)+128;
				b = (HvRightHand.sColors[SMC_B]>>1)+128;

				StartEffect( ShootingPosi.x,ShootingPosi.y,ShootingPosi.z,
					r,g,b,255, EFFECT_PARTICLE_BOW1 );

				EffectFlag++;
			}
		}
		if (dwActionItemCode==HvLeftHand.dwItemCode ) {
			if ( HvLeftHand.Model && HvLeftHand.ColorBlink && !HvLeftHand.EffectKind ) {

				r = (HvLeftHand.sColors[SMC_R]>>1)+128;
				g = (HvLeftHand.sColors[SMC_G]>>1)+128;
				b = (HvLeftHand.sColors[SMC_B]>>1)+128;

				StartEffect( ShootingPosi.x,ShootingPosi.y,ShootingPosi.z,
					r,g,b,255, EFFECT_PARTICLE_BOW1 );

				EffectFlag++;
			}
		}

		switch( ShootingKind ) {
		case SKILL_PLAY_FARINA:
			//파리나 이팩트
			sinEffect_Farina_Particle(&ShootingPosi);
			break;
		}
	}

//	y += fONE* ;
/*
		he = TRUE;

		//지정된 방향의 거리를 잇는 선분에 폴리건이 충돌하는지 확인 
		
		if ( lpStage ) {
			he = lpStage->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );
		}
		else {
			if ( smGameStage[0] ) {
				he = smGameStage[0]->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );	
			}

			if ( he==TRUE && smGameStage[1] ) {
				he = smGameStage[1]->CheckVecImpact( &ShootingPosi, &ShootingAngle , step );
			}
		}
*/
		if ( ShootingCount>60*2 ) { //|| he==FALSE  ) {
			ShootingFlag=FALSE;
		}

	ShootingCount ++;

	if ( ShootingFlag>1 && chrAttackTarget ) {
		ShootingFlag++;
		if ( ShootingFlag>8 ) ShootingFlag = FALSE;

		if ( EffectFlag ) {
			StartEffect( chrAttackTarget->pX,ShootingPosi.y,chrAttackTarget->pZ,
				r,g,b,255, EFFECT_PARTICLE_BOW1 );
		}
		return TRUE;
	}

	if ( ShootingFlag==1 && chrAttackTarget && AttackCritcal>=0 ) {

		x = abs( ShootingPosi.x-chrAttackTarget->pX );
		z = abs( ShootingPosi.z-chrAttackTarget->pZ );
		y = abs( ShootingPosi.y-chrAttackTarget->pY );

		if ( x<64*fONE && z<64*fONE && y<80*fONE ) {
			ShootingFlag++;


			if ( ShootingKind==SKILL_PLAY_FARINA ) {
				//파리나 이팩트
				Posi.x = chrAttackTarget->pX;
				Posi.y = chrAttackTarget->pY+22*fONE;
				Posi.z = chrAttackTarget->pZ;
				sinEffect_SkillHit( SKILL_FARINA ,  &Posi );
				SetDynLight( chrAttackTarget->pX,chrAttackTarget->pY+22*fONE,chrAttackTarget->pZ , 100, 0,0,0, 400 );
				PlayWaponSoundDirect( chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ , 16 );	//크리티컬 
			}
			else {
				if ( WeaponEffect ) {
					pos.x = chrAttackTarget->pX;
					pos.y = chrAttackTarget->pY+22*fONE;
					pos.z = chrAttackTarget->pZ;

					switch( WeaponEffect ) {
						case (sITEMINFO_LIGHTING+1):
							AssaParticle_LightHit1( &pos );
							SetDynLight( x,y,z , 0,0,100,0, 400 );
							if ( (rand()%2)==0 ) 
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_LIGHTNING1	 , pX,pY,pZ );
							else
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_LIGHTNING2	 , pX,pY,pZ );
							break;
						case (sITEMINFO_FIRE+1):
							AssaParticle_FireHit1( &pos );
							SetDynLight( x,y,z , 100, 0,0,0, 400 );
							if ( (rand()%2)==0 ) 
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_FIRE1	 , pX,pY,pZ );
							else
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_FIRE2	 , pX,pY,pZ );
							break;
						case (sITEMINFO_ICE+1):
							AssaParticle_IceHit1( &pos );
							SetDynLight( x,y,z , 0,0,100,0, 400 );
							if ( (rand()%2)==0 ) 
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE1	 , pX,pY,pZ );
							else
								SkillPlaySound( SKILL_SOUND_SKILL_ENCHANTWEAPON_ICE2	 , pX,pY,pZ );
							break;
					}
				}
				else {
					// 도구 공격
					if ( AttackCritcal ) {
						StartEffect( chrAttackTarget->pX,chrAttackTarget->pY+22*fONE,chrAttackTarget->pZ , EFFECT_CRITICAL_HIT1 );
						SetDynLight( chrAttackTarget->pX,chrAttackTarget->pY+22*fONE,chrAttackTarget->pZ , 100, 0,0,0, 400 );
						PlayWaponSoundDirect( chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ , 16 );	//크리티컬 
					}
					else {
						StartEffect( chrAttackTarget->pX,chrAttackTarget->pY+22*fONE,chrAttackTarget->pZ , EFFECT_NORMAL_HIT1 );
						SetDynLight( chrAttackTarget->pX,chrAttackTarget->pY+22*fONE,chrAttackTarget->pZ , 40, 0,0,0, 400 );
					}

					if ( dwForceOrbTime>dwPlayTime ) {		//포스오브 공격 이펙트
						pos.x = chrAttackTarget->pX;
						pos.y = chrAttackTarget->pY+22*fONE;
						pos.z = chrAttackTarget->pZ;

						AssaParticle_ShelltomWeaponHit(&pos);
					}

				}
			}
			//공격소리
			//PlayWav( 9 , 0 , 300 , 2205 );
			PlayWaponSoundDirect( chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ , 14 );	//펀치소리

			//경험치 일부 상승
			if ( this==lpCurPlayer && AttackExp>0 ) {
				//AddExp( AttackExp );
				//SetTotalAddExp( AttackExp );			//경험치 증가 기록
				AttackExp = 0;
			}

		}

	}

	return TRUE;
}

int smCHAR::PlayAttack( int EventFlag )
{
	int cnt,len,act;
	int block,ChanceBlock;
	smCHAR *lpChar;
	int	HolyBody_Undead = 0;
	int x,y,z;
	POINT3D	Pos1;//,Pos2;
	int temp;
	int Param1,Param2;
	int	bStunCount;


	TRANS_ATTACKDATA	*lpTransAttackData;

		lpTransAttackData = &AttackTrans;

		XorAttackTrans();

		if ( !lpTransAttackData->code || ( RestartPlayCount>0 && RestartPlayCount<1000 ) || 
			( UseEtherCoreCode && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_EAT )) {
				//ResetAttackTrans();//lpTransAttackData->code = 0;
				AttackTrans.code = GetAttackTrans_XorCode();
				if ( RestartPlayCount ) Ptect_IncAttackCount(0);
				return FALSE;
			}

		if ( lpTransAttackData->dwDamageChkSum!=dm_GetDamgeChkSum_S2V(lpTransAttackData) ) {	//코드 검사 오류
			ResetAttackTrans();
			SendSetHackUser3( 8580 , lpTransAttackData->Power , 0 );
			return FALSE;
		}

		Ptect_IncAttackCount( -1 );

		if ( lpCurPlayer->MotionInfo->State != CHRMOTION_STATE_DEAD && DisplayFlag ) {
			len = GetDistanceDbl( lpCurPlayer->pX , lpCurPlayer->pZ , pX, pZ );
			cnt = GetDistanceDbl( lpCurPlayer->pX , lpCurPlayer->pZ , lpTransAttackData->x, lpTransAttackData->z );

			if ( smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER ) {
				len=0;			//PK 모드
				cnt = 0;
			}

			if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_FIGON || smCharInfo.dwCharSoundCode==snCHAR_SOUND_WEB ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SKELETONRANGE || smCharInfo.dwCharSoundCode==snCHAR_SOUND_IMP || 
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SCORPION ||
				
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_NAZ ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_NAZSENIOR || // 박재원 - 끝없는 탑 3층(신규필드 몬스터)
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SHADOW ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_BEEDOG ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_MUTANTTREE ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SUCCUBUS ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_BERSERKER ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_STYGIANLORD ||	

				smCharInfo.dwCharSoundCode==snCHAR_SOUND_AVELIN_ARCHER ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_AVELIN_QUEEN ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_DMACHINE ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SADNESS ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_RUNICGUARDIAN ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_HYPERMACHINE ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_TURTLE_CANNON ||


				smCharInfo.dwCharSoundCode==snCHAR_SOUND_FROZEN ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CHAOSCARA ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_HESTIAN ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_COLDEYE ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_M_LORD ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ||

				smCharInfo.dwCharSoundCode==snCHAR_SOUND_DARKGUARD ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_DARKMAGE ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_FIREWORM ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_SETO ||

				smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_MAGICMASTER ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_SKILLMASTER ||

				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_R ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_G ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_B ||
				
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_GOBLINSHAMAN || // 박재원 - 저주받은 신전 3층(신규필드 몬스터) - 고블린샤먼

				lpTransAttackData->AttackState==0x80						//스킬공격
				) {
				//원거리 공격
				if ( len<(460*460) ) len = 0;

				cnt = 0;

				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_WEB ) {
					lpCurPlayer->PlaySlowCount = 70*2;			//2초동안 느리게 움직임
					lpCurPlayer->PlaySlowSpeed = 180;
				}
				if ( !EventFlag ) { //&& !dwAttackPlayTime ) {	
					dwAttackPlayTime = dwPlayTime+1100;
					XorAttackTrans();
					return TRUE;
				}
			}

			if ( lpTransAttackData->sRating[0]<0 ) {
				Param1 = -lpTransAttackData->sRating[0];
				Param2 = lpTransAttackData->sRating[1];
				lpTransAttackData->sRating[0]= 0;
				lpTransAttackData->sRating[1]= 0;
			}
			else {
				Param1 = 0;
				Param2 = 0;
			}


			//주인공 몬스터 스킨일 경우
			if ( lpCurPlayer->smCharInfo.State==smCHAR_STATE_ENEMY ) act = 1;
			else act = 0;

			if ( lpTransAttackData->AttackState==0x80 ) {
				x = (lpTransAttackData->x-lpCurPlayer->pX)>>FLOATNS;
				y = (lpTransAttackData->y-lpCurPlayer->pY)>>FLOATNS;
				z = (lpTransAttackData->z-lpCurPlayer->pZ)>>FLOATNS;
				if ( (x*x+y*y+z*z)>(140*140) ) {
					cnt = lpTransAttackData->AttackSize;
				}
				act=1;			//몬스터의 스킬공격 ( 명중 100% )
			}

			Record_RecvDamageCount++;			//데미지 카운터

			if ( cnt<lpTransAttackData->AttackSize && sinGetLife()>0 && ( len<(330*330) || act ) && DisplayAlpha==0 ) {
/*
				lpChar = 0;

				//공격한 상대방을 찾아 방향을 바꾼다
				for( cnt=0;cnt<OTHER_PLAYER_MAX;cnt++ ) {
					if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial==lpTransAttackData->dwDestObjectSerial ) {
						lpChar = &chrOtherPlayer[cnt];
						break;
					}
				}
*/

				lpChar = this;

				block = FALSE;

				if ( lpChar ) 
				{
					if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_ARCHER ) {			//아처
						cnt = cSkill.GetSkillPoint( SKILL_EVASION_MASTERY );			//추가 회피 마스터리
						if ( cnt>0 && cnt<=10 ) {
							cnt = Evasion_Mastery_AddPercent[ cnt-1 ];
							if ( cnt<=26 ) { // 장별 - 스킬밸런스 조정(10.08.10)
								if ( (rand()%100)<=cnt ) {
									//추가회피 성공
									cInterFace.SetStringEffect(HA_EVASION);
									block = 100;
									Record_BlockCount++;
								}
							}
						}
					}

					if ( !block ) {
						cnt = AssassinExtraEvasion();
						if ( cnt>0 && (rand()%100)<cnt ) {
							cInterFace.SetStringEffect(HA_EVASION);
							block = 100;
							Record_BlockCount++;
						}
					}

					if ( lpCurPlayer->smCharInfo.Chance_Block ) {
						ChanceBlock = sinGetBlockRating( lpChar->smCharInfo.Level );

						if ( (lpCurPlayer->HvLeftHand.dwItemCode&sinITEM_MASK2)==sinDS1 ) {
							if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_MECHANICIAN && (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_EXTREME_SHIELD)!=0 ) {		//익스트림 쉴드
								ChanceBlock+=(lpTransAttackData->AttackState>>16);
							}
							if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_KNIGHT && (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_SPARK_SHIELD)!=0 ) {		//익스트림 쉴드
								ChanceBlock+=(lpTransAttackData->AttackState>>(16+8));
							}
							if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_KNIGHT && (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_GODLY_SHIELD)!=0 ) {		//가들리 쉴드
								cnt = cSkill.GetSkillPoint( SKILL_DIVINE_INHALATION );		//디바인 쉴드 인계
								if ( cnt>0 && D_Inhalation_Block[cnt-1]<=10 ) {
									ChanceBlock+=D_Inhalation_Block[cnt-1];
								}
							}
							if ( ChanceBlock>50 ) ChanceBlock=50;
						}
					}
					else 
						ChanceBlock = 0;

					if ( (rand()%100)<ChanceBlock ) {
						//블럭성공
						cInterFace.SetStringEffect(HA_BLOCK);
						block = TRUE;
						Record_BlockCount++;

						if ( abs(lpChar->smCharInfo.Level-lpCurPlayer->smCharInfo.Level)<=AGING_SUB_LEVEL ) {
							//레벨 7차이 이하는 에이징 적용
							sinCheckAgingLevel( SIN_AGING_BLOCK , false);
						}

						if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_SPARK_SHIELD) && lpChar ) {

							if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_MECHANICIAN ) {
								//스파크 쉴드 적용
								dm_SendTransDamage( lpChar , 0,0,0,0, SKILL_PLAY_SPARK_SHIELD|0x100 , FALSE );
								/*
								//스파크 쉴드
								if ( lpCurPlayer->HvLeftHand.Model ) {
									if ( lpCurPlayer->GetToolBipPoint( &lpCurPlayer->HvLeftHand , &x,&y,&z ) ) {

										Pos1.x = x;//lpCurPlayer->pX;
										Pos1.y = y;//lpCurPlayer->pY;
										Pos1.z = z;//lpCurPlayer->pZ;

										Pos2.x = lpChar->pX;
										Pos2.y = lpChar->pY+24*fONE;
										Pos2.z = lpChar->pZ;

										AssaParticle_SparkShieldDefence( &Pos1 , &Pos2 );
										SkillPlaySound( SKILL_SOUND_SKILL_SPARK2	 , lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ );
									}
								}
								*/
							}
							//디바인 인홀레이션
							if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_KNIGHT ) {
								cnt = (lpTransAttackData->AttackState>>16)&0xFF;
								if ( cnt>0 ) {
									sinSetLife((sinGetLife()+cnt));
									ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화

									if ( lpCurPlayer->HvLeftHand.Model ) {
										if ( lpCurPlayer->GetToolBipPoint( &lpCurPlayer->HvLeftHand , &x,&y,&z ) ) {
											Pos1.x = x;
											Pos1.y = y;
											Pos1.z = z;

											AssaParticle_DivineInhalationDefence( &Pos1 );
										}
									}
								}
							}
						}
					}
				}

				//블럭율 계산
				if ( lpChar && ( !block || act ) ) { 

					//방어율 계산
					//cnt = GetPlayDefence( &smCharInfo , &lpCurPlayer->smCharInfo );
					if ( sizeof(TRANS_ATTACKDATA)==lpTransAttackData->size )
						cnt = sinGetMonsterAccuracy( lpTransAttackData->sRating[0] , lpTransAttackData->sRating[1] );
					else
						cnt = sinGetMonsterAccuracy( smCharInfo.Level , smCharInfo.Attack_Rating );

					if ( dmAttackCount<2 ) cnt<<=2;			//공격을 안할시에는 방어률 절반

					//cnt = 100;
					if ( (rand()%100)<=cnt || act ) {	

						cnt = lpTransAttackData->Power;

						if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_HOLY_BODY) ) {
							if ( smCharInfo.Brood==smCHAR_MONSTER_UNDEAD ) {
								//홀리 바디 스킬 적용 ( 언데드만 적용 )
								//cnt -= (cnt*HolyBody_Absorb[DispApp_SkillPoint-1])/100;
								HolyBody_Undead = TRUE;
							}
						}

						if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_MAGICIAN ) {
							//에너지 쉴드 적용 확인
							temp = lpTransAttackData->AttackState>>16;
							if ( temp>0 ) {
								AssaParticle_EnergyShieldDefence( lpCurPlayer );
								temp = sinGetMana()-temp;
								if ( temp<0 ) temp = 0;
								sinSetMana( temp );
								ResetEnergyGraph( 1 );						//에너지 그래프 첵크 초기화
							}
						}

						if ( lpCurPlayer->smCharInfo.JOB_CODE==JOBCODE_PRIESTESS ) {
							//서몬 무스펠
							if ( lpChar->smCharInfo.Brood==smCHAR_MONSTER_UNDEAD && (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_GODLY_SHIELD)!=0 ) {
								temp = lpTransAttackData->AttackState>>16;
								if ( temp>0 ) {
									temp = sinGetLife()+temp;
									sinSetLife( temp );
									ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
								}
							}
						}

						bStunCount = lpCurPlayer->PlayStunCount;
						lpCurPlayer->PlayStunCount = 0;

						/////////////////// PKMODE ///////////////////
						switch( Param1 ) {
							case SKILL_PLAY_ROAR:
							case SKILL_PLAY_SHIELD_STRIKE:
								if ( !bStunCount ) {
									lpCurPlayer->PlayStunCount = GetResistancePower( Param2*70 , sITEMINFO_BIONIC );
									AssaParticle_Stune( lpCurPlayer , Param2+1 );
								}
								break;
							case SKILL_PLAY_GROUND_PIKE:
								lpCurPlayer->PlaySlowCount = GetResistancePower( Param2*70 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = 180;
								lpCurPlayer->AttackIce = 1;
								break;
							case SKILL_PLAY_GLACIAL_SPIKE:
							case SKILL_PLAY_ICE_CRYSTAL:		//공성 얼음탑
								lpCurPlayer->PlaySlowCount = GetResistancePower( Param2*70 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = 200;
								lpCurPlayer->AttackIce = 1;
								break;
							case SKILL_PLAY_DISTORTION:
								lpCurPlayer->PlaySlowCount = Param2*70;
								lpCurPlayer->PlaySlowSpeed = 210;
								lpCurPlayer->PlayDistortion = lpCurPlayer->PlaySlowCount;
								lpCurPlayer->AttackIce = 0;
								break;
							case SKILL_PLAY_ENCHANT_WEAPON:
								lpCurPlayer->PlaySlowCount = GetResistancePower( 100 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = Param2*70;
								lpCurPlayer->AttackIce = 1;
								break;
							case SKILL_PLAY_DANCING_SWORD:
								lpCurPlayer->PlaySlowCount = GetResistancePower( 140 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = Param2*70;
								lpCurPlayer->AttackIce = 1;
								break;
							case SKILL_PLAY_FROST_JAVELIN:
								lpCurPlayer->PlaySlowCount = GetResistancePower( 210 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = Param2*70;
								lpCurPlayer->AttackIce = 1;
								break;
							case SKILL_PLAY_FIRE_CRYSTAL:		//공성 불탑
								cnt = GetResistancePower( cnt , sITEMINFO_FIRE );
								break;
							case SKILL_PLAY_LIGHTNING_CRYSTAL:	//공성 전기탑
								if ( !bStunCount ) {
									lpCurPlayer->PlayStunCount = GetResistancePower( Param2*70 , sITEMINFO_LIGHTING );
									AssaParticle_Stune( lpCurPlayer , Param2+1 );
								}
								break;
						}


						switch( smCharInfo.dwCharSoundCode ) {
						case snCHAR_SOUND_COLDEYE:
						case snCHAR_SOUND_FROZEN:
						//case snCHAR_SOUND_ICEGOLEM:
							if ( (lpTransAttackData->AttackState&0xFF)==0x80 )						//스킬공격
								lpCurPlayer->PlaySlowCount = GetResistancePower( 70*4 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = 200;
								lpCurPlayer->AttackIce = 1;
							break;
						case snCHAR_SOUND_FROST:
						case snCHAR_SOUND_DEATHKNIGHT:
							if ( (lpTransAttackData->AttackState&0xFF)==0x80 )						//스킬공격
								lpCurPlayer->PlaySlowCount = GetResistancePower( 70*6 , sITEMINFO_ICE );
								lpCurPlayer->PlaySlowSpeed = 200;
								lpCurPlayer->AttackIce = 1;
							break;

						case snCHAR_SOUND_CHAOSCARA:
						case snCHAR_SOUND_HESTIAN:
							//카오스카라 스킬
							if ( Param1==SKILL_PLAY_CHAOSCARA_VAMP && LastSkillParam ) {
								sinSetMana( sinGetMana()-cnt );
							}
							break;

						case snCHAR_SOUND_STINGRAY:
							if (chrAttackTarget && (lpTransAttackData->AttackState&0xFF)==0x80 )	{					//스킬공격
								ParkAssaParticle_Posion( chrAttackTarget , STINGRAY_POSION_TIME );		// 독걸린거 표현	(캐릭터)
								if ( chrAttackTarget==lpCurPlayer ) {
									len = GetResistancePower( 70*STINGRAY_POSION_TIME , sITEMINFO_POISON );
									lpCurPlayer->PlayPoison[0] = 1;
									lpCurPlayer->PlayPoison[1] = len;
								}
							}
							break;

						case snCHAR_SOUND_KINGBAT: // 박재원 - 저주받은 신전 3층(신규필드 몬스터) - 킹뱃
							ParkAssaParticle_Posion( chrAttackTarget , STINGRAY_POSION_TIME );		// 독걸린거 표현	(캐릭터)
							if ( chrAttackTarget==lpCurPlayer ) {
								len = GetResistancePower( 70*STINGRAY_POSION_TIME , sITEMINFO_POISON );
								lpCurPlayer->PlayPoison[0] = 1;
								lpCurPlayer->PlayPoison[1] = len;
							}
							break;

						case snCHAR_SOUND_DEVIL_BIRD:
							if (chrAttackTarget ) {
								ParkDevilBirdAttackNormal( chrAttackTarget );
							}
							break;

							/////////////////////////

						case snCHAR_SOUND_BLOODYKNIGHT:
							if (chrAttackTarget && (lpTransAttackData->AttackState&0xFF)==0x80 )	{					//스킬공격
								ParkAssaParticle_BloodySkillStun(chrAttackTarget);
								lpCurPlayer->PlayStunCount = 70*3;
							}
							break;
						case snCHAR_SOUND_HELLHOUND:
							if (chrAttackTarget && (lpTransAttackData->AttackState&0xFF)==0x80 )	{					//스킬공격
								ParkAssaParticle_HellHoundSkillTaget(chrAttackTarget);
							}
							break;
						case snCHAR_SOUND_CHIMERA:
							if (chrAttackTarget && (lpTransAttackData->AttackState&0xFF)==0x80 )	{					//스킬공격
								lpCurPlayer->PlayStunCount = 70*3;
							}
							break;


						}


						//////////////////////////////////////////////

						//흡수율 계산
						if ( PkMode_CharState==smCHAR_STATE_USER )
							cnt = (cnt - ((lpCurPlayer->smCharInfo.Absorption*PKMODE_ABSORB)/100));
						else
							cnt = (cnt - lpCurPlayer->smCharInfo.Absorption);
/*
						if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_HOLY_BODY) ) {
							if ( smCharInfo.Brood==smCHAR_MONSTER_UNDEAD ) {
								//홀리 바디 스킬 적용 ( 언데드만 적용 )
								cnt -= HolyBody_Absorb[DispApp_SkillPoint-1];
								HolyBody_Undead = TRUE;
							}
						}
*/
						//if ( smCharInfo.State==smCHAR_STATE_USER )	cnt = (cnt*80)/100;		//PK모드 생명감소 반으로 줄임

						if ( cnt<=0 ) cnt = 1;

							if ( abs(lpChar->smCharInfo.Level-lpCurPlayer->smCharInfo.Level)<=AGING_SUB_LEVEL ) {
								//레벨 7차이 이하는 에이징 적용
							//	sinCheckAgingLevel( SIN_AGING_DEFENSE , false);
								sinCheckAgingLevel( SIN_AGING_DEFENSE_ARMOR , false);
								sinCheckAgingLevel( SIN_AGING_DEFENSE_ORB , false);
								sinCheckAgingLevel( SIN_AGING_DEFENSE_BOOTS , false);   // 박재원 - 에이징 아이템 추가(부츠)
								sinCheckAgingLevel( SIN_AGING_DEFENSE_GLOVES , false);  // 박재원 - 에이징 아이템 추가(장갑)
								sinCheckAgingLevel( SIN_AGING_DEFENSE_ARMLETS , false); // 박재원 - 에이징 아이템 추가(암릿)
							}

							CheckCharForm();

							sinSetLife( sinGetLife()-cnt );
							//명중 ( 공격 성공 )
							//lpCurPlayer->smCharInfo.Life[0] -= cnt;

							if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_SUCCUBUS ) {
								if ( lpTransAttackData->sRating[0]>75 ) {
									if ( lpTransAttackData->sRating[0]<80 )	//서큐버스
										sinSetStamina( sinGetStamina()-((lpCurPlayer->smCharInfo.Stamina[1]*6)/100) );
									else 	//인큐버스
										sinSetMana( sinGetMana()-((lpCurPlayer->smCharInfo.Mana[1]*6)/100) );
								}
							}

							//피튀기는 파티클
							StartEffect( lpCurPlayer->pX, lpCurPlayer->pY+16*fONE, lpCurPlayer->pZ, EFFECT_DAMAGE1 );
							SetDynLight( lpCurPlayer->pX, lpCurPlayer->pY+16*fONE, lpCurPlayer->pZ, 160, 0,0,0, 180 );

							if ( ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_PHYSICAL_ABSORB) && (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_HOLY_BODY)==0 ) || HolyBody_Undead ) {
								//피지클업솝 적용이펙트
								StartEffect( lpCurPlayer->pX, lpCurPlayer->pY+24*fONE , lpCurPlayer->pZ , EFFECT_PHYSICAL_ABSORB_DAMAGE );
							}

							if ( lpCurPlayer->MotionInfo->State != CHRMOTION_STATE_DAMAGE && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_EAT && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_ATTACK &&
								lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_SKILL && cnt>1 ) {

								lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DAMAGE );
								CharPlaySound( lpCurPlayer );
							}

							//임시 처리
							if ( sinGetLife()<=0 ) {

								if ( ChangeJob5QuestDiedInArena() ) {
									sinSetLife( 0 );
									lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DEAD );
									CharPlaySound( lpCurPlayer );
									ResetAttackTrans();
									return TRUE;
								}
								if ( sinQuest_ChangeJob4.CODE==SIN_QUEST_CODE_CHANGEJOB4 && 
									lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->FieldCode==QUEST_ARENA_FIELD ) {
										//퀘스트 대전장
						 				OpenEachPlayer( this );
										sinBattleNpcResult( 0 );		//3차 전업 마스터 한테 졌다
										sinSetLife( 0 );
										lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DEAD );
										CharPlaySound( lpCurPlayer );
										ResetAttackTrans();
										return TRUE;
									}
								lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DEAD );
								sinSetLife( 0 );
								CharPlaySound( lpCurPlayer );

								SendCommand_AreaServer( smTRANSCODE_DEAD_USER , dwObjectSerial ,0,0,0 );
								SendCommand_DataServer( smTRANSCODE_DEAD_USER , dwObjectSerial ,1,0,0 );
								WeaponEffect = 0;
								dwWeaponEffectTime = 0;
				
								if ( smCharInfo.State!=smCHAR_STATE_USER )
								{//해외
									DeadPlayerExp( lpCurPlayer );				//죽어서 경험치 깍임 (PK당했을때는 제외)
								}

								sinCheckQuest85Die();		//퀘스트 수행중 죽었을 경우

								//게임을 저장
								SaveGameData();
								
								if ( smCharInfo.State==smCHAR_STATE_USER ) 
								{//해외
									//PK당해서 죽음
									PlayerKilling( dwObjectSerial );
								}
								ResetAttackTrans();	//lpTransAttackData->code = 0;
								SetFullZoomMap(0);	// pluto 죽었을때 지도 못 열게 하려고
								return TRUE;
							}
							ReformCharForm();					//캐릭터 정보 인증

					}
					else {
						//회피(방어) 성공
						cInterFace.SetStringEffect(HA_DEFANCE);
						Record_DefenceCount++;
					}
				}
				dwBattleTime = dwPlayTime;			//전투 시간 기록
			}
		}

		ResetAttackTrans();	//lpTransAttackData->code = 0;


	return TRUE;
}

int smCHAR::PlayAttackFromPosi( int ex, int ey, int ez, int Dist , int attack )
{
	int AtDist;
	int	dDist;
	int ay;

	ay = abs(pY-ey);

	if ( OnStageField>=0 && StageField[ OnStageField ]->FieldCode==rsCASTLE_FIELD ) {
		//공성전 필드 공격 설정 보정
		if ( ShootingMode ) {
			if ( ay>80*fONE ) return NULL;
		}
		else {
			if ( ay>52*fONE ) return NULL;
		}

		//성문 경유해서 공격 금지
		if ( (pZ<CastleBattleZone_DoorLineZ && ez>CastleBattleZone_DoorLineZ) ||
			(pZ>CastleBattleZone_DoorLineZ && ez<CastleBattleZone_DoorLineZ) )
		{
			if ( rsBlessCastle.CastleMode && rsBlessCastle.DefenceLevel==0 ) {
				return NULL;
			}
		}
	}
	else
		if ( ay>64*fONE ) return NULL;

	AtDist = GetDistanceDbl( pX , pZ , ex, ez );
	dDist = (Dist>>FLOATNS);
	dDist *= dDist;

	if ( AtDist<dDist ) {
		if ( MotionInfo->State!=CHRMOTION_STATE_ATTACK &&
			MotionInfo->State!=CHRMOTION_STATE_SKILL && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {

			if ( attack ) {
				//마을에선 공격 불가
				if ( smCharInfo.State!=smCHAR_STATE_USER || (OnStageField>=0 && StageField[ OnStageField ]->State!=FIELD_STATE_VILLAGE) ) {	
					SetMotionFromCode( CHRMOTION_STATE_ATTACK );
					Angle.y = GetRadian2D( pX,pZ , ex,ez );
					AttackX = ex;
					AttackY = ey;
					AttackZ = ez;
				}
			}

			return TRUE;
		}
	}

	return NULL;
}

