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

int smCHAR::RecvPlayData2( char *lpData )
{
	smPLAYDATA *lpPlayData;
	int RecvCode;
	int cnt;
	int len;
	int LastBuffPosi_End;
	int act;
	char *lpBuff;
	int	Code,Size;
	smCHAR	*lpChar;

	RecvCode = ((int *)lpData)[1];

	switch( RecvCode ) {
	case smTRANSCODE_PLAYDATA1:
		//게임 진행 수신
		lpPlayData = (smPLAYDATA *)lpData;

		act = lpPlayData->angle[3];
		//위치를 받아 예측데이타를 만들어 넣는다
		MakePlayBuffFromPosi( lpPlayData->x , lpPlayData->y , lpPlayData->z ,lpPlayData->angle[0] , lpPlayData->angle[1], lpPlayData->angle[2], act );
		MoveCnt = 0;

/*
		if ( PlayBuffCnt==PlayBuffPosi_End ) {

			pX = lpPlayData->x;
			pY = lpPlayData->y;
			pZ = lpPlayData->z;

			Angle.x = lpPlayData->angle[0] & ANGCLIP;
			Angle.y = lpPlayData->angle[1] & ANGCLIP;
			Angle.z = lpPlayData->angle[2] & ANGCLIP;
			act = lpPlayData->angle[3];

			if ( act!=action ) {//|| ( act!=CHRMOTION_WALK && act!=CHRMOTION_STAND ) )
				if ( Pattern )
					ChangeMotion( act );
				else
					act = 0;
			}

			action = act;

			MoveCnt = 0;
			dwTarget = 0;
			//PlayBuffCnt = PlayBuffPosi_End;
		}
*/
		LastPlayDataType = 1;			//원거리 교신
		smCharInfo.bUpdateInfo[1] = 0xFF;
		break;

	case smTRANSCODE_TRANSPLAYDATA:
		//게임 진행 수신

		smTRANS_PLAYDATA	*lpTransPlayData;
		smTRANS_PLAYBUFF	*lpTransPlayBuff;
		smTRANS_PLAYBUFF	*lpTransPlayBuff2;

		LastPlayDataType = 0;			//근거리 교신

		lpTransPlayData = (smTRANS_PLAYDATA *)lpData;
		lpTransPlayBuff = (smTRANS_PLAYBUFF *)(lpData + sizeof(smTRANS_PLAYDATA) );

		LastBuffPosi_End = PlayBuffPosi_End;

		smCharInfo.Life[0] = lpTransPlayData->Hp[0];		//체력
		smCharInfo.Life[1] = lpTransPlayData->Hp[1];	//체력최대치

		if ( LevelLog ) {
			if ( smCharInfo.State==smCHAR_STATE_USER && lpTransPlayData->Level>LevelLog ) {
				//상대방 레벨업
				StartEffect( pX,pY+32*fONE,pZ , EFFECT_LEVELUP1 );
				esPlaySound( 7, GetDistVolume( pX , pY , pZ ) );
			}
		}

		LevelLog = lpTransPlayData->Level;
		PotionLog = lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_POTION]&0x0F;
		CriticalLog = lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_POTION]>>4;
		dwDispAppSkill = lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_SKIL];

/*
		if ( dwDispAppSkill&SKILL_APPMASK_ICE ) {
			//얼음 공격받음
			if ( AttackIce<=0 ) AttackIce = 1;
		}
		else {
			if ( AttackIce>0 ) AttackIce = -AttackIce;
		}
*/

		if (CriticalLog>=8) CriticalLog = -1;
		AttackCritcal = CriticalLog;

		if ( lpTransPlayData->PlayBuffCnt>1 ) {

			for(cnt=0;cnt<lpTransPlayData->PlayBuffCnt-1;cnt++) {
				lpTransPlayBuff2 = lpTransPlayBuff+1;

				len = lpTransPlayBuff2->BuffCount - lpTransPlayBuff->BuffCount;
				MakePlayBuffFromRecvData( &lpTransPlayBuff->PlayBuff , &lpTransPlayBuff2->PlayBuff , len );

				lpTransPlayBuff++;
			}

			dwTarget = lpTransPlayData->dwTarget;
/*
			if ( lpTransPlayData->bUpdateInfo[0]!=smCharInfo.bUpdateInfo[0]) {
				//내용 정보가 바뀜
				//Close();				//캐릭터 닫기 
				//smCharInfo.bUpdateInfo[1] = lpTransPlayData->bUpdateInfo[0];


				//smCharInfo.bUpdateInfo[0] = lpTransPlayData->bUpdateInfo[0];

				if ( !dwUpdateCharInfoTime || (dwUpdateCharInfoTime+1000)<dwPlayTime ) {
					Send_GetCharInfo( dwObjectSerial , ServerCode );
				
					if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_HUNGKY && !dwUpdateCharInfoTime) { 
						//이펙트 ( 헐크 변신 )
						StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
						SetDynLight( pX,pY,pZ, 50, 100,70,0, 300 , 1 );

						//변신 소리
						CharPlaySound(this, CHRMOTION_STATE_WARP);
					}
					dwUpdateCharInfoTime = dwPlayTime;
				}
			}
*/
			if ( smCharInfo.bUpdateInfo[1]==0xFF ) {
				//스킬포인터 오래되서 새로 갱신
				smCharInfo.bUpdateInfo[1] = lpTransPlayData->bUpdateInfo[1];
			}
			else {
				if ( lpTransPlayData->bUpdateInfo[1]!=smCharInfo.bUpdateInfo[1] ) {
					//스킬 포인트 변화
					if ( lpTransPlayData->bUpdateInfo[1]<smCharInfo.bUpdateInfo[1] )
						LearnSkillEffect( this );			//스킬 습득 이펙트

					smCharInfo.bUpdateInfo[1] = lpTransPlayData->bUpdateInfo[1];
				}
			}


			lpTransPlayBuff++;
		}
		else {		//서있는 동작 연속
			MakePlayBuffFromRecvData( &lpTransPlayBuff->PlayBuff , 0 , 0 );
			if ( PlayBuffCnt==PlayBuffPosi_End ) {

				if ( DisplayFlag ) {

					pX = lpTransPlayBuff->PlayBuff.x;
					pY = lpTransPlayBuff->PlayBuff.y;
					pZ = lpTransPlayBuff->PlayBuff.z;

					// 왼쪽 장착 아이템
					if ( lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_LEFT]!=wStickItems[smPLAYBUFF_ITEM_LEFT] ) {
						if ( lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_LEFT]>=0 ) {
							SetTool( sItem[lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_LEFT]].CODE , hvPOSI_LHAND );
							HvLeftHand.ColorBlink = 0;
							HvLeftHand.DispEffect = 0;
						}
						else
							SetTool(  0 , hvPOSI_LHAND );
					}

					// 오른쪽 장착 아이템
					if ( lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_RIGHT]!=wStickItems[smPLAYBUFF_ITEM_RIGHT] ) {
						if ( lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_RIGHT]>=0 ) {
							SetTool( sItem[lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_RIGHT]].CODE , hvPOSI_RHAND );
							HvRightHand.ColorBlink = 0;
							HvRightHand.DispEffect = 0;
						}
						else
							SetTool(  0 , hvPOSI_RHAND );
					}

					// 몸 장착 아이템( 갑옷 등 )
					if ( lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_BODY]!=wStickItems[smPLAYBUFF_ITEM_BODY] ) {
						SetChrArmor( this , lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_BODY] );
						wStickItems[smPLAYBUFF_ITEM_BODY] = lpTransPlayBuff->PlayBuff.wStickItems[smPLAYBUFF_ITEM_BODY];
					}
				}
			}

			lpTransPlayBuff++;
		}

		if ( lpTransPlayData->bUpdateInfo[0]!=smCharInfo.bUpdateInfo[0]) {

			if ( !dwUpdateCharInfoTime || (dwUpdateCharInfoTime+1000)<dwPlayTime ) {
				Send_GetCharInfo( dwObjectSerial , ServerCode );
				
				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_HUNGKY && !dwUpdateCharInfoTime) { 
					//이펙트 ( 헐크 변신 )
					StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
					SetDynLight( pX,pY,pZ, 50, 100,70,0, 300 , 1 );

					//변신 소리
					if ( MotionInfo ) {
						CharPlaySound(this, CHRMOTION_STATE_WARP);
					}
				}
				// pluto 언데드 킹호피 변신
				if( smCharInfo.dwCharSoundCode == snCHAR_SOUND_DEADHOPT && !dwUpdateCharInfoTime )
				{
					StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
					SetDynLight( pX,pY,pZ, 50, 100,70,0, 300 , 1 );

					if( MotionInfo )
					{
						CharPlaySound(this, CHRMOTION_STATE_WARP);
					}
				}

				// 박재원 - 복날 이벤트
				if( smCharInfo.dwCharSoundCode == snCHAR_SOUND_BEBECHICK && !dwUpdateCharInfoTime )
				{
					StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
					SetDynLight( pX,pY,pZ, 50, 100,70,0, 300 , 1 );

					if( MotionInfo )
					{
						CharPlaySound(this, CHRMOTION_STATE_WARP);
					}
				}


				dwUpdateCharInfoTime = dwPlayTime;
			}
		}


		////////////////// 공성전 필드 확인 ////////////////////

		if ( lpCurPlayer->OnStageField>=0 && 
			(
			(StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_CASTLE && CastleBattleZone_LineZ>lpCurPlayer->pZ) ||
			(StageField[ lpCurPlayer->OnStageField ]->FieldCode==PK_FieldState.FieldCode && PK_FieldState.dwPlay_FieldTime>dwPlayTime && !PartyFlag ) 
			)	) {

			//주인공 공성 모드
			if ( PkMode_CharState==0 && smCharInfo.State==smCHAR_STATE_USER && 
				(smCharInfo.ClassClan==0 || smCharInfo.ClassClan!=lpCurPlayer->smCharInfo.ClassClan )) 
			{

				if ( StageField[ lpCurPlayer->OnStageField ]->FieldCode!=PK_FieldState.FieldCode || !PartyFlag ) {
					PkMode_CharState = smCharInfo.State;
					smCharInfo.State = smCHAR_STATE_ENEMY;
				}
			}
		}
		else {
			if ( PkMode_CharState ) {
				//공성모드 해제
				smCharInfo.State = PkMode_CharState;
				PkMode_CharState =0;
			}
		}

		int ChkIceFlag = 0;
		int ChkPoisonFlag = 0;
		DWORD	TradeMsgCode = 0;
		//DWORD	dwMsgCode;

		PlayVanish = 0;
		TradeMsgCode = dwTradeMsgCode;
		dwTradeMsgCode = 0;
		PlayCurseQuest = 0;

		if ( lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ) {
			lpBuff = (char *)lpTransPlayBuff;

			for( cnt=0;cnt<lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT];cnt++) {
			
				Code = ((int *)lpBuff)[1];
				Size = ((int *)lpBuff)[0];

				switch(Code) {
				case smTRANSCODE_EFFECT_ITEM:
					//착용 무기 이펙트 적용
					SetTransEffectItems( (smEFFECT_ITEM *)lpBuff );
					break;

				case smTRANSCODE_EFFECT_WEAPON:
					//수신된 데이타의 장착 무기에 속성 이펙트 적용 
					SetTransEffectWeapon( (smEFFECT_ITEM *)lpBuff );
					break;

				case smTRANSCODE_EFFECT_STUN:
					//캐릭터가 스턴 상태
					if ( smCharInfo.Life[0]>0 )
						AssaParticle_Stune( this , 4 );//(((smEFFECT_ITEM *)lpBuff)->dwItemCode>>4)+4 );
					break;

				case smTRANSCODE_EFFECT_CURSE:
					//써큐버스 저주 ( HolyPower 적용중 )
					if ( smCharInfo.Life[0]>0 )
						StartEffect_Serqbus_Skill2( this , 4 );
					break;

				case smTRANSCODE_EFFECT_ICE:
					//꽁꽁 얼었음 
					if ( ((smEFFECT_ITEM *)lpBuff)->ColorBlink ) {
						PlayDistortion = 120;//((smEFFECT_ITEM *)lpBuff)->ColorBlink*4;
					}
					else {
						PlayDistortion = 0;	//디스토션후 얼음공격일때 디스토션 효과 유지 버그 수정( 2005년 7월14일 ) 
						if ( AttackIce<=0 ) AttackIce = 1;
						ChkIceFlag = TRUE;
					}
					break;

				case smTRANSCODE_EFFECT_CURSE_LAZY:
					// The cursed monster keeps CurseLazy2 while its play data says so (ePT 0x4201d8).
					if ( smCharInfo.Life[0]>0 )
						AssaParticle_CharAura( "CurseLazy2" , this , KeptAuraSeconds , SKILL_CURSE_LAZY );
					break;

				case smTRANSCODE_EFFECT_POISION:
					if (DispPoison<=0 ) DispPoison = 1;
					ChkPoisonFlag = TRUE;
					break;

				case smTRANSCODE_EFFECT_CURSE_QUEST:
					PlayCurseQuest = 1;
					break;

				case smTRANSCODE_EFFECT_VANISH:
					PlayVanish = ((smEFFECT_ITEM *)lpBuff)->dwItemCode;
					PlayVague = ((smEFFECT_ITEM *)lpBuff)->ColorBlink;
					break;

				case smTRANSCODE_EFFECT_KEEPSKILL:
					//스킬 이펙트 플랙 정보
					switch( ((smEFFECT_ITEM *)lpBuff)->dwItemCode ) {
						case SKILL_PLAY_FORCE_OF_NATURE:
							SkillSagittarionForceOfNature2( this , 5.0f );		//포스오브네이쳐 이펙트
							break;
						case SKILL_PLAY_HALL_OF_VALHALLA:	
							SkillValhallaHallOfValhallaHandEffect( this , 5.0f );	//홀 오브 발할라 이펙트
							break;
						default:
							if ( !KeepAssassinSkill( this , ((smEFFECT_ITEM *)lpBuff)->dwItemCode , ((smEFFECT_ITEM *)lpBuff)->ColorBlink ) &&
								!KeepMartialArtistSkill( this , ((smEFFECT_ITEM *)lpBuff)->dwItemCode , ((smEFFECT_ITEM *)lpBuff)->ColorBlink ) )
								KeepShamanSkill( this , ((smEFFECT_ITEM *)lpBuff)->dwItemCode , ((smEFFECT_ITEM *)lpBuff)->ColorBlink );
							break;
						case SKILL_PLAY_BLESS_SIEGE_ITEM:
							PlayInvincible = 70*5;					//무적 아이템
							break;
					}
					break;

				case smTRANSCODE_EFFECT_PERSHOP:		//개인상점 오픈
					dwTradeMsgCode = ((smEFFECT_ITEM *)lpBuff)->dwItemCode;

					if ( TradeMsgCode!=dwTradeMsgCode ) {
						/*
						if ( szTradeMessage[0] )
							dwMsgCode = GetSpeedSum( szTradeMessage );
						else
							dwMsgCode = 0;
						*/

						//코드 변경
						wsprintf( szTradeMessage , "%s :" , smCharInfo.szName ); 
						//지역서버에 명령 코드 전송
						SendCommand_AreaServer( smTRANSCODE_MYSHOP_MESSAGE , 0 , dwObjectSerial , dwTradeMsgCode , 0 );
					}
					break;

				case smTRANSCODE_EFFECT_LOWPET:		//저레벨 도움미 펫

					if ( ((smEFFECT_ITEM *)lpBuff)->ColorBlink ) 
						lpChar = FindChrPlayer( ((smEFFECT_ITEM *)lpBuff)->ColorBlink );
					else
						lpChar = 0;

					switch( ((smEFFECT_ITEM *)lpBuff)->dwItemCode ) {
						case 1:
							g_LowLevelAddIdlePet( this, PET_TERRY , lpChar );
							break;
						case 2:
							g_LowLevelAddIdlePet( this, PET_NEPSYS , lpChar );
							break;
						case 3:
							g_LowLevelAddIdlePet( this, PET_IO  , lpChar );
							break;
						case 4:
							g_LowLevelAddIdlePet( this, PET_MUTE , lpChar );
							break;

					}
					break;

				case smTRANSCODE_EFFECT_PCBANGPET:		//PC방 펫

					if ( ((smEFFECT_ITEM *)lpBuff)->ColorBlink ) 
						lpChar = FindChrPlayer( ((smEFFECT_ITEM *)lpBuff)->ColorBlink );
					else
						lpChar = 0;

					switch( ((smEFFECT_ITEM *)lpBuff)->dwItemCode ) {
						case 1:
							g_HoPCBangAddIdlePet( this, PCBANG_PET_BURSTP , lpChar );
						break;
						case 2:
							g_HoPCBangAddIdlePet( this, PCBANG_PET_BURSTS , lpChar );
						break;
						case 3:
							g_HoPCBangAddIdlePet( this, PCBANG_PET_BURSTL  , lpChar );
						break;
						case 4:
							g_HoPCBangAddIdlePet( this, PCBANG_PET_BURSTD , lpChar );
						break;

					}
					break;

				case smTRANSCODE_EFFECT_CLANMGR:		//순위권 클랜 표시
					dwClanManageBit = ((smEFFECT_ITEM *)lpBuff)->dwItemCode;
					break;

				case smTRANSCODE_EFFECT_FORCEORB:		//포스 오브 시전중
					dwForceOrbCode = ((smEFFECT_ITEM *)lpBuff)->dwItemCode;
					dwForceOrbTime = ((smEFFECT_ITEM *)lpBuff)->ColorBlink;
					dwForceOrbTime += dwPlayTime;

					AssaParticle_ShelltomWeapon( this ,  70*5, ((dwForceOrbCode&0xFFFF)>>8)-1 );
					break;

				case smTRANSCODE_EFFECT_BLESS_SCORE:
					//블래스 캐슬 득점 정보 입수
					sBlessCastle_Damage[0] = ((smEFFECT_ITEM *)lpBuff)->sColors[0];
					sBlessCastle_Damage[1] = ((smEFFECT_ITEM *)lpBuff)->sColors[1];
					break;
				}
				lpBuff += Size;
			}
		}
		if ( !ChkIceFlag && AttackIce>0 ) AttackIce = -AttackIce;
		if ( !ChkPoisonFlag && DispPoison>0 ) DispPoison = -DispPoison;

	}


	TransSendWait = 0;
	dwLastTransTime = dwPlayTime;

	return TRUE;
}

int smCHAR::RecvPlayData( smTHREADSOCK *pData )
{
	int act;
	smPLAYDATA PlayData;
	smPLAYDATA2 PlayData2;
	smPLAYDATA3 PlayData3;
	smTRNAS_PLAYERINFO	*lpTransPlayerInfo;
	int RecvCode;
	int cnt;
	int len;
	int LastBuffPosi_End;
	//smCHAR	*lpChar;

	RecvCode = ((int *)pData->Buff)[1];

	switch( RecvCode ) {
	case smTRANSCODE_PLAYERINFO:
		//상대 플레이어의 데이타 수신 받음
		lpTransPlayerInfo = ( smTRNAS_PLAYERINFO * )pData->Buff;
		SetTransPlayerInfo( lpTransPlayerInfo );
		return TRUE;

	case smTRANSCODE_PLAYERINFO_Q:
		//상대 플레이어의 데이타 수신 받음 ( 패킷양 적은 데이타 )
		SetTransPlayerInfoQuick( (smTRNAS_PLAYERINFO_QUICK *)pData->Buff );
		break;

	case smTRANSCODE_PLAYDATA1:
		//게임 진행 수신
		memcpy( &PlayData , pData->Buff , sizeof( smPLAYDATA ) );

		pX = PlayData.x;
		pY = PlayData.y;
		pZ = PlayData.z;

		Angle.x = PlayData.angle[0] & ANGCLIP;
		Angle.y = PlayData.angle[1] & ANGCLIP;
		Angle.z = PlayData.angle[2] & ANGCLIP;
		act = PlayData.angle[3];

		if ( act!=action )//|| ( act!=CHRMOTION_WALK && act!=CHRMOTION_STAND ) )
			frame = PlayData.frame;

		action = act;

		PlayBuffCnt = PlayBuffPosi_End;
		MoveCnt = 0;

		dwTarget = 0;
		break;

	case smTRANSCODE_PLAYDATA2:
		//게임 진행 수신
		LastBuffPosi_End = PlayBuffPosi_End;
		memcpy( &PlayData2 , pData->Buff , sizeof( smPLAYDATA2 ) );
		len = PlayData2.BuffCount[1] - PlayData2.BuffCount[0];
		MakePlayBuffFromRecvData( &PlayData2.PlayBuff[0] , &PlayData2.PlayBuff[1] , len );
		if ( (PlayBuffPosi_End-PlayBuffCnt)>32 ) PlayBuffCnt = LastBuffPosi_End;

		dwTarget = PlayData2.dwTarget;
		break;

	case smTRANSCODE_PLAYDATA3:
		//게임 진행 수신
		LastBuffPosi_End = PlayBuffPosi_End;
		memcpy( &PlayData3 , pData->Buff , sizeof( smPLAYDATA3 ) );
		len = PlayData3.BuffCount[2] - PlayData3.BuffCount[0];
		MakePlayBuffFromRecvData( &PlayData3.PlayBuff[0] , &PlayData3.PlayBuff[2] , len );
		len = PlayData3.BuffCount[1] - PlayData3.BuffCount[2];
		MakePlayBuffFromRecvData( &PlayData3.PlayBuff[2] , &PlayData3.PlayBuff[1] , len );
		if ( (PlayBuffPosi_End-PlayBuffCnt)>32 ) PlayBuffCnt = LastBuffPosi_End;

		dwTarget = PlayData3.dwTarget;
		break;

	case smTRANSCODE_TRANSPLAYDATA:
		//게임 진행 수신

		smTRANS_PLAYDATA	*lpTransPlayData;
		smTRANS_PLAYBUFF	*lpTransPlayBuff;
		smTRANS_PLAYBUFF	*lpTransPlayBuff2;

		lpTransPlayData = (smTRANS_PLAYDATA *)pData->Buff;
		lpTransPlayBuff = (smTRANS_PLAYBUFF *)(pData->Buff + sizeof(smTRANS_PLAYDATA) );

		LastBuffPosi_End = PlayBuffPosi_End;

		smCharInfo.Life[0] = lpTransPlayData->Hp[0];		//체력

		for(cnt=0;cnt<lpTransPlayData->PlayBuffCnt-1;cnt++) {
			lpTransPlayBuff2 = lpTransPlayBuff+1;

			len = lpTransPlayBuff2->BuffCount - lpTransPlayBuff->BuffCount;
			MakePlayBuffFromRecvData( &lpTransPlayBuff->PlayBuff , &lpTransPlayBuff2->PlayBuff , len );

			lpTransPlayBuff++;
		}

		dwTarget = lpTransPlayData->dwTarget;
		break;

	case smTRANSCODE_ATTACKDATA2:
	case smTRANSCODE_ATTACKDATA:
		//상대방한테 공격 함
		AttackRecvCountUp();

		Record_TotalRecvDamageCount++;

		if ( ((TRANS_ATTACKDATA *)pData->Buff)->AttackState==0x80 ) {
			memcpy( &AttackTrans , (TRANS_ATTACKDATA *)pData->Buff , sizeof(TRANS_ATTACKDATA) );
			XorAttackTrans();
			if ( PkMode_CharState || ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->FieldCode==rsCASTLE_FIELD ) )
				PlayAttack(TRUE);								//밀린 공격 적용
			else
				PlayAttack();									//밀린 공격 적용
			break;
		}

		if ( AttackTrans.code^GetAttackTrans_XorCode() ) {
			PlayAttack( TRUE );									//밀린 공격 적용
		}

		memcpy( &AttackTrans , (TRANS_ATTACKDATA *)pData->Buff , sizeof(TRANS_ATTACKDATA) );
		XorAttackTrans();

		/*
		TRANS_ATTACKDATA	*lpTransAttackData;

		lpTransAttackData = (TRANS_ATTACKDATA *)pData->Buff;

		if ( lpCurPlayer->MotionInfo->State != CHRMOTION_STATE_DAMAGE && lpCurPlayer->MotionInfo->State != CHRMOTION_STATE_DEAD && DisplayFlag ) {

			len = GetDistanceDbl( lpCurPlayer->pX , lpCurPlayer->pZ , pX, pZ );
			cnt = GetDistanceDbl( lpCurPlayer->pX , lpCurPlayer->pZ , lpTransAttackData->x, lpTransAttackData->z );

			if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_FIGON || smCharInfo.dwCharSoundCode==snCHAR_SOUND_WEB ) {
				//원거리 공격
				len = 0;
				cnt = 0;
			}

			//주인공 몬스터 스킨일 경우
			if ( lpCurPlayer->smCharInfo.State==smCHAR_STATE_ENEMY ) act = 1;
			else act = 0;

			if ( cnt<lpTransAttackData->AttackSize && lpCurPlayer->smCharInfo.Life[0]>0 && ( len<(128*128) || act ) && DisplayAlpha==0 ) {

				lpChar = 0;

				//공격한 상대방을 찾아 방향을 바꾼다
				for( cnt=0;cnt<OTHER_PLAYER_MAX;cnt++ ) {
					if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial==lpTransAttackData->dwDestObjectSerial ) {
						lpChar = &chrOtherPlayer[cnt];
						break;
					}
				}

				//블럭율 계산
				if ( lpChar && ( (rand()%100)>=sinGetBlockRating( lpChar->smCharInfo.Level ) || act ) ) { 

					//방어율 계산
					//cnt = GetPlayDefence( &smCharInfo , &lpCurPlayer->smCharInfo );
					cnt = sinGetMonsterAccuracy( smCharInfo.Level , smCharInfo.Attack_Rating );
					//cnt = 100;
					if ( (rand()%100)<=cnt || act ) {	

						//흡수율 계산
						cnt = (lpTransAttackData->Power - lpCurPlayer->smCharInfo.Absorption);

						if ( cnt<=0 ) cnt = 1;

							CheckCharForm();
							//명중 ( 공격 성공 )
							lpCurPlayer->smCharInfo.Life[0] -= cnt;

							//피튀기는 파티클
							StartEffect( lpCurPlayer->pX, lpCurPlayer->pY+16*fONE, lpCurPlayer->pZ, EFFECT_DAMAGE1 );
							SetDynLight( lpCurPlayer->pX, lpCurPlayer->pY+16*fONE, lpCurPlayer->pZ, 160, 0,0,0, 180 );

							if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_PHYSICAL_ABSORB) ) {
								//피지클업솝 적용이펙트
								StartEffect( lpCurPlayer->pX, lpCurPlayer->pY+24*fONE , lpCurPlayer->pZ , EFFECT_PHYSICAL_ABSORB_DAMAGE );
							}

							if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_EAT && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_ATTACK &&
								lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_SKILL && cnt>1 ) {
								lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DAMAGE );
								CharPlaySound( lpCurPlayer );
							}

							//임시 처리
							if ( lpCurPlayer->smCharInfo.Life[0]<=0 ) {
								lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DEAD );
								lpCurPlayer->smCharInfo.Life[0] = 0;
								ReformCharForm();					//캐릭터 정보 인증
								CharPlaySound( lpCurPlayer );
								DeadPlayerExp( lpCurPlayer );
								//게임을 저장
								SaveGameData();
								break;
							}
							ReformCharForm();					//캐릭터 정보 인증

					}
				}
				dwBattleTime = dwPlayTime;			//전투 시간 기록
				//공격한 상대방을 찾아 방향을 바꾼다
				//lpCurPlayer->Angle.y = GetRadian2D( lpCurPlayer->pX , lpCurPlayer->pZ ,lpChar->pX, lpChar->pZ );
			}
		}
		*/
		break;
	}

	TransSendWait = 0;
	dwLastTransTime = dwPlayTime;

	//게임 데이타 전송이 처음 되었을때 캐릭터 화면에 표시
	//if ( Pattern ) DisplayFlag = TRUE;		

	return TRUE;
}

int smCHAR::SetTransEffectItems(smEFFECT_ITEM *lpEffectItem)
{
	if ( HvRightHand.Model && HvRightHand.dwItemCode==lpEffectItem->dwItemCode ) {
		HvRightHand.ColorBlink = lpEffectItem->ColorBlink;
		memcpy( HvRightHand.sColors , lpEffectItem->sColors , sizeof( short ) *4 );
		HvRightHand.DispEffect = lpEffectItem->DispEffect;
		HvRightHand.BlinkScale = lpEffectItem->BlinkScale;

		//색상으로 아이템의 상태를 판별한다
		GetItemKindFromBliankColor( &HvRightHand );
		if ( HvRightHand.DispEffect ) AssaParticle_ClassUpWeapon(this);

	}

	if ( HvLeftHand.Model && HvLeftHand.dwItemCode==lpEffectItem->dwItemCode ) {
		HvLeftHand.ColorBlink = lpEffectItem->ColorBlink;
		memcpy( HvLeftHand.sColors , lpEffectItem->sColors , sizeof( short ) *4 );
		HvLeftHand.DispEffect = lpEffectItem->DispEffect;
		HvLeftHand.BlinkScale = lpEffectItem->BlinkScale;

		//색상으로 아이템의 상태를 판별한다
		GetItemKindFromBliankColor( &HvLeftHand );
		if ( HvLeftHand.DispEffect ) AssaParticle_ClassUpWeapon(this);
	}

	return TRUE;
}

int smCHAR::SetTransEffectWeapon(smEFFECT_ITEM *lpEffectItem)
{
	int	time;

	if ( dwWeaponEffectTime && WeaponEffect==lpEffectItem->dwItemCode ) {
		time = abs( ( long )dwWeaponEffectTime - ( long )dwPlayTime );		//이펙트 남은시간
		if ( abs(time-lpEffectItem->ColorBlink)>6000 ) {
			switch( lpEffectItem->dwItemCode ) {
				case (sITEMINFO_FIRE+1):
					AssaParticle_EnchantWeaponFireMember( this , lpEffectItem->ColorBlink/1000 );
					break;
				case (sITEMINFO_ICE+1):
					AssaParticle_EnchantWeaponIceMember( this , lpEffectItem->ColorBlink/1000 );
					break;
				case (sITEMINFO_LIGHTING+1):
					AssaParticle_EnchantWeaponLightMember( this , lpEffectItem->ColorBlink/1000 );
					break;
			}
			dwWeaponEffectTime = dwPlayTime+lpEffectItem->ColorBlink;
			EnchantEffect_Point = lpEffectItem->DispEffect;
		}
	}
	else {
		switch( lpEffectItem->dwItemCode ) {
			case (sITEMINFO_FIRE+1):
				AssaParticle_EnchantWeaponFireMember( this , lpEffectItem->ColorBlink/1000 );
				break;
			case (sITEMINFO_ICE+1):
				AssaParticle_EnchantWeaponIceMember( this , lpEffectItem->ColorBlink/1000 );
				break;
			case (sITEMINFO_LIGHTING+1):
				AssaParticle_EnchantWeaponLightMember( this , lpEffectItem->ColorBlink/1000 );
				break;
		}
		WeaponEffect = lpEffectItem->dwItemCode;
		dwWeaponEffectTime = dwPlayTime+lpEffectItem->ColorBlink;
		EnchantEffect_Point = lpEffectItem->DispEffect;
	}

	return TRUE;
}

