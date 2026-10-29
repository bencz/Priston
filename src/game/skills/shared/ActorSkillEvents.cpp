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

int smCHAR::EventSkill()
{
	int x,y,z;
	int	point;
	int	param;
	int	damage;
	int	temp;
	int cnt;
	POINT3D	Pos1,Pos2;
	RECT rect;
	smCHAR *lpChar;

	if ( smCharInfo.State==smCHAR_STATE_ENEMY && PkMode_CharState!=smCHAR_STATE_USER ) {
		return EventSkill_Monster();
	}

	point = (AttackSkil>>8)&0xF;
	param = (AttackSkil>>12)&0xF;


	switch( AttackSkil&0xFF )
	{
	case SKILL_PLAY_EXTREME_SHIELD:
		//익스트림 쉴드
		if ( HvLeftHand.Model ) {
			if ( GetToolBipPoint( &HvLeftHand , &x,&y,&z ) ) {
				StartSkill( x,y,z, 0,0,0, SKILL_EXTREME_SHIELD );
			}
		}
		break;

	case SKILL_PLAY_MECHANIC_BOMB:
		//메카닉붐
		if( chrAttackTarget ) {
			if ( point ) {
				damage = GetRandomPos( Mechanic_Bomb_Damage[point-1][0] , Mechanic_Bomb_Damage[point-1][1] )/2;
				StartSkillDest(pX,pY+30*fONE,pZ , chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ, SKILL_MECHANIC_BOMB , point );
				SkillPlaySound( SKILL_SOUND_MECHANIC_BOMB1 , pX,pY,pZ );			//스킬 효과음

				if ( this==lpCurPlayer ) {
					/*
					Skil_RangeAttack( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, (80*fONE)+(point*5*fONE) , damage , 0 );
					//상대 캐릭터에 공격 가함 
					QuickSendTransAttack( chrAttackTarget , damage );
					*/
					//범위형 공격 범위 선정 (원)
					dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80+(point*5) , FALSE );
					//범위공격 설정후 전송
					dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, chrAttackTarget ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
				}
			}
		}
		break;
	case SKILL_PLAY_PHYSICAL_ABSORB:
		//픽지클 옵져브
		break;

	case SKILL_PLAY_RAVING:
		//스킬 공격
		return FALSE;

	case SKILL_PLAY_IMPACT:
		//파이터 임팩트
		if ( this==lpCurPlayer && chrAttackTarget && MotionEvent<2 ) {
			if ( AttackCritcal>=0 ) {
				temp = smCharInfo.Attack_Rating;
				smCharInfo.Attack_Rating += Impact_Attack_Rating[point-1];
				//공격 전송
				//cnt = SendTransAttack( chrAttackTarget , smWsockServer , 0 , Impact_Damage[point-1] );
				cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
				smCharInfo.Attack_Rating = temp;

				if ( cnt>0 ) {
					DamageExp( chrAttackTarget , cnt );					//데미지에 따른 경험치 상승
					if ( AttackExp ) {
						//AddExp( AttackExp );
						//SetTotalAddExp( AttackExp );			//경험치 증가 기록
						AttackExp=0;
					}
				}
			}
		}
		return FALSE;

	case SKILL_PLAY_PIKEWIND:
		//파이크 윈드
		if ( point ) {
			StartSkill( pX,pY,pZ, 0,0,0, SKILL_PIKE_WIND , point );
			SkillPlaySound( SKILL_SOUND_PIKE_WIND , pX,pY,pZ );			//스킬 효과음
		}
		break;

	case SKILL_PLAY_CRITICAL_HIT:
		//크리티컬 힛
		return FALSE;

	case SKILL_PLAY_JUMPING_CRASH:
		//스킬 공격
		if ( AttackSkil>=0 )
			SkillPlaySound( SKILL_SOUND_JUMPING_CRASH2 , pX,pY,pZ );			//스킬 효과음
		return FALSE;


	case SKILL_PLAY_WIND_ARROW:
		//윈드 애로우
		if ( chrAttackTarget ) {
			GetAttackPoint( &x,&y,&z );
			StartSkillDest( x,y,z , chrAttackTarget->pX,chrAttackTarget->pY+(24*fONE),chrAttackTarget->pZ , SKILL_WIND_ARROW );
			SkillPlaySound( SKILL_SOUND_WIND_ARROW , pX,pY,pZ );			//스킬 효과음
		}
		break;

	case SKILL_PLAY_PERFECT_AIM:
		//퍼펙트 암
		if ( chrAttackTarget ) {
			GetAttackPoint( &x,&y,&z );
			StartSkillDest( x,y,z , chrAttackTarget->pX,chrAttackTarget->pY+(24*fONE),chrAttackTarget->pZ , SKILL_PERFECT_AIM );
			SkillPlaySound( SKILL_SOUND_PERFECT_AIM , pX,pY,pZ );			//스킬 효과음
		}
		break;

	////////////////////////////////// 2차 스킬 ///////////////////////////////
	case SKILL_PLAY_GREAT_SMASH:
		//그레이트 스매시
		if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( dwActionItemCode ) {		//HvRightHand.Model ) {
				// 도구 공격
				StartSkill( x,y,z, 0,Angle.y,0, SKILL_GREAT_SMASH );
				SkillPlaySound( SKILL_SOUND_SKILL_SWING1	 , pX,pY,pZ );
			}
		}
		break;
/*
	case SKILL_PLAY_MAXIMIZE:
		//맥시마이즈
		SkillPlaySound( SKILL_SOUND_SKILL_MAXIMIZE2 , pX,pY,pZ );
		break;

	case SKILL_PLAY_AUTOMATION:
		//오토매이션
		SkillPlaySound( SKILL_SOUND_SKILL_AUTOMATION3 , pX,pY,pZ );
		break;
*/
	case SKILL_PLAY_SPARK:
		//스파크
		if( chrAttackTarget ) {
			if ( point ) {
				//스파크
				StartSkillDest( pX,pY+24*fONE,pZ , chrAttackTarget->pX,chrAttackTarget->pY+24*fONE,chrAttackTarget->pZ, SKILL_SPARK , point );
				//SkillPlaySound( SKILL_SOUND_MECHANIC_BOMB1 , pX,pY,pZ );			//스킬 효과음

				if ( this==lpCurPlayer ) {
					/*
					damage = GetRandomPos( Spark_Damage[point-1][0] , Spark_Damage[point-1][1] )/2;
					Skil_RangeAttack( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, Spark_Area[point-1]*fONE , damage , 0 );
					//상대 캐릭터에 공격 가함 
					QuickSendTransAttack( chrAttackTarget , damage );
					*/
					//범위형 공격 범위 선정 (원)
					dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80+(point*5) , FALSE );
					//범위공격 설정후 전송
					dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
					//dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, chrAttackTarget ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
				}
				SkillPlaySound( SKILL_SOUND_SKILL_SPARK2	 , pX,pY,pZ);
			}
		}
		break;

	case SKILL_PLAY_GRAND_SMASH:
		//그랜드 스매쉬
		//if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( dwActionItemCode && AttackCritcal>=0 ) {
				// 도구 공격
				AssaParticle_GrandSmash( this );
				SkillPlaySound( SKILL_SOUND_SKILL_SWING2	 , pX,pY,pZ );
			}
			else {
				//미스 소리
				//무기 소리 직접 연주
				PlayWaponSoundDirect( pX,pY,pZ , 13 );
			}
		//}

		if ( this==lpCurPlayer && chrAttackTarget && MotionEvent==1 ) {
			temp = smCharInfo.Attack_Rating;
			smCharInfo.Attack_Rating += Grand_Smash_AttackRate[point-1];
			//공격 전송
			cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
			smCharInfo.Attack_Rating = temp;

			if ( !cnt )
				AttackCritcal = -1;				//빗나감
			else
				AttackCritcal = 0;					//명중
		}

		break;

	case SKILL_PLAY_SPARK_SHIELD:
		//스파크 쉴드
		if ( HvLeftHand.Model ) {
			/*
			if ( GetToolBipPoint( &HvLeftHand , &x,&y,&z ) ) {
				Pos1.x = x;
				Pos1.y = y;
				Pos1.z = z;
				*/
				AssaParticle_SparkShieldStart( this , Spark_Shield_Time[point-1] );
				SkillPlaySound( SKILL_SOUND_SKILL_SPARK3	 , pX,pY,pZ );
			//}
		}
		break;


	case SKILL_PLAY_GROUND_PIKE:
		//그라운드 파이크
 		if ( point ) {
			GetMoveLocation( 0 , 0, 32*fONE , 0, Angle.y , 0 );
			StartSkill( pX+GeoResult_X,pY,pZ+GeoResult_Z, 0, Angle.y,0, SKILL_GROUND_PIKE , point );
 			SetDynLight( pX,pY,pZ, 0, 0,100,0, 700 );

			SkillPlaySound( SKILL_SOUND_SKILL_GROUND_PIKE	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_EXPANSION:
		//익스팬션
		SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION2	 , pX,pY,pZ );
		if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( dwActionItemCode ) {
				StartSkill( x,y,z, 0,Angle.y,0, SKILL_GREAT_SMASH );
				//StartEffect( x,y,z , EFFECT_CRITICAL_HIT1 );
				SetDynLight( x,y,z , 100, 0,0,0, 400 );
			}
		}
		return FALSE;


	case SKILL_PLAY_TORNADO:
		//토네이도
		if ( chrAttackTarget ) {
			x = (pX-chrAttackTarget->pX)>>FLOATNS;
			z = (pZ-chrAttackTarget->pZ)>>FLOATNS;

			if ( (x*x+z*z)<(50*50) ) {
				y = GetRadian2D( pX , pZ , chrAttackTarget->pX , chrAttackTarget->pZ );
				
				GetMoveLocation( 0,0,50*fONE , 0,y,0 );
				x = pX+GeoResult_X;
				z = pZ+GeoResult_Z;
				y = chrAttackTarget->pY;
				StartSkillDest( pX,pY,pZ, x,y,z, SKILL_TORNADO , point );

			}
			else {
				StartSkillDest( pX,pY,pZ, chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ, SKILL_TORNADO , point );
			}

			SkillPlaySound( SKILL_SOUND_SKILL_TORNADO1	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_VENOM_SPEAR:
		//베놈 스피어


		if ( this==lpCurPlayer ) {
			//범위형 공격 범위 선정 (디바인 라이트닝)
			dm_SelectDamageCount( this , VenomSpear_Num[ point-1 ] , VenomSpear_Range[ point-1 ] );
			//범위공격 설정후 전송
			dm_SendRangeDamage( pX,pY,pZ, 0 ,smCharInfo.Attack_Damage[0], smCharInfo.Attack_Damage[1], 0, 0, AttackSkil );
		}
		SkillPlaySound( SKILL_SOUND_SKILL_VENOM_SPEAR1	 , pX,pY,pZ );

		if ( SkillPlay_VenomSpear_Effect( this , point )>0 ) {			
			SkillPlaySound( SKILL_SOUND_SKILL_VENOM_SPEAR2	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_VANISH:
		//블레이드 오브 블레이즈
		//AssaParticle_BladeOfBlaze( this , 10 );
		SkillPlaySound( SKILL_SOUND_SKILL_VANISH2	 , pX,pY,pZ );

		if ( lpCurPlayer==this ) {
			PlayVanish = Vanish_Time[point-1]*70;
			PlayVague = 0;
			SendProcessSKillToServer( SKILL_PLAY_VANISH , point , 0, 0 );

			if( PostEffectsEnabled() ) {
				dwM_BlurTime=dwPlayTime+Vanish_Time[point-1]*1000;
				SetFilterEffect( FILTER_EFFECT_SET_MOTION_BLUR, 80 );
			}
		}
		break;

	case SKILL_PLAY_CHAIN_LANCE:
		//체인랜스
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			if ( lpCurPlayer->AttackCritcal>=0 ) {
				AssaParticle_ChainLance( &Pos1 );

				switch(MotionEvent) {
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
			else {
				//미스 소리
				//무기 소리 직접 연주
				PlayWaponSoundDirect( pX,pY,pZ , 13 );
			}
		}

		if ( this==lpCurPlayer && MotionEvent<3 && chrAttackTarget ) {
			//명중력 보강
			//x = smCharInfo.Attack_Rating;
			//smCharInfo.Attack_Rating += Chain_Lance_AttackRate[point-1];

			cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, AttackSkil , TRUE );
			if ( !cnt )
				lpCurPlayer->AttackCritcal = -1;				//빗나감
			else
				lpCurPlayer->AttackCritcal = 0;					//명중

			//smCharInfo.Attack_Rating = x;
		}	
		break;

	case SKILL_PLAY_FALCON:
		//팔콘
		break;

	case SKILL_PLAY_ARROWOF_RAGE:
		//엘로우오브레이지
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			StartSkillDest( x,y,z, chrAttackTarget->pX,chrAttackTarget->pY,chrAttackTarget->pZ, SKILL_ARROW_OF_RAGE , point );

/*
//에로우 오브 레이지 
int A_Rage_ArrowNum[10]   = {2,3,4,5,6,7,8,9,10,11};
int A_Rage_Damage[10]     = {4,4,4,4,3,3,3,3,2,2};
int A_Rage_Area[10]	  = {60,65,70,75,80,85,90,95,100,110}; 	
*/
			if ( this==lpCurPlayer && chrAttackTarget ) {
				//공격 전송
				/*
				cnt = GetRandomPos( smCharInfo.Attack_Damage[0] , smCharInfo.Attack_Damage[1] );
				cnt += smCharInfo.Level/A_Rage_Damage[ point-1 ];
				Skil_RangeAttack( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, A_Rage_Area[point-1]*fONE , cnt , 0 );
				*/
				//범위형 공격 범위 선정 (원)
				dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, A_Rage_Area[point-1] , FALSE );
				//범위공격 설정후 전송
				dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );

			}
			SkillPlaySound( SKILL_SOUND_WIND_ARROW , pX,pY,pZ );			//스킬 효과음
		}
		break;

	case SKILL_PLAY_AVALANCHE:
		//아발란체
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {

			if ( AttackCritcal>=0 ) {
				StartSkillDest( x,y,z, chrAttackTarget->pX,chrAttackTarget->pY+(24*fONE),chrAttackTarget->pZ, SKILL_AVALANCHE );

				switch( rand()%3 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_AVALANCHE1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_AVALANCHE2	 , pX,pY,pZ );
					break;
				case 2:
					SkillPlaySound( SKILL_SOUND_SKILL_AVALANCHE3	 , pX,pY,pZ );
					break;
				}
			}
			else 
				WeaponPlaySound( this );

		}
		break;

	case SKILL_PLAY_ELEMENTAL_SHOT:
		//엘리멘탈 샷
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( AttackCritcal>=0 ) {

				Pos1.x = x;
				Pos1.y = y;
				Pos1.z = z;

				Pos2.x = chrAttackTarget->pX;
				Pos2.y = chrAttackTarget->pY+(24*fONE);
				Pos2.z = chrAttackTarget->pZ;

				if ( AttackCritcal>=0 ) {
					switch( param ) {
					case 0:
						AssaParticle_ElementalShotFire( &Pos1 , &Pos2 );

/*
						//호동씨가 넣자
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
*/
						break;
					case 1:
						AssaParticle_ElementalShotLighting( &Pos1 , &Pos2 );
						break;
					}
					SkillPlaySound( SKILL_SOUND_SKILL_ELEMENTAL_SHOT	 , pX,pY,pZ );
				}
			}
		}
		break;

	case SKILL_PLAY_BOMB_SHOT:
		//범샷
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( AttackCritcal>=0 ) {
				Pos1.x = x;
				Pos1.y = y;
				Pos1.z = z;

				Pos2.x = chrAttackTarget->pX;
				Pos2.y = chrAttackTarget->pY+(24*fONE);
				Pos2.z = chrAttackTarget->pZ;

				AssaParticle_BombShot( &Pos1, &Pos2 );

				SkillPlaySound( SKILL_SOUND_SKILL_BOMB_SHOT1	 , pX,pY,pZ );

			}
		}
		break;

	case SKILL_PLAY_PERFORATION:
		//퍼포레이션
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( AttackCritcal>=0 ) {
				Pos1.x = x;
				Pos1.y = y;
				Pos1.z = z;

				Pos2.x = chrAttackTarget->pX;
				Pos2.y = chrAttackTarget->pY+(24*fONE);
				Pos2.z = chrAttackTarget->pZ;

				AssaParticle_Perforation( &Pos1, &Pos2 );
				SkillPlaySound( SKILL_SOUND_SKILL_PERFORATION	 , pX,pY,pZ );

				rect.left = -40;
				rect.right = 40;
				rect.top = 0;
				rect.bottom=240;
				rect.bottom+=20;
				rect.bottom += 20;

				//범위형 공격 범위 선정 (박스)
				dm_SelectRangeBox( this , &rect , FALSE );

				for(cnt=0;cnt<dmSelected_CharCnt;cnt++) {
					if ( lpSelected_Char[cnt] ) {
						AssaParticle_PerforationHit( lpSelected_Char[cnt] , this , 0.5f );
					}
				}
			}
		}
		break;

	case SKILL_PLAY_TRIPLE_IMPACT:
		//트리플 임팩트
		if ( AttackCritcal>=0 ) {
			if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
				StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
				SetDynLight( x,y,z , 100, 0,0,0, 400 );
			}

			AttackCritcal = 1;
		}
		WeaponPlaySound( this );

		if ( this==lpCurPlayer && chrAttackTarget && MotionEvent<T_Impact_Hit[point-1] ) {
			if ( AttackCritcal>=0 ) {
/*
				if ( (rand()%100)<sinGetCritical( chrAttackTarget->smCharInfo.Level ) )
					AttackCritcal = TRUE;			//크리티컬 공격 성공
				else
					AttackCritcal = FALSE;

				if ( AttackCritcal==FALSE ) {

					if ( MotionEvent==1 )
						AttackCritcal = TRUE;

					//공격 전송
					cnt = SendTransAttack( chrAttackTarget , smWsockServer , 0 , T_Impact_Damage[point-1] );

					AttackCritcal = FALSE;
				}
				else {
					//공격 전송
					cnt = SendTransAttack( chrAttackTarget , smWsockServer , 0 , T_Impact_Damage[point-1] );
				}
*/
				cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );

				if ( cnt>0 ) {
					DamageExp( chrAttackTarget , cnt );					//데미지에 따른 경험치 상승
					if ( AttackExp ) {
						//AddExp( AttackExp );
						//SetTotalAddExp( AttackExp );			//경험치 증가 기록
						AttackExp=0;
					}
				}
			}
		}
		break;

	case SKILL_PLAY_BRUTAL_SWING:
		//브루탈 스윙
		if ( AttackCritcal>=0 ) {
			if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
				StartSkill( x,y,z, 0,0,0, SKILL_BRUTAL_SWING );
				SetDynLight( x,y,z , 100, 0,0,0, 400 );
				SkillPlaySound( SKILL_SOUND_SKILL_SWING1 , pX,pY,pZ );
			}
		}
		else	//미스
			WeaponPlaySound( this );
		break;

	case SKILL_PLAY_RAGEOF_ZECRAM:
		if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			if ( MotionEvent==1 ) {
				StartSkill( x,y,z, 0,0,0, SKILL_RAGE_OF_ZECRAM_HIT1 );
				//이펙트 예약 추가 ( 0.6초후 )
				AddTimeEffect( SKILL_RAGE_OF_ZECRAM_HIT2 , dwPlayTime+600 , x,y,z );

				if ( this==lpCurPlayer && chrAttackTarget ) {
					//마지막 공격 미리 보냄
					/*
					cnt = GetRandomPos( smCharInfo.Attack_Damage[0] , smCharInfo.Attack_Damage[1] );
					cnt += (cnt*R_Zecram_Damage[point-1])/100;
					cnt >>=1;
					Skil_RangeAttack( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 70*fONE , cnt , 100 );	//100은 불 속성
					*/
					//범위형 공격 범위 선정 (원)
					dm_SelectRange( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 70 , FALSE );
					//범위공격 설정후 전송
					dm_SendRangeDamage( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );

					SkillPlaySound( SKILL_SOUND_SKILL_RAGE_OF_ZECRAM1 , pX,pY,pZ, FALSE );
					SetDynLight( x,y,z , 100, 0,0,0, 400 );
					
				}
			}
		}
		break;
	case SKILL_PLAY_ROAR:
		//로어
		//Skil_RangeEffect( this , Roar_Range[point-1] , SKILL_PLAY_ROAR , 0 , point );
		break;

	case SKILL_PLAY_AVANGING_CRASH:
		//어벤징 크래쉬
		if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;

			if ( AttackCritcal>=0 )	{
				AssaParticle_AvangingCrash( this );
				SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
			}
			else {
				//미스 소리
				//무기 소리 직접 연주
				PlayWaponSoundDirect( pX,pY,pZ , 13 );
			}
		}

		if ( this==lpCurPlayer && MotionEvent==1 && chrAttackTarget ) {
			//명중력 증가
			x = lpCurPlayer->smCharInfo.Attack_Rating;

			smCharInfo.Attack_Rating += (smCharInfo.Attack_Rating * A_Crash_AttackRate[point-1])/100;

			cnt = dm_SendTransDamage( chrAttackTarget , cSkill.GetSkillPoint(SKILL_BRUTAL_SWING)  ,0 , 0, 0, AttackSkil , TRUE );

			if ( !cnt )
				AttackCritcal = -1;				//빗나감
			else {
				//데미지에 따른 경험치 상승
				DamageExp( chrAttackTarget , cnt );
				AttackCritcal = 0;
			}
			smCharInfo.Attack_Rating = x;
		}

		break;

	case SKILL_PLAY_BONE_SMASH:				
		//본스매쉬
		/*
		if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			*/
		if ( AttackCritcal>=0 )	{
			AssaParticle_BoneSmash1( this );
			SkillPlaySound( SKILL_SOUND_SKILL_BONE_CRASH1 , pX,pY,pZ, FALSE );
		}
		else {
			//미스 소리
			//무기 소리 직접 연주
			PlayWaponSoundDirect( pX,pY,pZ , 13 );
		}

		//}

		if ( this==lpCurPlayer && MotionEvent==1 && chrAttackTarget ) {
			//공격 
			cnt = dm_SendTransDamage( chrAttackTarget , 0 ,0 , 0, 0, AttackSkil , TRUE );

			if ( !cnt )
				AttackCritcal = -1;				//빗나감
			else {
				//데미지에 따른 경험치 상승
				DamageExp( chrAttackTarget , cnt );
				AttackCritcal = 0;
			}
		}

		break;

		//////////////////////////////// 나이트 ///////////////////////////////
	case SKILL_PLAY_HOLY_BODY:
		break;

	case SKILL_PLAY_SWORD_BLAST:

		if ( chrAttackTarget ) {
			sinEffect_Sword_Blast( this , chrAttackTarget );

			SkillPlaySound( SKILL_SOUND_SKILL_SWORDBLAST2	 ,pX,pY,pZ  );
		}
		break;

	case SKILL_PLAY_DOUBLE_CRASH:
		if ( AttackCritcal>=0 ) {
			if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
				if ( AttackCritcal==0 ) {
					StartEffect( x,y,z , EFFECT_NORMAL_HIT1 );
					SetDynLight( x,y,z , 80, 0,0,0, 300 );
				}
				else {
					StartEffect( x,y,z , EFFECT_CRITICAL_HIT1 );
					SetDynLight( x,y,z , 100, 0,0,0, 400 );
				}
			}
		}
		WeaponPlaySound( this );

		if ( this==lpCurPlayer && chrAttackTarget && MotionEvent<2 ) {
/*
			if ( (rand()%100)<(sinGetCritical( chrAttackTarget->smCharInfo.Level )+D_Crash_Critical[point-1] ))
				lpCurPlayer->AttackCritcal = TRUE;			//크리티컬 공격 성공
			else
				lpCurPlayer->AttackCritcal = FALSE;

			cnt = lpCurPlayer->SendTransAttack( chrAttackTarget , smWsockServer , 0 , D_Crash_Damage[point-1] );
*/

			cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );

			if ( cnt>0 ) {
				lpCurPlayer->AttackCritcal = 0;
				DamageExp( chrAttackTarget , cnt );					//데미지에 따른 경험치 상승
				if ( AttackExp ) {
					//AddExp( AttackExp );
					//SetTotalAddExp( AttackExp );			//경험치 증가 기록
					AttackExp=0;
				}
			}
			else
				lpCurPlayer->AttackCritcal = -1;
		}
		break;

		///////////////////////////// 2차 ///////////////////////////
	case SKILL_PLAY_HOLY_VALOR:
		if ( this==lpCurPlayer ) {
			//파티원에게 스킬 사용 정보 보내기
			SendPartySkillToServer( SKILL_PLAY_HOLY_VALOR , point , 200 , 0 , 0 , 0 , 0 );
		}
		break;

	case SKILL_PLAY_BRANDISH:
		sinSkillEffect_Brandish( this );
		SkillPlaySound( SKILL_SOUND_SKILL_BLANDISH2			 , pX,pY,pZ );
		break;

	case SKILL_PLAY_PIERCING:
		sinSkillEffect_Piercing_Attack( this );
		break;

	case SKILL_PLAY_FLAME_BRANDISH:
		AssaParticle_FlameBrandish( this );
		SkillPlaySound( SKILL_SOUND_SKILL_FLAME_BRANDISH ,pX,pY,pZ  );

		if ( chrAttackTarget ) {
			//범위형 공격 범위 선정 (원)
			dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, 80 , FALSE );
			for(cnt=0;cnt<dmSelected_CharCnt;cnt++) {
				if ( lpSelected_Char[cnt] ) {
					AssaParticle_FlameBrandishHit1( lpSelected_Char[cnt] );
				}
			}
		}
		break;

	case SKILL_PLAY_DIVINE_INHALATION:
		//디바인인홀레이션
		AssaParticle_DivineInhalationStart( this , D_Inhalation_Time[ point-1 ] );
		break;

	case SKILL_PLAY_HOLY_INCANTATION:
		if ( chrAttackTarget ) {
			AssaParticle_HolyIncantationShot( chrAttackTarget );

			SkillPlaySound( SKILL_SOUND_SKILL_HOLY_INCANTATION	 , pX,pY,pZ );

			if ( this==lpCurPlayer )
				dm_SendTransDamage( chrAttackTarget , 0,0,0,0, lpCurPlayer->AttackSkil , FALSE );	
		}
		break;

	case SKILL_PLAY_GRAND_CROSS:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			if ( MotionEvent==1 ) {
				AssaParticle_GrandCrossHorz( &Pos1 , Angle.y );
				SkillPlaySound( SKILL_SOUND_SKILL_SWING2	 , pX,pY,pZ );
			}
			else {
				AssaParticle_GrandCrossVert( &Pos1 , Angle.y );
				SkillPlaySound( SKILL_SOUND_SKILL_GRAND_CROSS	 , pX,pY,pZ );
			}
		}
		else {
			//미스 소리
			//무기 소리 직접 연주
			PlayWaponSoundDirect( pX,pY,pZ , 13 );
		}

		if ( this==lpCurPlayer && chrAttackTarget && MotionEvent==1 ) {

			x = smCharInfo.Attack_Rating;

			smCharInfo.Attack_Rating += (smCharInfo.Attack_Rating*Grand_Cross_AttackRate[point-1])/100;

			cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );

			if ( cnt>0 ) 
				lpCurPlayer->AttackCritcal = 0;
			else
				lpCurPlayer->AttackCritcal = -1;

			smCharInfo.Attack_Rating = x;
		}

		break;



		//////////////////////////////// 아탈란타 ///////////////////////////////
	case SKILL_PLAY_SHIELD_STRIKE:
		SkillPlaySound( SKILL_SOUND_SKILL_SHIELDSTRIKE	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_VIGOR_SPEAR:
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			sinEffect_VigorSpear( this , chrAttackTarget );

			SkillPlaySound( SKILL_SOUND_SKILL_VIGORSPEAR	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_FARINA:
		if ( chrAttackTarget && AttackCritcal>=0 ) 
			SkillPlaySound( SKILL_SOUND_SKILL_FARINA	 , pX,pY,pZ );

		return FALSE;

	case SKILL_PLAY_TWIST_JAVELIN:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {

			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_TwistJavelinShot( &Pos1, &Pos2 );
			SkillPlaySound( SKILL_SOUND_SKILL_TWISTJAVELIN			 , pX,pY,pZ );
		}
		return FALSE;
		//break;
	case SKILL_PLAY_SOUL_SUCKER:
		//범위형 공격 이펙트 연출
		rect.left = -30;
		rect.right = 30;
		rect.top = 0;
		rect.bottom = 200;
		if ( Skil_RangeBoxEffect( this , &rect , SKILL_PLAY_SOUL_SUCKER , 0 )>0 )
			SkillPlaySound( SKILL_SOUND_SKILL_SOULSUCKER2			 , pX,pY,pZ );
		else
			SkillPlaySound( SKILL_SOUND_SKILL_SHIELDSTRIKE	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_FIRE_JAVELIN:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {

			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_FireJavelin( &Pos1, &Pos2 );
			SkillPlaySound( SKILL_SOUND_SKILL_FIREJAVELIN			 , pX,pY,pZ );
		}
		//break;
		return FALSE;

	case SKILL_PLAY_SPLIT_JAVELIN:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {
			/*
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;
			AssaParticle_SplitJavelin( &Pos1, &Pos2 , Split_Javelin_AttackNum[point-1] );
			*/
			SkillPlaySound( SKILL_SOUND_SKILL_SPLIT_JAVELIN2	 , pX,pY,pZ );

		}
		return TRUE;

	case SKILL_PLAY_TRIUMPH_OF_VALHALLA:
		if ( chrAttackTarget ) {
			if ( chrAttackTarget->smCharInfo.State==smCHAR_STATE_USER ) {
				AssaParticle_TriumphOfValhallaMember( this , chrAttackTarget , T_Of_Valhalla_Time[ point-1 ] );
				if ( this==lpCurPlayer ) {
					SendProcessSKillToServer( SKILL_PLAY_TRIUMPH_OF_VALHALLA , point , chrAttackTarget->dwObjectSerial, smCharInfo.Level );
				}
			}
		}
		else {
			AssaParticle_TriumphOfValhalla( this , T_Of_Valhalla_Time[ point-1 ] );
		}
		break;

	case SKILL_PLAY_LIGHTNING_JAVELIN:
		if ( chrAttackTarget && GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_LightingJavelin( &Pos1, &Pos2 );
			switch( rand()%2 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_LIGHTNING_JAVELIN1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_LIGHTNING_JAVELIN2	 , pX,pY,pZ );
					break;
			}
		}
		break;

	case SKILL_PLAY_STORM_JAVELIN:
		if ( chrAttackTarget && AttackCritcal>=0 && GetAttackPoint( &x,&y,&z )==TRUE ) {
			Pos1.x = x;
			Pos1.y = y;
			Pos1.z = z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+28*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_StormJavelin( &Pos1, &Pos2 );

			rect.left = -30;
			rect.right = 30;
			rect.top = 0;
			rect.bottom=240;
			rect.bottom+=20;
			rect.bottom += 20;

			//범위형 공격 범위 선정 (박스)
			dm_SelectRangeBox( this , &rect , FALSE );

			for(cnt=0;cnt<dmSelected_CharCnt;cnt++) {
				if ( lpSelected_Char[cnt] ) {
					AssaParticle_StormJavelinHit( lpSelected_Char[cnt] , this , 0.5f );
				}
			}

			switch( rand()%2 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_STORM_JAVELIN1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_STORM_JAVELIN2	 , pX,pY,pZ );
					break;
			}
		}

		return TRUE;


		//////////////////////////////// 프리스티스 ///////////////////////////////

	case SKILL_PLAY_HOLY_BOLT:
		if ( chrAttackTarget  ) {
			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );

			StartEffectMonsterDest( pX+GeoResult_X,pY+GeoResult_Y,pZ+GeoResult_Z, 
				chrAttackTarget->pX , chrAttackTarget->pY+20*fONE , chrAttackTarget->pZ ,
				MONSTER_MEPHIT_SHOT2 );

			SkillPlaySound( SKILL_SOUND_SKILL_HOLYBOLT	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_MULTI_SPARK:
		if ( chrAttackTarget  ) {
			sinEffect_MultiSpark( this , chrAttackTarget , param );

			SkillPlaySound( SKILL_SOUND_SKILL_MULTISPARK	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_DIVINE_LIGHTNING:
		//SkillPlay_DivineLightning_Select( this , point );

		if ( this==lpCurPlayer ) {
			//범위형 공격 범위 선정 (디바인 라이트닝)
			dm_SelectDamageCount( this , Divine_Lightning_Num[ point-1 ] , 180 );
			//범위공격 설정후 전송
			dm_SendRangeDamage( pX,pY,pZ, 0 ,
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
				0, 0, AttackSkil );
		}

		if ( SkillPlay_DivineLightning_Effect( this , point )>0 ) {
			switch( rand()%3 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_DIVINELIGHTNING1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_DIVINELIGHTNING2	 , pX,pY,pZ );
					break;
				case 2:
					SkillPlaySound( SKILL_SOUND_SKILL_DIVINELIGHTNING3	 , pX,pY,pZ );
					break;
			}
		}
		break;

	case SKILL_PLAY_HOLY_REFLECTION:
		if ( this==lpCurPlayer ) {
			SendProcessSKillToServer( SKILL_PLAY_HOLY_REFLECTION , point , 0, 0 );
		}
		break;
	case SKILL_PLAY_GREAT_HEALING:
		if ( this==lpCurPlayer ) {
			/*
			CheckCharForm();
			sinSetLife( sinGetLife()+GetRandomPos(Grand_Healing[point-1][0] , Grand_Healing[point-1][1] ));
			ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
			ReformCharForm();
			*/
			int dist , ddist;

			ddist = Grand_Healing_Range[point-1];
			ddist *= ddist;

			//파티원들 힐링 이펙트
			for( cnt=0;cnt<OTHER_PLAYER_MAX;cnt++ ) {
				if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial && 
					chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_USER &&
					chrOtherPlayer[cnt].PartyFlag && 
					chrOtherPlayer[cnt].MotionInfo->State!=CHRMOTION_STATE_DEAD ) {

					x = (chrOtherPlayer[cnt].pX - lpCurPlayer->pX)>>FLOATNS;
					y = (chrOtherPlayer[cnt].pY - lpCurPlayer->pY)>>FLOATNS;
					z = (chrOtherPlayer[cnt].pZ - lpCurPlayer->pZ)>>FLOATNS;
					dist = x*x+y*y+z*z;

					if ( dist<ddist ) {
						sinSkillEffect_Great_Healing_Party( &chrOtherPlayer[cnt] );
					}
				}
			}

		}
		break;


	case SKILL_PLAY_VIGOR_BALL:
		if ( chrAttackTarget  ) {
			if ( this==lpCurPlayer && MotionEvent<3 ) { 
				cnt = dm_SendTransDamage( chrAttackTarget , 
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
					0, 0, AttackSkil , FALSE );
			}

			AssaParticle_VigorBall( this , chrAttackTarget );

			switch( rand()%2 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_VIGOR_BALL1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_VIGOR_BALL2	 , pX,pY,pZ );
					break;
			}
		}
		break;

	case SKILL_PLAY_RESURRECTION:		//죽은자 살리기
		//AssaParticle_ResurrectionShot( this );
		//SkillPlaySound( SKILL_SOUND_SKILL_RESURRECTION	 , pX,pY,pZ );

		if ( this==lpCurPlayer ) {
			lpChar = FindDeadPartyUser();
			if ( lpChar ) {
				SendProcessSKillToServer( SKILL_PLAY_RESURRECTION , point , lpChar->dwObjectSerial , 0 );
				chrAttackTarget = lpChar;
			}
			else
				chrAttackTarget = 0;
		}

		if ( chrAttackTarget )
			AssaParticle_ResurrectionShot( chrAttackTarget );

		break;

	case SKILL_PLAY_EXTINCTION:
		//AssaParticle_Extinction( this );
		break;

	case SKILL_PLAY_VIRTUAL_LIFE:
		if ( chrAttackTarget ) {
			AssaParticle_VirtualLife( chrAttackTarget , Virtual_Life_Time[ point-1 ] );
		}
		else {
			AssaParticle_VirtualLife( this , Virtual_Life_Time[ point-1 ] );
		}
		SkillPlaySound( SKILL_SOUND_SKILL_VIRTUAL_LIFE	 , pX,pY,pZ );
		break;

		//////////////////////////// 매지션 /////////////////////////////////////

	case SKILL_PLAY_FIRE_BOLT:
		if ( chrAttackTarget ) {

			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );

			StartEffectMonsterDest( pX+GeoResult_X,pY+GeoResult_Y,pZ+GeoResult_Z, 
				chrAttackTarget->pX , chrAttackTarget->pY+20*fONE , chrAttackTarget->pZ ,
				MONSTER_IMP_SHOT2 );

			if ( ((dwPlayTime>>4)&1)==0 ) 
				SkillPlaySound( SKILL_SOUND_SKILL_FIREBOLT1	 , pX,pY,pZ );
			else
				SkillPlaySound( SKILL_SOUND_SKILL_FIREBOLT2	 , pX,pY,pZ );

		}
		break;

	case SKILL_PLAY_FIRE_BALL:
		if ( chrAttackTarget ) {
			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
			StartEffectMonsterDest( pX+GeoResult_X,pY+GeoResult_Y,pZ+GeoResult_Z,
				chrAttackTarget->pX , chrAttackTarget->pY+20*fONE , chrAttackTarget->pZ ,
				MONSTER_PIGON_SHOT1 );

			if ( ((dwPlayTime>>4)&1)==0 ) 
				SkillPlaySound( SKILL_SOUND_SKILL_FIREBALL1	 , pX,pY,pZ );
			else
				SkillPlaySound( SKILL_SOUND_SKILL_FIREBALL2	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_COLUMN_OF_WATER:
		if ( chrAttackTarget ) {
			Pos1.x = pX;
			Pos1.y = pY;
			Pos1.z = pZ;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_ColumnOfWater( &Pos1 , &Pos2 , point );

			switch( rand()%2 ) {
				case 0:
					SkillPlaySound( SKILL_SOUND_SKILL_WATORNADO1	 , pX,pY,pZ );
					break;
				case 1:
					SkillPlaySound( SKILL_SOUND_SKILL_WATORNADO2	 , pX,pY,pZ );
					break;
			}
		}
		break;

	case SKILL_PLAY_ENCHANT_WEAPON:
		if (chrAttackTarget ) {
			AssaParticle_EnchantWeaponJinMember(chrAttackTarget); //Member에게 쓰는 효과 이펙트
/*
			//시현시 해당 캐릭에 적용 시작 이펙트 출력
			//cnt = Enchant_Weapon_Time[(point&0xF)-1];
			switch( (point>>4) ) {
				case 0:
					//AssaParticle_EnchantWeaponIceJang( lpTarChar , cnt );
					break;
				case 1:
					//AssaParticle_EnchantWeaponLightJang( lpTarChar , cnt );
					break;
				case 2:
					//AssaParticle_EnchantWeaponFireJang( lpTarChar , cnt );
					break;
			}
*/
			SendProcessSKillToServer( SKILL_PLAY_ENCHANT_WEAPON , point, chrAttackTarget->dwObjectSerial, param );
		}
		else {
			if ( this==lpCurPlayer ) {
				SendProcessSKillToServer( SKILL_PLAY_ENCHANT_WEAPON , point , lpCurPlayer->dwObjectSerial, param );
				cSkill.SetEnchant_Weapon( Enchant_Weapon_Time[point-1],point);
			}
		}
		break;

	case SKILL_PLAY_DEAD_RAY:
		if ( chrAttackTarget ) {
			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
			Pos1.x = pX+GeoResult_X;
			Pos1.y = pY+GeoResult_Y;
			Pos1.z = pZ+GeoResult_Z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+32*fONE;
			Pos2.z = chrAttackTarget->pZ;

			AssaParticle_DeadLay( &Pos1, &Pos2 );
			SkillPlaySound( SKILL_SOUND_SKILL_DEATHRAY	 , pX,pY,pZ );
		}
		break;


	case SKILL_PLAY_ENERGY_SHIELD:
		AssaParticle_EnergyShield( this , Energy_Shield_Time[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_ENERGY_SHIELD	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DIASTROPHISM:
		AssaParticle_Diastrophism( this );
		SkillPlaySound( SKILL_SOUND_SKILL_DIASTROPHISM	 , pX,pY,pZ );

		if ( this==lpCurPlayer && MotionEvent<2 ) {
			//범위형 공격 범위 선정 (원)
			dm_SelectRange( pX, pY, pZ, Diastrophism_Area[point-1] , FALSE );

			//범위공격 설정후 전송
			dm_SendRangeDamage( pX, pY, pZ, 0,
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0] ,
				cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1] ,
				0, 0, AttackSkil );
		}
		break;

	case SKILL_PLAY_SPIRIT_ELEMENTAL:
		AssaParticle_SpiritElemental( this , Spirit_Elemental_Time[point-1] );
		SkillPlaySound( SKILL_SOUND_SKILL_SPIRIT_ELEMENTAL	 , pX,pY,pZ );
		break;

	case SKILL_PLAY_DANCING_SWORD:
		switch( param ) {
		case 0:		//얼음
			AssaParticle_DancingSwordIce( this , Dancing_Sword_Time[ point-1 ] , point );
			break;

		case 1:		//불
			AssaParticle_DancingSwordFire( this , Dancing_Sword_Time[ point-1 ] , point );
			break;
		}
		SkillPlaySound( SKILL_SOUND_SKILL_DANCING_SWORD	 , pX,pY,pZ );
		break;


	/////////////////// 4차스킬 ///////////////////
	case SKILL_PLAY_IMPULSION:
 		if ( point && chrAttackTarget ) {

			if ( GetAttackPoint( &Pos2.x,&Pos2.y,&Pos2.z )==TRUE ) {
				SkillImpulsionLightHit(&Pos2);                     //타격 이펙트
			}

			if ( lpCurPlayer!=this ) {
				//범위형 공격 범위 선정 (원)
				dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, Impulsion_Range[point-1] , TRUE , Impulsion_LightingNum[point-1] );
			}
			else {
				if ( MotionEvent==1 )
					dm_SendTransDamage( chrAttackTarget , 0,0 ,0, 0, lpCurPlayer->AttackSkil , FALSE );
			}

			SkillMetalionImpulsionHit( lpSelected_Char , dmSelected_CharCnt );

			if ( dmSelected_CharCnt )
				SkillPlaySound( SKILL_SOUND_SKILL_IMPULSION	 , pX,pY,pZ );

			SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_COMPULSION:
 		if ( point ) {
			SkillMetalionCompulsion( this );
		}
		break;

	case SKILL_PLAY_MAGNETIC_SPHERE:
 		if ( point ) {
			SkillMetalionSphere( this , (float)Magnetic_Sphere_Time[point-1] , (float)Magnetic_Sphere_AttackDelay[point-1] );

			SkillPlaySound( SKILL_SOUND_SKILL_SPARK3	 , pX,pY,pZ );
		}
		break;

	case SKILL_PLAY_METAL_GOLEM:
 		if ( point ) {
			SkillMetalionGolem( this );

		}
		break;

	case SKILL_PLAY_DESTROYER:

		if ( chrAttackTarget ) {
			if ( AttackCritcal>=0 ) {
				GetAttackPoint( &Pos2.x,&Pos2.y,&Pos2.z );
				SkillWarriorDestroyerHit(&Pos2);                       //타격
				SetDynLight( Pos2.x,Pos2.y,Pos2.z , 100, 0,0,0, 400 );

				if ( MotionEvent<3 )
					SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
				else
					SkillPlaySound( SKILL_SOUND_SKILL_EXPANSION2	 , pX,pY,pZ );
			}
			else {
				//미스 소리
				//무기 소리 직접 연주
				PlayWaponSoundDirect( pX,pY,pZ , 13 );
			}


			if ( this==lpCurPlayer && MotionEvent<3 ) {
				cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
				if ( !cnt )
					lpCurPlayer->AttackCritcal = -1;				//빗나감
				else
					lpCurPlayer->AttackCritcal = 0;					//명중

			}
		}


		break;

	case SKILL_PLAY_BERSERKER:
 		if ( point ) {
			SkillWarriorBetserker( this , (float)Berserker_Time[point-1] );
			AttackAnger = 200;
		}
		break;

	case SKILL_PLAY_CYCLONE_STRIKE:
		if ( lpCurPlayer!=this ) {
			dm_SelectRange( pX, pY, pZ, Cyclone_Strike_Area[point-1] , TRUE , Cyclone_Strike_AttackNum[point-1] );
			dm_AddRangeDamage( chrAttackTarget );			//선택된 범위공격 목록에 캐릭 강제 추가
		}

		for(cnt=0;cnt<dmSelected_CharCnt;cnt++) {
			StartEffect( lpSelected_Char[cnt]->pX,lpSelected_Char[cnt]->pY+16*fONE,lpSelected_Char[cnt]->pZ , EFFECT_NORMAL_HIT1 );
		}
		break;

	//파이크맨
	case SKILL_PLAY_ASSASSIN_EYE:
 		if ( point && chrAttackTarget ) {
			SkillLancelotAssassinEye( chrAttackTarget , (float)Assassin_Eye_Time[point-1] );
		}
		break;

	case SKILL_PLAY_CHARGING_STRIKE:
		if ( chrAttackTarget && point ) {
			cnt = frame-MotionInfo->StartFrame*160;

			if ( MotionInfo->EventFrame[1]<=(DWORD)cnt ) {
				SkillLancelotChargingStrike( this );

				if ( MotionInfo->EventFrame[2]<=(DWORD)cnt && GetAttackPoint( &x,&y,&z )==TRUE ) {
					if ( AttackCritcal>=0 ) {
						StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
						SetDynLight( x,y,z , 100, 0,0,0, 400 );

						switch( MotionEvent ) {
							case 2:
								SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LANCE2	 , pX,pY,pZ );
								break;
							case 3:
								SkillPlaySound( SKILL_SOUND_SKILL_AVANGING_CRASH , pX,pY,pZ );
								break;
							case 4:
							case 5:
								SkillPlaySound( SKILL_SOUND_SKILL_CHARGING_STRIKE	 , pX,pY,pZ );
								break;
						}
					}
					else {
						//미스 소리
						//무기 소리 직접 연주
						PlayWaponSoundDirect( pX,pY,pZ , 13 );
					}
				}

				if ( this==lpCurPlayer && SkillEventDamageCount<3 ) {

					if ( SkillEventDamageCount==0 )
						SkillStopSound(SKILL_SOUND_SKILL_CHARGING);

					temp = dm_SendTransDamage( chrAttackTarget , ChargingFlag ,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );

					if ( !temp )
						AttackCritcal = -1;				//빗나감
					else
						AttackCritcal = 0;					//명중

					SkillEventDamageCount++;
					MotionLoopSpeed = GetAttackSpeedFrame( 7 );

					MouseButton[1] = 0;
					CancelAttack();
				}
			}
			else {
				if ( this==lpCurPlayer ) ChargingFlag = 0;
			}

			cnt = (MotionInfo->EventFrame[3]/160)-MotionInfo->StartFrame;

			/*
			//모션 이벤트 확장 설정
			switch( cnt ) {
				case 226:
					dwEventFrameExt[0] = (MotionInfo->StartFrame+240)*160;
					break;
				case 396:
					dwEventFrameExt[0] = (MotionInfo->StartFrame+410)*160;
					break;
				case 576:
					dwEventFrameExt[0] = (MotionInfo->StartFrame+590)*160;
					break;
			}
			*/
			dwEventFrameExt[0] = (MotionInfo->StartFrame+140)*160;	//시작 프레임에서 140프레임 후에 강제로 삽입
		}


		break;

	case SKILL_PLAY_VAGUE:
		if ( lpCurPlayer==this ) {
			PlayVanish = Vague_Time[point-1]*70;
			PlayVague = point;
			SendProcessSKillToServer( SKILL_PLAY_VAGUE , point , 0, 0 );

			if( PostEffectsEnabled() ) {
				dwM_BlurTime=dwPlayTime+Vanish_Time[point-1]*1000;
				SetFilterEffect( FILTER_EFFECT_SET_MOTION_BLUR, 80 );
			}
		}
		break;

	case SKILL_PLAY_SHADOW_MASTER:

		dwEventFrameExt[0] = (793-710+MotionInfo->StartFrame)*160;
		dwEventFrameExt[1] = (794-710+MotionInfo->StartFrame)*160;
		dwEventFrameExt[2] = (795-710+MotionInfo->StartFrame)*160;

		//793	794	795
		if ( chrAttackTarget && point ) {
			for(cnt=0;cnt<7;cnt++) {
				if ( SkillShadowMasterEvent[ Shadow_Master_ShadowNum[point-1] ][cnt]==MotionEvent ) {

					if ( AttackCritcal>=0 ) {
						if ( GetAttackPoint( &x,&y,&z )==TRUE ) {
							StartSkill( x,y,z, 0,0,0, SKILL_TRIPLE_IMPACT );
							SetDynLight( x,y,z , 100, 0,0,0, 400 );

							switch( rand()%3 ) {
								case 0:
									SkillPlaySound( SKILL_SOUND_SKILL_SHADOW_STRIKE1	 , pX,pY,pZ );
									break;
								case 1:
									SkillPlaySound( SKILL_SOUND_SKILL_SHADOW_STRIKE2	 , pX,pY,pZ );
									break;
								case 2:
									SkillPlaySound( SKILL_SOUND_SKILL_SHADOW_STRIKE3	 , pX,pY,pZ );
									break;
							}
						}
						AttackCritcal = 1;
					}
					else {
						//미스 소리
						PlayWaponSoundDirect( pX,pY,pZ , 13 );
						//WeaponPlaySound( this );
					}

					if ( lpCurPlayer==this && (SkillEventDamageCount+1)<Shadow_Master_ShadowNum[point-1] ) {
						x = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
						if ( !x )	
							lpCurPlayer->AttackCritcal = -1;				//빗나감
						else
							lpCurPlayer->AttackCritcal = 0;

						SkillEventDamageCount++;
					}
					break;
				}
			}
		}
		break;

	//아처
	case SKILL_PLAY_RECALL_WOLVERIN:
		SkillPlaySound( SKILL_SOUND_SKILL_RECALL_WOLVERIN , pX,pY,pZ );
		break;

	case SKILL_PLAY_PHOENIX_SHOT:
		if ( chrAttackTarget && point ) {

			cnt = frame-MotionInfo->StartFrame*160;

			if ( MotionInfo->EventFrame[1]<=(DWORD)cnt ) {
				GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
				Pos1.x = pX+GeoResult_X;
				Pos1.y = pY+GeoResult_Y;
				Pos1.z = pZ+GeoResult_Z;
				Pos2.x = chrAttackTarget->pX;
				Pos2.y = chrAttackTarget->pY+24*fONE;
				Pos2.z = chrAttackTarget->pZ;
				SkillSagittarionPhoneixShot( this, &Pos1 , &Pos2 );

				//ChargingFlag

				if ( this==lpCurPlayer ) {

					SkillStopSound(SKILL_SOUND_SKILL_CHARGING);

					if ( ChargingFlag!=0 ) {
						dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , FALSE );
					}
					else {
						rect.left = -50;
						rect.right = 50;
						rect.top = 0;
						rect.bottom=300;
						rect.bottom+=20;
						rect.bottom += 20;

						//범위형 공격 범위 선정 (박스)
						dm_SelectRangeBox( lpCurPlayer , &rect , FALSE );
						//범위공격 설정후 전송
						dm_SendRangeDamage( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 0 ,0, 0, 0, 0, lpCurPlayer->AttackSkil );
					}
					lpCurPlayer->MotionLoopSpeed =		GetAttackSpeedFrame( 7 );
					lpCurPlayer->MotionLoop = 1;

					MouseButton[1] = 0;
					CancelAttack();
				}
				SkillPlaySound( SKILL_SOUND_SKILL_PHOENIX_SHOT	 , pX,pY,pZ );

			}
			else {
				if ( this==lpCurPlayer ) ChargingFlag = 0;
			}
		}
		break;

	case SKILL_PLAY_FORCE_OF_NATURE:
 		if ( point ) {
			SkillSagittarionForceOfNature1( this , (float)Force_Of_Nature_Time[point-1] );
		}
		break;
	//나이트
	case SKILL_PLAY_DIVINE_PIERCING:
 		if ( chrAttackTarget && point ) {
			if ( AttackCritcal>=0 )	SkillSaintDivinePiercing( this );


			if ( Divine_Piercing_AttackNum[point-1]>=7 ) {
				dwEventFrameExt[0] = (81-10+MotionInfo->StartFrame)*160;
				dwEventFrameExt[1] = (102-10+MotionInfo->StartFrame)*160;
				dwEventFrameExt[2] = (120-10+MotionInfo->StartFrame)*160;
			}
			else if ( Divine_Piercing_AttackNum[point-1]>=5 ) {
				dwEventFrameExt[0] = (227-150+MotionInfo->StartFrame)*160;
			}


			if ( MotionEvent==Divine_Piercing_AttackNum[point-1] && AttackCritcal>=0 )
				SkillPlaySound( SKILL_SOUND_SKILL_DVINE_PIERCING	 , pX,pY,pZ );
			else
				WeaponPlaySound( this );


			if ( lpCurPlayer==this && MotionEvent<Divine_Piercing_AttackNum[point-1] ) {
				//temp = lpCurPlayer->smCharInfo.Attack_Rating;
				//lpCurPlayer->smCharInfo.Attack_Rating += Divine_Piercing_AddHit[point-1];				//명중력 보강
				cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, lpCurPlayer->AttackSkil , TRUE );
				//lpCurPlayer->smCharInfo.Attack_Rating = temp;

				if ( !cnt )	
					lpCurPlayer->AttackCritcal = -1;				//빗나감
				else
					lpCurPlayer->AttackCritcal = 0;
			}

		}
		break;
	case SKILL_PLAY_GODLY_SHIELD:
 		if ( point ) {
			SkillSaintGodlyShield( this , (float)Godly_Shield_Time[point-1] );
		}
		break;
	case SKILL_PLAY_GODS_BLESS:
		break;

	case SKILL_PLAY_SWORD_OF_JUSTICE:
 		if ( point ) {
			SkillSwordOfUstice( this );
		}
		break;

	//아탈란타
	case SKILL_PLAY_HALL_OF_VALHALLA:
 		if ( point ) {
			SkillValhallaHallOfValhalla1( this );
			SkillValhallaHallOfValhallaHandEffect(this,(float)Hall_Of_Valhalla_Time[point-1]);
		}
		break;
	case SKILL_PLAY_X_RAGE:
		if ( chrAttackTarget && point ) {
			GetMoveLocation( 0 , 0, 24*fONE , 0, Angle.y , 0 );
			Pos1.x = pX+GeoResult_X;
			Pos1.y = pY+GeoResult_Y;
			Pos1.z = pZ+GeoResult_Z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+40*fONE;
			Pos2.z = chrAttackTarget->pZ;
			SkillValhallaXRage( &Pos1 , &Pos2 );

			switch ( rand()%3 ) {
			case 0:
				SkillPlaySound( SKILL_SOUND_SKILL_EXTREM_RAGE1	 , pX,pY,pZ );
				break;
			case 1:
				SkillPlaySound( SKILL_SOUND_SKILL_EXTREM_RAGE2	 , pX,pY,pZ );
				break;
			case 2:
				SkillPlaySound( SKILL_SOUND_SKILL_EXTREM_RAGE3	 , pX,pY,pZ );
				break;
			}
		}
		break;
	case SKILL_PLAY_FROST_JAVELIN:
		if ( point ) {
			SkillParticle_FrostJavelin( this , (float)Frost_Javelin_Time[point-1] );
/*
			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
			Pos1.x = pX+GeoResult_X;
			Pos1.y = pY+GeoResult_Y;
			Pos1.z = pZ+GeoResult_Z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+40*fONE;
			Pos2.z = chrAttackTarget->pZ;
			SkillFrostJavelin( &Pos1 , &Pos2 );
*/
		}
		break;
	case SKILL_PLAY_VENGEANCE:
		if ( chrAttackTarget && point ) {
			GetMoveLocation( 0 , 24*fONE, 24*fONE , 0, Angle.y , 0 );
			Pos1.x = pX+GeoResult_X;
			Pos1.y = pY+GeoResult_Y;
			Pos1.z = pZ+GeoResult_Z;
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY+40*fONE;
			Pos2.z = chrAttackTarget->pZ;
			if ( AttackCritcal>=0 ) SkillVengeance( &Pos1 , &Pos2 );

			if ( this==lpCurPlayer && MotionEvent==1 ) {
				cnt = dm_SendTransDamage( chrAttackTarget , 0,0 , 0, 0, AttackSkil , TRUE );
				if ( !cnt )
					AttackCritcal = -1;				//빗나감
			}
			if ( MotionEvent==1 )
				SkillPlaySound( SKILL_SOUND_SKILL_VENGEANCE1	 , pX,pY,pZ );
			else
				SkillPlaySound( SKILL_SOUND_SKILL_VENGEANCE2	 , pX,pY,pZ );
		}
		break;

	//프리스티스
	case SKILL_PLAY_GLACIAL_SPIKE:
 		if ( point && MotionEvent==1 ) {
			SkillCelestialGlacialSpike( this );

			GetMoveLocation( 0 , 0, 64*fONE , 0, Angle.y , 0 );
			SetDynLight( pX+GeoResult_X,pY,pZ+GeoResult_Z, 0, 0,100,0, 700 );

			if ( this==lpCurPlayer ) {
				rect.left = -50;
				rect.right = 50;
				rect.top = 0;
				rect.bottom=300;
				rect.bottom+=20;
				rect.bottom += 20;

				//범위형 공격 범위 선정 (박스)
				dm_SelectRangeBox( lpCurPlayer , &rect , FALSE );
				//범위공격 설정후 전송
				dm_SendRangeDamage( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 0 ,
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
					0, 0, lpCurPlayer->AttackSkil );
			}

			if ( rand()%2 ) 
				SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE1	 , pX,pY,pZ );
			else
				SkillPlaySound( SKILL_SOUND_SKILL_GLACIAL_SPIKE2	 , pX,pY,pZ );

		}
		break;
	case SKILL_PLAY_REGENERATION_FIELD:
 		if ( point  ) {
			SkillCelestialRegnerationField( this , 2.0f );

			if ( this==lpCurPlayer ) {
				//cnt = frame-MotionInfo->StartFrame*160;
				//if ( MotionInfo->EventFrame[1]<=(DWORD)cnt ) {
				if ( MouseButton[1] && cSkill.SearchContiueSkill(SKILL_REGENERATION_FIELD)  ) {
					//마우스 버튼 누르고 있으면 동작 반복
					frame = MotionInfo->StartFrame*160+MotionInfo->EventFrame[0];
				}
				else {
					cSkill.CancelContinueSkill( SKILL_REGENERATION_FIELD );
				}
			}
			else {
				cnt = Regeneration_Field_Area[point-1];
				cnt *= cnt;
				if ( GetDistanceDbl( pX , pZ , lpCurPlayer->pX , lpCurPlayer->pZ )<cnt && abs( lpCurPlayer->pY-pY )<16*fONE ) {
					cSkill.Regeneration_Field( 5 , point , 1 );		//재생력 추가
				}
			}
		}
		break;
	case SKILL_PLAY_CHAIN_LIGHTNING:
		if ( chrAttackTarget && point ) {

			//범위형 공격 범위 선정 (체인라이트닝)
			//dm_SelectDamageCount( this , chrAttackTarget , Chain_Lightning_Num[ point-1 ] , Chain_Lightning_Range[point-1] );
			dm_SelectDamageChainCount( this , chrAttackTarget , Chain_Lightning_Num[ point-1 ] , Chain_Lightning_Range[point-1] );

			if ( dmSelected_CharCnt>0 ) {
				if ( this==lpCurPlayer ) {
					//범위공격 설정후 전송
					dm_SendRangeDamage( pX,pY,pZ, 0 ,
						cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
						cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
						0, 0, AttackSkil );
				}

				SkillCelestialChainLighting( lpSelected_Char , dmSelected_CharCnt );
				
				if ( rand()%2 )
					SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LIGHTNING1	 , pX,pY,pZ );		//마법 소리
				else
					SkillPlaySound( SKILL_SOUND_SKILL_CHAIN_LIGHTNING2	 , pX,pY,pZ );		//마법 소리
			}
		}
		break;

	case SKILL_PLAY_SUMMON_MUSPELL:
 		if ( point ) {
			SkillCelestialMusPel(this,(float)Summon_Muspell_Time[point-1],(float)Summon_Muspell_Attack_Delay[point-1]);
			SkillPlaySound( SKILL_SOUND_SKILL_MUSPELL2	 , pX,pY,pZ );
		}
		break;

	//메지션
	case SKILL_PLAY_FIRE_ELEMENTAL:
 		if ( point ) {

		}
		break;
	case SKILL_PLAY_FLAME_WAVE:
		if ( point ) {
			SkillArchMageFlameWave(this);

			if ( rand()%2 )
				SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE1 , pX,pY,pZ );
			else
				SkillPlaySound( SKILL_SOUND_SKILL_FLAME_WAVE2 , pX,pY,pZ );

			if ( this==lpCurPlayer && MotionEvent==1 ) {

				rect.left = -60;
				rect.right = 60;
				rect.top = 0;
				rect.bottom=300;
				rect.bottom+=20;
				rect.bottom += 20;

				//범위형 공격 범위 선정 (박스)
				dm_SelectRangeBox( lpCurPlayer , &rect , FALSE );
				//범위공격 설정후 전송
				dm_SendRangeDamage( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, 0 ,
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
					0, 0, lpCurPlayer->AttackSkil );

			}

		}
		break;
	case SKILL_PLAY_DISTORTION:
		if ( point ) {

		}
		break;

	case SKILL_PLAY_METEO:
		//메테오
		if ( chrAttackTarget && point ) {
			Pos2.x = chrAttackTarget->pX;
			Pos2.y = chrAttackTarget->pY;
			Pos2.z = chrAttackTarget->pZ;
			SkillArchMageMeteo(  &Pos2 );

			if ( this==lpCurPlayer && MotionEvent<3 ) {
				//범위형 공격 범위 선정 (원)
				dm_SelectRange( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ, Meteo_Area[point-1] , FALSE );
				//범위공격 설정후 전송
				dm_SendRangeDamage( chrAttackTarget->pX, chrAttackTarget->pY, chrAttackTarget->pZ,  0 , 
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[0],
					cInvenTory.InvenItem[ sInven[0].ItemIndex-1 ].sItemInfo.Damage[1],
					0,0, lpCurPlayer->AttackSkil );
			}

			SkillPlaySound( SKILL_SOUND_SKILL_METEO1 , pX,pY,pZ );
		}
		break;

	default:
		if ( IsShamanPlay( AttackSkil&0xFF ) )
			return EventShamanSkill( this );
		if ( IsMartialArtistPlay( AttackSkil&0xFF ) )
			return EventMartialArtistSkill( this );
		if ( IsTierFivePlay( AttackSkil&0xFF ) )
			return EventTierFiveSkill( this );
		return EventAssassinSkill( this );
	}
	//★이름

	return TRUE;
}

