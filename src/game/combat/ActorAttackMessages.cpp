#include "core/text/BoundedText.h"
#include <cstdio>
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
#include "game/combat/CombatRules.h"
#include "Server/svr_Damage.h"
#include "Server/onserver.h"
#include "presentation/ui/maps/FullZoomMap.h"		// pluto Try to not open the map when he died

#include "game/actors/ActorLoadingState.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "game/actors/ActorGameplayState.h"

DWORD smCHAR::GetAttackTrans_XorCode()
{
	return dwObjectSerial ^ lpCurPlayer->smCharInfo.dwObjectSerial ^
		(Priston::Platform::RuntimePointerKey32(this) >> 8);
}

int smCHAR::ResetAttackTrans()
{

	AttackTrans.code = GetAttackTrans_XorCode();
	return TRUE;
}

int smCHAR::XorAttackTrans()
{
	int cnt,len;
	DWORD dwCode;

	len = (sizeof(TRANS_ATTACKDATA)/sizeof(DWORD));//+2;
	DWORD *lpdwBuff = (DWORD *)&AttackTrans;

	dwCode = GetAttackTrans_XorCode();

	lpdwBuff[0] ^= dwCode;
	lpdwBuff[1] ^= dwCode;

	for( cnt=2;cnt<len;cnt++ )  {
		lpdwBuff[cnt] ^= dwCode;
		dwCode += dwCode;
	}

	return TRUE;
}

int smCHAR::SendTransAttack( smCHAR *lpChar , smWINSOCK *lpsmsock , int AttackCode , int Add_Damage ,int Resistance )
{
	TRANS_ATTACKDATA	TransAttackData;
	smWINSOCK	*lpsmSendSock;
	rsPLAYINFO *lpPlayInfo = 0;
	char szDispDamage[128];
	smTRANS_COMMAND	smTransCommand;

	int	pow;

	int temp;
	int	accuracy;

#ifndef _W_SERVER
	//클라이언트 로그 파일 기록
	Record_ClinetLogFile( "Older attack packets - ::SendTransAttack " );
	quit = 1;
	return TRUE;
#endif
/*
	if ( this==lpCurPlayer && 
		(abs(dwPlayTime-dwLastMouseMoveTime)>1024*60*3 ||
		 abs(dwPlayTime-dwLastCharMoveTime)>1024*60*3 || 
		 abs(dwFuncChkTime-dwPlayTime)>14*60*1024 ) ||
		 RestartPlayCount!=0 ) {
		//2~3분 이상 마우스 움직임 없을땐 공격 무효 ( 보츠 플레이 자동 방어 )
		//2~3분 이상 캐릭터 제자리에 서있을때 공격 무효 ( 보츠 플레이 자동 방어 )
		return FALSE;
	}
*/
/*
	if ( smConfig.DebugMode ) {
		//스킬 테스트
		if ( lpChar && VRKeyBuff[ VK_CONTROL ] && MouseButton[1] ) {
			//범위형 공격
			//BeginSkill( SKILL_PLAY_METEO , 0 , lpChar ,0,0,0 );
			AddChatBuff( "메테오 사용불가~ 메롱" );
			return TRUE;
		}
	}
*/

	if ( lpsmsock ) {
		lpPlayInfo = (rsPLAYINFO *)lpsmsock->ExtData1;
	}

	TransAttackData.code = smTRANSCODE_ATTACKDATA;
	TransAttackData.size = sizeof(TRANS_ATTACKDATA);

	TransAttackData.x = pX;
	TransAttackData.y = pY;
	TransAttackData.z = pZ;

	TransAttackData.AttackState = 1;
	TransAttackData.AttackSize  = 48*fONE;
	TransAttackData.Power		= GetRandomPos( smCharInfo.Attack_Damage[0] , smCharInfo.Attack_Damage[1] );

	TransAttackData.sRating[0] = smCharInfo.Level;
	TransAttackData.sRating[1] = smCharInfo.Attack_Rating;

	if ( PlayHolyMind[1]>0 )		//공격력 감소 - 홀리마인드
		TransAttackData.Power -= ((TransAttackData.Power*PlayHolyMind[0])/100);

	if ( !lpPlayInfo ) return FALSE;


	//종성 아이템 시간종료 확인
	if (  lpPlayInfo->dwSiegeItem_Scroll_Time && lpPlayInfo->dwSiegeItem_Scroll_Time<dwPlayServTime ) {
		lpPlayInfo->dwSiegeItem_Scroll_Code = 0;
		lpPlayInfo->dwSiegeItem_Scroll_Time = 0;
	}
	if (  lpPlayInfo->dwSiegeItem_Stone1_Time && lpPlayInfo->dwSiegeItem_Stone1_Time<dwPlayServTime ) {
		lpPlayInfo->dwSiegeItem_Stone1_Code = 0;
		lpPlayInfo->dwSiegeItem_Stone1_Time = 0;
	}

	if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_B ) {
		//공성 타워크리스탈 (아이스)
		TransAttackData.sRating[0] = -SKILL_PLAY_ICE_CRYSTAL;
		TransAttackData.sRating[1] = 3;
	}
	else if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_G ) 
	{
		//공성 타워크리스탈 (전기)
		TransAttackData.sRating[0] = -SKILL_PLAY_LIGHTNING_CRYSTAL;
		TransAttackData.sRating[1] = 2;
	}
	else if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_R ) {
		//공성 타워크리스탈 (불)
		TransAttackData.sRating[0] = -SKILL_PLAY_FIRE_CRYSTAL;
		TransAttackData.sRating[1] = 1;
	}

	if ( lpPlayInfo->dwSiegeItem_Stone1_Code && lpPlayInfo->dwSiegeItem_Stone1_Code==smCharInfo.dwCharSoundCode ) {
		//크리스탈 저항석
		TransAttackData.Power /= 2;		//공격력 절반
		TransAttackData.sRating[0] = smCharInfo.Level;
		TransAttackData.sRating[1] = smCharInfo.Attack_Rating;
	}

	if ( lpPlayInfo->dwSiegeItem_Scroll_Code==(sinBC1|sin01) ) {	//무적스크롤
		if ( lpPlayInfo->Position.Area==rsCASTLE_FIELD ) return FALSE;
	}
	if ( lpPlayInfo->dwSiegeItem_Scroll_Code==(sinBI1|sin05) )		//무적스크롤
		return FALSE;


	if ( lpPlayInfo->dwSiegeItem_Scroll_Code==(sinBC1|sin03) ) {	//추가 회피
		if ( lpPlayInfo->Position.Area==rsCASTLE_FIELD ) {
			if ( (rand()%100)<(int)lpPlayInfo->dwSiegeItem_Scroll_Param ) {
#ifdef DISP_DAMAGE
				if ( lpPlayInfo->AdminMode>2 ) {
					std::snprintf( szDispDamage , Priston::Text::Capacity(szDispDamage), ">%s 공격 추가회피 ( Evade Scroll[%d] )" , smCharInfo.szName , lpPlayInfo->dwSiegeItem_Scroll_Param );
					rsDisplayDamgeToClient( lpPlayInfo , szDispDamage );
				}
#endif
				//추가회피 정보 클라리언트에 출력
				smTransCommand.code = smTRANSCODE_SUCCESS_EVATION;
				smTransCommand.size = sizeof( smTRANS_COMMAND );
				smTransCommand.WParam = 0;
				smTransCommand.LParam = lpPlayInfo->dwSiegeItem_Scroll_Code;
				smTransCommand.SParam = dwObjectSerial;
				smTransCommand.EParam = 0;
				lpPlayInfo->lpsmSock->Send( (char *)&smTransCommand , smTransCommand.size , TRUE );
				return FALSE;
			}
		}
	}

	if ( lpPlayInfo->dwSiegeItem_Scroll_Code==(sinBI1|sin07) ) {	//추가 회피
		if ( (rand()%100)<(int)lpPlayInfo->dwSiegeItem_Scroll_Param ) {
#ifdef DISP_DAMAGE
			if ( lpPlayInfo->AdminMode>2 ) {
				std::snprintf( szDispDamage , Priston::Text::Capacity(szDispDamage), ">%s 공격 추가회피 ( Evade Scroll[%d] )" , smCharInfo.szName , lpPlayInfo->dwSiegeItem_Scroll_Param );
				rsDisplayDamgeToClient( lpPlayInfo , szDispDamage );
			}
#endif
			//추가회피 정보 클라리언트에 출력
			smTransCommand.code = smTRANSCODE_SUCCESS_EVATION;
			smTransCommand.size = sizeof( smTRANS_COMMAND );
			smTransCommand.WParam = 0;
			smTransCommand.LParam = lpPlayInfo->dwSiegeItem_Scroll_Code;
			smTransCommand.SParam = dwObjectSerial;
			smTransCommand.EParam = 0;
			lpPlayInfo->lpsmSock->Send( (char *)&smTransCommand , smTransCommand.size , TRUE );
			return FALSE;
		}
	}

	if ( lpPlayInfo->dwSkill_PhysicalAbsorb_Time ) {	//공격력 감소 (흡수력 미리적용)- 피지컬 사용
		if ( lpPlayInfo->dwSkill_PhysicalAbsorb_Time>dwPlayServTime ) {
			TransAttackData.Power -= lpPlayInfo->dwSkill_PhysicalAbsorb_Param;
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_PhysicalAbsorb_Time = 0;
			lpPlayInfo->dwSkill_PhysicalAbsorb_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_MetalArmor_Time ) {	//공격력 감소 (흡수력 미리적용)- 메탈아머 사용
		if ( lpPlayInfo->dwSkill_MetalArmor_Time>dwPlayServTime ) {
			TransAttackData.Power -= lpPlayInfo->dwSkill_MetalArmor_Param;
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_MetalArmor_Time = 0;
			lpPlayInfo->dwSkill_MetalArmor_Param = 0;
		}
	}


	if ( lpPlayInfo->dwSkill_HolyBody_Time ) {	//언데드 x% 공격력 감소 (흡수력 미리적용)- 홀리바디 사용
		if ( lpPlayInfo->dwSkill_HolyBody_Time>dwPlayServTime ) {
			if ( smCharInfo.Brood==smCHAR_MONSTER_UNDEAD ) {
				TransAttackData.Power -= (TransAttackData.Power*lpPlayInfo->dwSkill_HolyBody_Param)/100;
				if ( TransAttackData.Power<0 ) return FALSE;
			}
		}
		else {
			lpPlayInfo->dwSkill_HolyBody_Time = 0;
			lpPlayInfo->dwSkill_HolyBody_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_ExtreamShield_Time ) {	//블럭율증가 - 익스트림 쉴드
		if ( lpPlayInfo->dwSkill_ExtreamShield_Time>dwPlayServTime ) {
			TransAttackData.AttackState |= (lpPlayInfo->dwSkill_ExtreamShield_Param<<16);
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_ExtreamShield_Time = 0;
			lpPlayInfo->dwSkill_ExtreamShield_Param = 0;
		}
	}


	if ( lpPlayInfo->dwSkill_DivineInhalation_Time && smCharInfo.Brood==smCHAR_MONSTER_UNDEAD ) {	//블럭시 생명력
		if ( lpPlayInfo->dwSkill_DivineInhalation_Time>dwPlayServTime ) {

			temp = smCharInfo.Resistance[sITEMINFO_BIONIC];
			if ( temp ) {
				if ( temp>=100 ) temp=100;
				if ( temp<=-100 ) temp=-100;
				temp = ( SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Life>()[lpPlayInfo->dwSkill_DivineInhalation_Param]*temp)/100;
				temp &= 0xFF;
				temp |= SkillLevels<SKILL_DIVINE_INHALATION, SkillColumn::Block>()[lpPlayInfo->dwSkill_DivineInhalation_Param]<<8;
				if ( temp ) {
					TransAttackData.AttackState |= (temp<<16);
				}
			}
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_DivineInhalation_Time = 0;
			lpPlayInfo->dwSkill_DivineInhalation_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_VirtualLife_Time ) {	//가상 생명력을 높여서 공격력 감소
		if ( lpPlayInfo->dwSkill_VirtualLife_Time>dwPlayServTime ) {
			TransAttackData.Power -= (TransAttackData.Power*lpPlayInfo->dwSkill_VirtualLife_Param)/100;
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_VirtualLife_Time = 0;
			lpPlayInfo->dwSkill_VirtualLife_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_EnergyShield_Time ) {	//에너지쉴드 공격력 감소
		if ( lpPlayInfo->dwSkill_EnergyShield_Time>dwPlayServTime ) {
			temp = (TransAttackData.Power*lpPlayInfo->dwSkill_EnergyShield_Param)/100;
			TransAttackData.Power -= temp;
			TransAttackData.AttackState |= (temp<<16);
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_EnergyShield_Time = 0;
			lpPlayInfo->dwSkill_EnergyShield_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_Compulsion_Time ) {	//Compulsion 흡수력 추가
		if ( lpPlayInfo->dwSkill_Compulsion_Time>dwPlayServTime ) {
			TransAttackData.Power -= lpPlayInfo->dwSkill_Compulsion_Param;
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_Compulsion_Time = 0;
			lpPlayInfo->dwSkill_Compulsion_Param = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_Berserker_Time ) {	//버서커 흡수력 감소
		if ( lpPlayInfo->dwSkill_Berserker_Time>dwPlayServTime ) {
			TransAttackData.Power -= SkillLevels<SKILL_BERSERKER, SkillColumn::SubAbsorb>()[lpPlayInfo->dwSkill_Berserker_Param];
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_Berserker_Time = 0;
			lpPlayInfo->dwSkill_Berserker_Param = 0;
		}
	}
	if ( !rsAbsorbByBuff( lpPlayInfo->dwSkill_BloodyBerserker_Time , lpPlayInfo->dwSkill_BloodyBerserker_Param , SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Absorb>().data() , TransAttackData.Power ) ||
		!rsAbsorbByBuff( lpPlayInfo->dwSkill_RainMaker_Time , lpPlayInfo->dwSkill_RainMaker_Param , SkillLevels<SKILL_RAIN_MAKER, SkillColumn::Absorb>().data() , TransAttackData.Power ) ||
		!rsAbsorbByBuff( lpPlayInfo->dwSkill_NervesOfSteel_Time , lpPlayInfo->dwSkill_NervesOfSteel_Param , SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>().data() , TransAttackData.Power ) ||
		!rsAbsorbByBuff( lpPlayInfo->dwSkill_Amplified_Time , lpPlayInfo->dwSkill_Amplified_Param , SkillLevels<SKILL_AMPLIFIED, SkillColumn::Absorb>().data() , TransAttackData.Power ) )
		return FALSE;
	

	if ( rsBuffEvades( lpPlayInfo , lpPlayInfo->dwSkill_Vague_Time , lpPlayInfo->dwSkill_Vague_Param , SkillLevels<SKILL_VAGUE, SkillColumn::EvasionPercent>().data() , SKILL_PLAY_VAGUE , dwObjectSerial , smCharInfo.szName ) )
		return FALSE;
	if ( rsBuffEvades( lpPlayInfo , lpPlayInfo->dwSkill_SummonRamiel_Time , lpPlayInfo->dwSkill_SummonRamiel_Param , SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Block>().data() , SKILL_PLAY_SUMMON_RAMIEL , dwObjectSerial , smCharInfo.szName ) )
		return FALSE;
	if ( rsBuffEvades( lpPlayInfo , lpPlayInfo->dwSkill_Alas_Time , lpPlayInfo->dwSkill_Alas_Param , SkillLevels<SKILL_ALAS, SkillColumn::Evasion>().data() , SKILL_PLAY_ALAS , dwObjectSerial , smCharInfo.szName ) )
		return FALSE;

	if ( lpPlayInfo->dwSkill_GodlyShied_Time ) {	//공격력 감소 (흡수력 미리적용)- 가들리쉴드사용
		if ( lpPlayInfo->dwSkill_GodlyShied_Time>dwPlayServTime ) {
			TransAttackData.Power -= (TransAttackData.Power*SkillLevels<SKILL_GODLY_SHIELD, SkillColumn::AbsorbPercent>()[lpPlayInfo->dwSkill_GodlyShied_Param])/100;
			if ( TransAttackData.Power<0 ) return FALSE;
		}
		else {
			lpPlayInfo->dwSkill_GodlyShied_Time = 0;
			lpPlayInfo->dwSkill_GodlyShied_Param = 0;
		}
	}


	//홀오브발할라 추가회피
	if ( lpPlayInfo->dwSkill_HallOfValhalla_Time ) {
		if ( lpPlayInfo->dwSkill_HallOfValhalla_Time>dwPlayServTime ) {
			if ( (rand()%100)<(int)lpPlayInfo->wSkill_HallOfValhalla_Param[0] ) {
#ifdef DISP_DAMAGE
				if ( lpPlayInfo->AdminMode>2 ) {
					std::snprintf( szDispDamage , Priston::Text::Capacity(szDispDamage), ">%s 공격 추가회피 ( Hall of Valhalla [%d] )" , smCharInfo.szName , lpPlayInfo->wSkill_HallOfValhalla_Param[0] );
					rsDisplayDamgeToClient( lpPlayInfo , szDispDamage );
				}
#endif
				//추가회피 정보 클라리언트에 출력
				smTransCommand.code = smTRANSCODE_SUCCESS_EVATION;
				smTransCommand.size = sizeof( smTRANS_COMMAND );
				smTransCommand.WParam = 0;
				smTransCommand.LParam = SKILL_PLAY_HALL_OF_VALHALLA;
				smTransCommand.SParam = dwObjectSerial;
				smTransCommand.EParam = 0;
				lpPlayInfo->lpsmSock->Send( (char *)&smTransCommand , smTransCommand.size , TRUE );

				return FALSE;		//추가 회피 판정
			}
		}
		else {
			lpPlayInfo->dwSkill_HallOfValhalla_Time = 0;
		}
	}

	if ( lpPlayInfo->dwSkill_SummonMuspell_Time ) {	//서몬 무스펠
		if ( lpPlayInfo->dwSkill_SummonMuspell_Time>dwPlayServTime ) {

			if ( (rand()%100)<SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::BlockPercent>()[ lpPlayInfo->dwSkill_SummonMuspell_Param ] ) {
#ifdef DISP_DAMAGE
				if ( lpPlayInfo->AdminMode>2 ) {
					std::snprintf( szDispDamage , Priston::Text::Capacity(szDispDamage), ">%s 공격 추가 회피 ( Summon Muspell [%d] )" , smCharInfo.szName , SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::BlockPercent>()[ lpPlayInfo->dwSkill_SummonMuspell_Param ] );
					rsDisplayDamgeToClient( lpPlayInfo , szDispDamage );
				}
#endif
				//추가회피 정보 클라리언트에 출력
				smTransCommand.code = smTRANSCODE_SUCCESS_EVATION;
				smTransCommand.size = sizeof( smTRANS_COMMAND );
				smTransCommand.WParam = 0;
				smTransCommand.LParam = SKILL_PLAY_SUMMON_MUSPELL;
				smTransCommand.SParam = dwObjectSerial;
				smTransCommand.EParam = 0;
				lpPlayInfo->lpsmSock->Send( (char *)&smTransCommand , smTransCommand.size , TRUE );

				return FALSE;
			}
			if ( smCharInfo.Brood==smCHAR_MONSTER_UNDEAD ) {
				//언데드 공격력 흡수
				temp = (TransAttackData.Power*SkillLevels<SKILL_SUMMON_MUSPELL, SkillColumn::UndeadAbsorbPercent>()[lpPlayInfo->dwSkill_SummonMuspell_Param])/100;
				TransAttackData.AttackState |= (temp<<16);
				if ( TransAttackData.Power<0 ) return FALSE;
			}
		}
		else {
			lpPlayInfo->dwSkill_SummonMuspell_Time = 0;
			lpPlayInfo->dwSkill_SummonMuspell_Param = 0;
		}
	}


	if ( lpPlayInfo->dwBlessSkill_Code ) {
		if ( lpPlayInfo->dwBlessSkill_Code==SKILL_PLAY_BLESS_ABSORB ) {	//클랜스킬 (흡수)
			if ( lpPlayInfo->dwBlessSkill_Time>dwPlayServTime ) {
				TransAttackData.Power -= lpPlayInfo->dwBlessSkill_Param;
				if ( TransAttackData.Power<0 ) return FALSE;
			}
			else {
				lpPlayInfo->dwBlessSkill_Code = 0;
				lpPlayInfo->dwBlessSkill_Time = 0;
			}
		}
		else if ( lpPlayInfo->dwBlessSkill_Code==SKILL_PLAY_BLESS_EVADE ) 
		{	//클랜스킬 (이베이드)
			if ( lpPlayInfo->dwBlessSkill_Time>dwPlayServTime ) {

				if ( (rand()%100)<(int)lpPlayInfo->dwBlessSkill_Param ) {
#ifdef DISP_DAMAGE
					if ( lpPlayInfo->AdminMode>2 ) {
						std::snprintf( szDispDamage , Priston::Text::Capacity(szDispDamage), ">%s 공격 추가 회피 ( Clan Skill [%d] )" , smCharInfo.szName , lpPlayInfo->dwBlessSkill_Param );
						rsDisplayDamgeToClient( lpPlayInfo , szDispDamage );
					}
#endif
					//추가회피 정보 클라리언트에 출력
					smTransCommand.code = smTRANSCODE_SUCCESS_EVATION;
					smTransCommand.size = sizeof( smTRANS_COMMAND );
					smTransCommand.WParam = 0;
					smTransCommand.LParam = SKILL_PLAY_BLESS_EVADE;
					smTransCommand.SParam = dwObjectSerial;
					smTransCommand.EParam = 0;
					lpPlayInfo->lpsmSock->Send( (char *)&smTransCommand , smTransCommand.size , TRUE );

					return FALSE;
				}
			}
			else {
				lpPlayInfo->dwBlessSkill_Code = 0;
				lpPlayInfo->dwBlessSkill_Time = 0;
			}
		}
	}



	//해당 플레이어 흡수력 저주 걸렸음 ( 몬스터 공격력 증가 )
	if ( lpPlayInfo->dwCurse_Defence_Time ) {
		if ( lpPlayInfo->dwCurse_Defence_Time>dwPlayServTime ) 
			TransAttackData.Power += lpPlayInfo->dwCurse_Defence_Param;
		else
			lpPlayInfo->dwCurse_Defence_Time = 0;
	}

	//공격력 강화
	if ( PlayHolyPower[1] ) {
		TransAttackData.Power += (TransAttackData.Power*PlayHolyPower[0])/100;
	}


	//추가 데미지
	if ( Add_Damage ) {
		TransAttackData.Power += (TransAttackData.Power*Add_Damage)/100;
	}

	if ( AttackCritcal ) {
		TransAttackData.Power = Priston::Combat::CriticalPower(TransAttackData.Power);
		TransAttackData.AttackState = 2;			//크리티컬 데미지
	}

	//공격 효과
	if ( AttackEffect )
		TransAttackData.AttackState = 2;

	if ( TransAttackData.Power<1 ) TransAttackData.Power = 1;

	if ( this==lpCurPlayer && smConfig.DebugMode && smConfig.szFile_Player[0] ) {
		//몬스터 스킬 공격력 업
		if ( VRKeyBuff[VK_CONTROL] )
			TransAttackData.Power = 200;
		else
			TransAttackData.Power = 30;
	}
	else {
		if ( lpChar ) {
			switch( lpChar->smCharInfo.State ) {
				case smCHAR_STATE_ENEMY:
					//명중률을 리턴한다 
					dwBattleTime = dwPlayTime;						//전투 시간 기록


					temp = smCharInfo.Attack_Rating;
					//스카우트호크 ( 명중율 증가 )
					if ( HoSkillCode ) {
						switch( HoSkillCode ) {
						case SKILL_SCOUT_HAWK:
							pow = GetSkillPower( this , lpChar , 0,0,0 );
							if ( pow ) {
								smCharInfo.Attack_Rating += (smCharInfo.Attack_Rating*pow)/100;
							}
							break;
						}
					}
					accuracy = sinGetAccuracy( lpChar->smCharInfo.Level , lpChar->smCharInfo.Defence );
					smCharInfo.Attack_Rating = temp;
					if ( (rand()%100)>accuracy ) 
						return FALSE;		//방어율 실패
					break;

				case smCHAR_STATE_NPC:
					TransAttackData.AttackState = Resistance;
					Resistance = 0;
					break;
			}
		}
	}

	if ( Resistance ) {
		TransAttackData.AttackState |= (Resistance<<16);
		pow = Resistance>>4;
		if ( pow>0 && pow<512 ) {
			TransAttackData.Power += pow;			//속성 공격력 추가 ( 서버에서 추가된 공격력 따로 계산 )
		}
	}

	LastAttackDamage = TransAttackData.Power;			//최신 공격 데미지 기록
	TransAttackData.dwDestObjectSerial = dwObjectSerial;
	TransAttackData.dwTarObjectSerial = 0;
	TransAttackData.dwChkSum = TransAttackData.Power*2002 + (TransAttackData.x * TransAttackData.y * TransAttackData.z);// 조작 방지 코드
	lpsmSendSock = lpsmsock;


	if ( lpChar ) {
		if ( lpChar->TransSock )
			lpsmSendSock = lpChar->TransSock;

		if ( lpChar->ServerCode ) {
			lpsmSendSock = GetServerSock(lpChar->ServerCode);		//서버 코드 구하기
		}

		TransAttackData.dwTarObjectSerial = lpChar->dwObjectSerial;
		
		//처음 공격하는 캐릭한테만 체력바 출력
		if ( lpChar->smCharInfo.State==smCHAR_STATE_ENEMY && lpChar->smCharInfo.Life[1] && lpChar->smCharInfo.Life[0]==lpChar->smCharInfo.Life[1] ) {
			lpChar->EnableStateBar = TRUE;
		}
	}


	if ( lpsmSendSock ) {
		if ( !ServerMode ) {
			//보낸 공격력 기록
			Record_SendDamage( lpsmSendSock , TransAttackData.Power );
		}

		pow = TransAttackData.Power;

		if ( lpsmsock ) {
			TransAttackData.dwDamageChkSum = dm_GetDamgeChkSum_S2V( &TransAttackData );
		}

		if ( lpsmSendSock->Send2( (char *)&TransAttackData , TransAttackData.size , TRUE ) ) {
			return pow;
		}
	}


	return FALSE;
}

int	Ptect_IncAttackCount( int Flag )
{
	DWORD	rc;
	smTRANS_COMMAND	smTransCommand;

	rc = Ptect_RestartCounter^Ptect_RestartMask;
	Ptect_RestartMask = dwPlayTime;

	switch( Flag ) {
		case -1:
			rc = 0;
			break;
		case 0:
			rc ++;
			break;
	}

	if ( rc>160 ) {
		//서버에 경고 보냄
		smTransCommand.code = smTRANSCODE_WARNING_BLINK_ATT;
		smTransCommand.size = sizeof(smTRANS_COMMAND);
		smTransCommand.WParam = rc;
		smTransCommand.LParam = 0;
		smTransCommand.SParam = 0;
		smTransCommand.EParam = 0;
		if ( smWsockDataServer ) smWsockDataServer->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
		rc = 0;
	}

	rc = rc^Ptect_RestartMask;
	Ptect_RestartCounter = rc;

	return TRUE;
}

DWORD Ptect_GetAttackCount()
{
	DWORD	rc;
	rc = Ptect_RestartCounter^Ptect_RestartMask;
	Ptect_RestartMask = dwPlayTime;
	Ptect_RestartCounter = rc^Ptect_RestartMask;

	return rc;
}

