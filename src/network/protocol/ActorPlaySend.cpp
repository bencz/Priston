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

int smCHAR::TransDelayCheck()
{
	int Delay;

	if ( TransSock && TransSock->ConnectDirection ) {
		Delay = PlayCounter-TransLastSendCnt;

		if ( Delay>TransDelayMax ) {
			TransSendWait = 0;
			TransLastSendCnt = PlayCounter-16;
			return TRUE;
		}
	}

	return FALSE;
}

int smCHAR::SetDistSendCnt( smCHAR *player )
{
	int x,y,z;
	int dist;

	x = (pX-player->pX)>>FLOATNS;
	y = (pY-player->pY)>>FLOATNS;
	z = (pZ-player->pZ)>>FLOATNS;

	dist = x*x+y*y+z*z;

	if ( dist<DIST_TRANSLEVEL_HIGH || !DisplayFlag )
	{
		TransMinCnt = 8;
		TransLevel = 0;
		TransDelayMax = PLAYCOUNT_PER_SECOND * 4;		//4초
		return TRUE;
	}
	if ( dist<DIST_TRANSLEVEL_MID ) {
		TransMinCnt = PLAYCOUNT_PER_SECOND;
		TransLevel = 1;
		TransDelayMax = PLAYCOUNT_PER_SECOND * 6;		//8초
		return TRUE;
	}
	if ( dist<DIST_TRANSLEVEL_LOW ) {
		TransMinCnt = PLAYCOUNT_PER_SECOND * 5;
		TransLevel = 2;
		TransDelayMax = PLAYCOUNT_PER_SECOND * 10;		//5초
		return TRUE;
	}

	TransMinCnt = PLAYCOUNT_PER_SECOND * 15;		//15초
	TransLevel = 3;
	TransDelayMax = PLAYCOUNT_PER_SECOND * 25;		//25초

	return TRUE;
}

int smCHAR::SendPlayData( smCHAR *player )
{
	int SendTime;
	smPLAYDATA PlayData;
	smPLAYDATA2 PlayData2;
	smPLAYDATA3 PlayData3;
	int PlayerBuffCnt;
	int cnt;
	int StartPosi;
	int BuffPosi;
	int mAction;
	int SendMode;

	//if ( AutoPlayer ) return NULL;

	SendTime = PlayCounter-TransLastSendCnt;

	if ( TransSendWait==0 && SendTime>=TransMinCnt ) {

		//목표를 겨냥한 동작일 경우~~ 목표점 표시한다
		if ( lpCharMsTrace && lpCharMsTrace==this ) {
			PlayData2.dwTarget = TRUE;
			PlayData3.dwTarget = TRUE;
		}
		else {
			PlayData2.dwTarget = FALSE;
			PlayData3.dwTarget = FALSE;
		}

		if ( TransLevel>1 ) {
			//버퍼링 없는 데이타 전송 ( 통신의 중요도가 낮음 )
			PlayData.size = sizeof( smPLAYDATA );
			PlayData.code = smTRANSCODE_PLAYDATA1;
			PlayData.x = player->pX;
			PlayData.y = player->pY;
			PlayData.z = player->pZ;

			PlayData.angle[0] = player->Angle.x;
			PlayData.angle[1] = player->Angle.y;
			PlayData.angle[2] = player->Angle.z;
			PlayData.angle[3] = player->action;

			PlayData.frame = player->frame;

			if ( TransSock->Send( (char *)&PlayData , sizeof( smPLAYDATA ) )  ) {
				TransSendWait = 1;
				TransLastSendCnt = PlayCounter;
				TransLastSendTime = SendTime;
				SetDistSendCnt( player );				//통신 시간차 조절
			}
		}
		else {
			//버퍼링 데이타 전송 ( 고품질의 데이타 전송 )
			SendMode = 0;
			PlayerBuffCnt = player->PlayBuffCnt&PLAYBUFF_MASK;
			StartPosi = ( PlayerBuffCnt - SendTime) & PLAYBUFF_MASK;

			mAction = player->PlayBuff[ PlayerBuffCnt ].angle[3];

			for( cnt=SendTime; cnt>=0; cnt-- ) {
				BuffPosi = (StartPosi + cnt ) & PLAYBUFF_MASK;
				if ( player->PlayBuff[BuffPosi].angle[3]!=mAction ) {
					SendMode = 1;
					memcpy( &PlayData3.PlayBuff[2] , &player->PlayBuff[BuffPosi] , sizeof( smPLAYBUFF ) );
					PlayData3.BuffCount[2] = cnt;
					break;
				}
			}

			if ( !SendMode ) {
				memcpy( &PlayData2.PlayBuff[0] , &player->PlayBuff[ StartPosi ] , sizeof( smPLAYBUFF ) );
				memcpy( &PlayData2.PlayBuff[1] , &player->PlayBuff[ PlayerBuffCnt ] , sizeof( smPLAYBUFF ) );
				PlayData2.code = smTRANSCODE_PLAYDATA2;
				PlayData2.size = sizeof( smPLAYDATA2 );
				PlayData2.BuffCount[0] = 0;
				PlayData2.BuffCount[1] = SendTime;

				if ( TransSock->Send( (char *)&PlayData2 , sizeof( smPLAYDATA2 ) ) ) {
					TransSendWait = 1;
					TransLastSendCnt = PlayCounter;
					TransLastSendTime = SendTime;
					SetDistSendCnt( player );				//통신 시간차 조절
				}
			}
			else {
				memcpy( &PlayData3.PlayBuff[0] , &player->PlayBuff[ StartPosi ] , sizeof( smPLAYBUFF ) );
				memcpy( &PlayData3.PlayBuff[1] , &player->PlayBuff[ PlayerBuffCnt ] , sizeof( smPLAYBUFF ) );
				PlayData3.code = smTRANSCODE_PLAYDATA3;
				PlayData3.size = sizeof( smPLAYDATA3 );
				PlayData3.BuffCount[0] = 0;
				PlayData3.BuffCount[1] = SendTime;

				if ( TransSock->Send( (char *)&PlayData3 , sizeof( smPLAYDATA3 ) ) ) {
					TransSendWait = 1;
					TransLastSendCnt = PlayCounter;
					TransLastSendTime = SendTime;
					SetDistSendCnt( player );				//통신 시간차 조절
				}
			}
		}
	}

	return TRUE;
}

int smCHAR::MakeTransPlayData( char *lpTargetBuff , int SendTime , int pBuffStep )
{
	smTRANS_PLAYDATA	*lpTransPlayData;
	smTRANS_PLAYBUFF	*lpTransPlayBuff;
	smEFFECT_ITEM		*lpEffectItem;

	int StartPosi;
	int BuffPosi;
	int BuffPosi_Old;
	int mAction;
	int mFrameSelect;
	DWORD mFrame;
	int	Life;

//	int PlayerBuffCnt;

	int	buffCnt;
	int cnt;
	int LastCnt;
	int	SameAction;

	lpTransPlayData = (smTRANS_PLAYDATA *)lpTargetBuff;
	lpTransPlayBuff = (smTRANS_PLAYBUFF *)(lpTargetBuff + sizeof( smTRANS_PLAYDATA ));

	lpTransPlayData->code = smTRANSCODE_TRANSPLAYDATA;
	lpTransPlayData->dwObjectSerial = dwObjectSerial;
	lpTransPlayData->dwTarget = 0;
	lpTransPlayData->StartPosi = PlayBuffCnt - SendTime;
	if ( this==lpCurPlayer ) {
		if ( MotionInfo && MotionInfo->State==CHRMOTION_STATE_DEAD )
			lpTransPlayData->Hp[0] = 0;
		else
			lpTransPlayData->Hp[0] = sinGetLife();
	}
	else {
		lpTransPlayData->Hp[0] = smCharInfo.Life[0];
	}
	lpTransPlayData->Hp[1] = smCharInfo.Life[1];

	if ( UseObject_VirtualLife ) {		//가상 생명력 사용 (확장)
		lpTransPlayData->Hp[0] = sObject_DisplayLife[0];
		lpTransPlayData->Hp[1] = sObject_DisplayLife[1];
	}



	if ( smCharInfo.State==smCHAR_STATE_ENEMY )
		lpTransPlayData->dwAutoCharCode = smMonsterInfo.dwAutoCharCode;
	else
		lpTransPlayData->dwAutoCharCode = 0;

	smCharInfo.bUpdateInfo[1] = sinSkill.SkillPoint;				//스킬 포인트 저장

	lpTransPlayData->bUpdateInfo[0] = smCharInfo.bUpdateInfo[0];
	lpTransPlayData->bUpdateInfo[1] = smCharInfo.bUpdateInfo[1];
	lpTransPlayData->bUpdateInfo[2] = 0;
	lpTransPlayData->bUpdateInfo[3] = 0;


	int	MainArea , SubArea;

	if ( lpCurPlayer && lpCurPlayer->OnStageField>=0 ) {
		MainArea = (lpCurPlayer->OnStageField)&1;
		SubArea = (lpCurPlayer->OnStageField+1)&1;
	}
	else {
		MainArea = 0;
		SubArea = 0;
	}

	//로딩된 해당 지역 코드 삽입
	if ( StageField[0] )
		lpTransPlayData->wArea[0] = StageField[MainArea]->FieldCode;
	else
		lpTransPlayData->wArea[0] = -1;

	if ( StageField[1] )
		lpTransPlayData->wArea[1] = StageField[SubArea]->FieldCode;
	else
		lpTransPlayData->wArea[1] = -1;

	lpTransPlayData->Level = static_cast<WORD>( smCharInfo.Level );
	lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_POTION] = (PotionLog&0x0F)|((AttackCritcal&0xF)<<4);
	lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] = 0;
	lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_SKIL] = (BYTE)dwDispAppSkill;

/*
	if ( smCharInfo.State!=smCHAR_STATE_USER ) {
		//몬스터
		if ( PlaySlowCount>0 ) lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_SKIL] |= SKILL_APPMASK_ICE;
	}
*/
	//lpCurPlayer->dwDispAppSkill = 0;

//	BYTE	bEventInfo[4];		//모션 이벤트 정보 ( 0-Level 1-Potion사용 2-스킬사용 3-예비 )


	StartPosi = ( lpTransPlayData->StartPosi ) & PLAYBUFF_MASK;

	buffCnt = 0;

	//시작 정보
	mAction = PlayBuff[ StartPosi ].angle[3];
	mFrame = PlayBuff[ StartPosi ].frame;
	memcpy( &lpTransPlayBuff->PlayBuff , &PlayBuff[ StartPosi ] , sizeof( smPLAYBUFF ) );
	lpTransPlayBuff->BuffCount = 0;
	lpTransPlayBuff++;
	buffCnt++;
	LastCnt = 0;
	BuffPosi_Old = StartPosi;
	mFrameSelect = PlayBuff[ StartPosi ].frame>>CHAR_FRAME_SELSHIFT;

	SameAction = TRUE;

	for( cnt=1; cnt<SendTime-1;cnt++ ) {
		BuffPosi = (StartPosi + cnt ) & PLAYBUFF_MASK;

		if ( PlayBuff[BuffPosi].angle[3]!=mAction ) SameAction=FALSE;

		if ( PlayBuff[BuffPosi].frame<mFrame || PlayBuff[BuffPosi].angle[3]!=mAction || mFrameSelect!=(int)(PlayBuff[ BuffPosi ].frame>>CHAR_FRAME_SELSHIFT) ) {
			//if ( (cnt-LastCnt)>4 ) {
				//바뀐 모션 이벤트 기록
				mAction = PlayBuff[ BuffPosi_Old ].angle[3];
				memcpy( &lpTransPlayBuff->PlayBuff , &PlayBuff[ BuffPosi_Old ] , sizeof( smPLAYBUFF ) );
				lpTransPlayBuff->BuffCount = (cnt-1)*pBuffStep;
				lpTransPlayBuff++;
				buffCnt++;
			//}

			//바뀐 모션 이벤트 기록
			mAction = PlayBuff[ BuffPosi ].angle[3];
			mFrame = PlayBuff[ BuffPosi ].frame;
			memcpy( &lpTransPlayBuff->PlayBuff , &PlayBuff[ BuffPosi ] , sizeof( smPLAYBUFF ) );
			lpTransPlayBuff->BuffCount = cnt*pBuffStep;
			lpTransPlayBuff++;
			buffCnt++;
			LastCnt = cnt;
			mFrameSelect = PlayBuff[ BuffPosi ].frame>>CHAR_FRAME_SELSHIFT;
		}

		BuffPosi_Old = BuffPosi;
	}

	BuffPosi = (StartPosi + SendTime-1 ) & PLAYBUFF_MASK;

	//마지막 기록
	mAction = PlayBuff[ BuffPosi ].angle[3];
	memcpy( &lpTransPlayBuff->PlayBuff , &PlayBuff[ BuffPosi ] , sizeof( smPLAYBUFF ) );
	lpTransPlayBuff->BuffCount = (SendTime-1)*pBuffStep;
	lpTransPlayBuff++;
	buffCnt++;

	lpTransPlayData->StartPosi = (lpTransPlayData->StartPosi*pBuffStep)&PLAYBUFF_MASK;

	if ( SameAction==TRUE && smCharInfo.State==smCHAR_STATE_USER && MotionInfo->State==CHRMOTION_STATE_STAND ) 
		buffCnt = 1;			//가만히 서있는 동작의 연속

	lpTransPlayData->PlayBuffCnt = buffCnt;
	lpTransPlayData->size = sizeof(smTRANS_PLAYDATA) + ( sizeof(smTRANS_PLAYBUFF)*buffCnt );

	/////////////////// 추가 정보 뒤에 기록 /////////////////////


	MotionRecordCount ++;


//	if ( (MotionRecordCount&0x7)==0 ) {

		//추가 이펙트 정보가 있으면 주기적으로 전송
		lpEffectItem = (smEFFECT_ITEM *)(lpTargetBuff+lpTransPlayData->size);

		if ( HvLeftHand.Model && HvLeftHand.dwItemCode && (HvLeftHand.ColorBlink || HvLeftHand.DispEffect) ) {

			lpEffectItem->code =smTRANSCODE_EFFECT_ITEM;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = HvLeftHand.dwItemCode;
			lpEffectItem->ColorBlink = HvLeftHand.ColorBlink;
			memcpy( lpEffectItem->sColors , HvLeftHand.sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = HvLeftHand.DispEffect;
			lpEffectItem->BlinkScale = HvLeftHand.BlinkScale;


			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( HvRightHand.Model && HvRightHand.dwItemCode && (HvRightHand.ColorBlink || HvRightHand.DispEffect) ) {

			lpEffectItem->code =smTRANSCODE_EFFECT_ITEM;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = HvRightHand.dwItemCode;
			lpEffectItem->ColorBlink = HvRightHand.ColorBlink;
			memcpy( lpEffectItem->sColors , HvRightHand.sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = HvRightHand.DispEffect;
			lpEffectItem->BlinkScale = HvRightHand.BlinkScale;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( dwWeaponEffectTime ) {
			//속성 이펙트
			lpEffectItem->code =smTRANSCODE_EFFECT_WEAPON;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = WeaponEffect;
			lpEffectItem->ColorBlink = (dwWeaponEffectTime-dwPlayTime)+500;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = EnchantEffect_Point;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( this==lpCurPlayer )
			Life = sinGetLife();
		else
			Life = smCharInfo.Life[0];

		if ( PlayStunCount && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_STUN;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = PlayStunCount;
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( PlayHolyPower[1] && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_CURSE;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode =  PlayHolyPower[1];
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}
/*
	if ( smCharInfo.State!=smCHAR_STATE_USER ) {
		//몬스터
		if ( PlaySlowCount>0 ) lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_SKIL] |= SKILL_APPMASK_ICE;
	}
*/
		if ( PlaySlowCount>0 && Life>0 ) {
			if ( smCharInfo.State!=smCHAR_STATE_USER || AttackIce || PlayDistortion ) {
				lpEffectItem->code =smTRANSCODE_EFFECT_ICE;
				lpEffectItem->size = sizeof(smEFFECT_ITEM);
				lpEffectItem->dwItemCode =  PlaySlowCount;
				lpEffectItem->ColorBlink = PlayDistortion;
				ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
				lpEffectItem->DispEffect = 0;
				lpEffectItem->BlinkScale = 0;

				lpTransPlayData->size += lpEffectItem->size;
				lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
				lpEffectItem++;
			}
		}

		if ( PlayCurseLazy>0 && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_CURSE_LAZY;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = PlayCurseLazy;
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( PlayPoison[1] && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_POISION;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode =  PlayPoison[0];
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( dwWarCryTime>dwPlayServTime && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_KEEPSKILL;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = SKILL_PLAY_WAR_CRY;
			lpEffectItem->ColorBlink = dwWarCryTime-dwPlayServTime;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( PlayCurseQuest && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_CURSE_QUEST;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode =  PlayCurseQuest;
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( PlayVanish>0 && Life>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_VANISH;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = PlayVanish;
			lpEffectItem->ColorBlink = PlayVague;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( dwForceOfNatureTime>dwPlayTime ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_KEEPSKILL;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = SKILL_PLAY_FORCE_OF_NATURE;
			lpEffectItem->ColorBlink = dwForceOfNatureTime-dwPlayTime;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( dwHallOfValhallaTime>dwPlayTime ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_KEEPSKILL;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = SKILL_PLAY_HALL_OF_VALHALLA;
			lpEffectItem->ColorBlink = dwHallOfValhallaTime-dwPlayTime;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( this==lpCurPlayer ) {
			for ( int i=0 ; i<MAX_CONTINUE_SKILL ; i++ ) {
				DWORD play;
				int remainingMs;
				if ( !KeptClassSkill( ContinueSkill[i] , play , remainingMs ) ) continue;
				lpEffectItem->code =smTRANSCODE_EFFECT_KEEPSKILL;
				lpEffectItem->size = sizeof(smEFFECT_ITEM);
				lpEffectItem->dwItemCode = play;
				lpEffectItem->ColorBlink = remainingMs;
				ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
				lpEffectItem->DispEffect = 0;
				lpEffectItem->BlinkScale = 0;

				lpTransPlayData->size += lpEffectItem->size;
				lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
				lpEffectItem++;
			}
		}

		if ( PlayInvincible>0 ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_KEEPSKILL;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = SKILL_PLAY_BLESS_SIEGE_ITEM;
			lpEffectItem->ColorBlink = PlayInvincible;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}


		if ( dwTradeMsgCode ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_PERSHOP;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = dwTradeMsgCode;
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( dwForceOrbTime && dwForceOrbTime>dwPlayTime ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_FORCEORB;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = dwForceOrbCode;
			lpEffectItem->ColorBlink = dwPlayTime-dwForceOrbTime;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

		if ( cHelpPet.PetShow ) {// && smCharInfo.Level<=10 ) { // 박재원 - 빌링 도우미 펫 추가(타유저가 펫을 사용했을때 보이게 함)
			lpEffectItem->code =smTRANSCODE_EFFECT_LOWPET;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = cHelpPet.PetKind;
			lpEffectItem->ColorBlink = g_LowLevelPetAttackSerial;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;

			if ( g_LowLevelPetAttackSerial ) g_LowLevelPetAttackSerial = 0;
		}

		//박철호 : 2005-11-17 오후 8:43:19
		//pc 방 이펙트 
		if ( cPCBANGPet.PetShow ) { // 뒤에 pc방아이피가 맞는지 확인하는 체크루틴
			lpEffectItem->code =smTRANSCODE_EFFECT_PCBANGPET;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = cPCBANGPet.PetKind;
			lpEffectItem->ColorBlink = g_HoPCBangPetAttackSerial;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;

			if ( g_HoPCBangPetAttackSerial ) g_HoPCBangPetAttackSerial = 0;
		}

		if ( dwClanManageBit ) {
			lpEffectItem->code =smTRANSCODE_EFFECT_CLANMGR;
			lpEffectItem->size = sizeof(smEFFECT_ITEM);
			lpEffectItem->dwItemCode = dwClanManageBit;
			lpEffectItem->ColorBlink = 0;
			ZeroMemory( lpEffectItem->sColors , sizeof( short ) *4 );
			lpEffectItem->DispEffect = 0;
			lpEffectItem->BlinkScale = 0;

			lpTransPlayData->size += lpEffectItem->size;
			lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
			lpEffectItem++;
		}

#ifndef _W_SERVER
		if ( OnStageField>=0 && StageField[OnStageField]->State==FIELD_STATE_CASTLE ) 
		{
			//블래스 캐슬 개인 정보
			if ( sBlessCastle_Damage[0] || sBlessCastle_Damage[1] ) {
				lpEffectItem->code =smTRANSCODE_EFFECT_BLESS_SCORE;
				lpEffectItem->size = sizeof(smEFFECT_ITEM);
				lpEffectItem->dwItemCode = 0;
				lpEffectItem->ColorBlink = 0;
				lpEffectItem->sColors[0] = SaturateShort( sBlessCastle_Damage[0] );
				lpEffectItem->sColors[1] = SaturateShort( sBlessCastle_Damage[1] );
				lpEffectItem->sColors[2] = 0;
				lpEffectItem->sColors[3] = 0;
				lpEffectItem->DispEffect = 0;
				lpEffectItem->BlinkScale = 0;

				lpTransPlayData->size += lpEffectItem->size;
				lpTransPlayData->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] ++;
				lpEffectItem++;
			}
		}

#endif

	srTransBuffSize = lpTransPlayData->size;

	return TRUE;
}

int smCHAR::SendPlayDataSock( smWINSOCK *lpsmsock , char *lpTransBuff , int ex, int ey, int ez )
{
	int SendTime;
	smPLAYDATA PlayData;
	int dist;
	int x,y,z;


//	TransLastSendCnt++;

	if ( (PlayBuffCnt&0x3F)!=0 ) return FALSE;

	SendTime = 0x40;

	x = (pX-ex)>>FLOATNS;
	y = (pY-ey)>>FLOATNS;
	z = (pZ-ez)>>FLOATNS;

	dist = x*x+y*y+z*z;

	TransLevel = 3;

	if ( dist<DIST_TRANSLEVEL_HIGH || !DisplayFlag ) {
		TransLevel = 0;
	}
	else {
		if ( dist<DIST_TRANSLEVEL_MID ) {
			TransLevel = 1;
		}
		else {
			if ( dist<DIST_TRANSLEVEL_LOW ) {
				TransLevel = 2;
			}
		}
	}

		if ( TransLevel>1 ) {
			//버퍼링 없는 데이타 전송 ( 통신의 중요도가 낮음 )
			if ( (PlayBuffCnt&0xFF)!=0 ) return FALSE;

			PlayData.size = sizeof( smPLAYDATA );
			PlayData.code = smTRANSCODE_PLAYDATA1;
			PlayData.x = pX;
			PlayData.y = pY;
			PlayData.z = pZ;

			PlayData.angle[0] = Angle.x;
			PlayData.angle[1] = Angle.y;
			PlayData.angle[2] = Angle.z;
			PlayData.angle[3] = action;

			PlayData.frame = frame;
			PlayData.dwObjectSerial = dwObjectSerial;

			if ( lpsmsock->Send( (char *)&PlayData , sizeof( smPLAYDATA ) , TRUE ) ) {
				//SetDistSendCnt( player );				//통신 시간차 조절
			}
		}
		else {
			/*
			//버퍼링 데이타 전송 ( 고품질의 데이타 전송 )
			SendMode = 0;
			PlayerBuffCnt = PlayBuffCnt&PLAYBUFF_MASK;
			StartPosi = ( PlayerBuffCnt - SendTime) & PLAYBUFF_MASK;

			mAction = PlayBuff[ PlayerBuffCnt ].angle[3];


			for( cnt=SendTime; cnt>=0; cnt-- ) {
				BuffPosi = (StartPosi + cnt ) & PLAYBUFF_MASK;
				if ( PlayBuff[BuffPosi].angle[3]!=mAction ) {
					SendMode = 1;
					memcpy( &PlayData3.PlayBuff[2] , &PlayBuff[BuffPosi] , sizeof( smPLAYBUFF ) );
					PlayData3.BuffCount[2] = cnt;
					break;
				}
			}

			if ( !SendMode ) {
				memcpy( &PlayData2.PlayBuff[0] , &PlayBuff[ StartPosi ] , sizeof( smPLAYBUFF ) );
				memcpy( &PlayData2.PlayBuff[1] , &PlayBuff[ PlayerBuffCnt ] , sizeof( smPLAYBUFF ) );
				PlayData2.code = smTRANSCODE_PLAYDATA2;
				PlayData2.size = sizeof( smPLAYDATA2 );
				PlayData2.BuffCount[0] = 0;
				PlayData2.BuffCount[1] = SendTime;
				PlayData2.dwObjectSerial = dwObjectSerial;

				if ( lpsmsock->Send( (char *)&PlayData2 , sizeof( smPLAYDATA2 ) ) ) {
					//TransSendWait = 1;
					//TransLastSendCnt = PlayCounter;
					//TransLastSendTime = SendTime;
					//SetDistSendCnt( player );				//통신 시간차 조절
				}
			}
			else {
				memcpy( &PlayData3.PlayBuff[0] , &PlayBuff[ StartPosi ] , sizeof( smPLAYBUFF ) );
				memcpy( &PlayData3.PlayBuff[1] , &PlayBuff[ PlayerBuffCnt ] , sizeof( smPLAYBUFF ) );
				PlayData3.code = smTRANSCODE_PLAYDATA3;
				PlayData3.size = sizeof( smPLAYDATA3 );
				PlayData3.BuffCount[0] = 0;
				PlayData3.BuffCount[1] = SendTime;
				PlayData3.dwObjectSerial = dwObjectSerial;

				if ( lpsmsock->Send( (char *)&PlayData3 , sizeof( smPLAYDATA3 ) ) ) {
					//TransSendWait = 1;
					//TransLastSendCnt = PlayCounter;
					//TransLastSendTime = SendTime;
					//SetDistSendCnt( player );				//통신 시간차 조절
				}
			}
			*/

//					lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DEAD );
//					if ( MotionInfo->State==CHRMOTION_STATE_ATTACK )


			if ( lpsmsock->Send( lpTransBuff , ((smTRANS_PLAYDATA *)lpTransBuff)->size) , TRUE  ) {
					//TransSendWait = 1;
					//TransLastSendCnt = PlayCounter;
					//TransLastSendTime = SendTime;
					//SetDistSendCnt( player );				//통신 시간차 조절
			}
			
		}
//	}

	return TRUE;
}

