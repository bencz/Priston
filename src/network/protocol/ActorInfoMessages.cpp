#include "core/diagnostics/GameLog.h"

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

int smCHAR::FormSetPlayerInfo()
{
	int cnt=0;

	if ( !BodyModel )
	{
		//BodyModel failure warning - recorded in the log
		char szBuff[128];

		wsprintf( szBuff , "Mesh BodyModel Error [ %s ] ( %s %s )" , smCharInfo.szName , smCharInfo.szModelName , smCharInfo.szModelName2 );
		Utils_Log(LOG_ERROR, "Mesh BodyModel Error [ %s ] ( %s %s )", smCharInfo.szName, smCharInfo.szModelName, smCharInfo.szModelName2);
		Record_ClinetLogFile( szBuff );
	}


	PHeight = pY;

	smCharInfo.bUpdateInfo[1] = 0xFF;			//Skill points initialization

	if ( this!=lpCurPlayer && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_STAND && abs(lpCurPlayer->pX-pX)<32*fONE && abs(lpCurPlayer->pZ-pZ)<32*fONE ) 
	{
		if ( lpCurPlayer->OnStageField>=0 ) 
		{
			if ( StageField[lpCurPlayer->OnStageField]->CheckStartPoint( lpCurPlayer->pX , lpCurPlayer->pZ )==TRUE ) 
			{
					lpCurPlayer->MoveFlag = TRUE;
					lpCurPlayer->MoveCnt = 100;
			}
		}
	}

		//Make new input characters floor
		if ( smCharInfo.State!=smCHAR_STATE_ENEMY ) {
			OnStageField = -1;
			if ( smGameStage[0] && BodyModel ) {
				cnt = smGameStage[0]->GetFloorHeight( pX,pY,pZ , BodyModel->heightFixed );
				OnStageField = 0;
				if ( cnt==CLIP_OUT && smGameStage[1] ) {
					OnStageField = 1;
				}
			}
		}

		PatSizeLevel = smCharInfo.SizeLevel;
		if ( PatSizeLevel>=0x1000 ) PatSizeLevel = 1;

		if ( TransSock && TransSock->ConnectDirection ) 	TransSendWait = 0;
		else TransSendWait = 1;

		TransLastSendCnt = PlayCounter;

		TransMinCnt = 8;
		TransLevel = 0;
		TransDelayMax = PLAYCOUNT_PER_SECOND * 4;		//4초
	
		PlayBuffPosi_End = 0;
		PlayBuffCnt = 0;
		PlaybackPace = {};
		PlayHeldValid = FALSE;

		DisplayAlpha = -256;
		DispLifeBar = 0;

		switch( smCharInfo.dwCharSoundCode ) {
		case snCHAR_SOUND_FIGON:
		case snCHAR_SOUND_INFERNO:
			//파이곤 손에 불 붙이기
			if ( BodyModel ) {
				HvLeftHand.Socket = BodyModel->model->FindNode( "Bip01 L Finger1" );
				HvRightHand.Socket = BodyModel->model->FindNode( "Bip01 R Finger1" );
			}
			else {
				HvLeftHand.Socket = smLib3d::NoIndex;
				HvRightHand.Socket = smLib3d::NoIndex;
			}
			break;

		case snCHAR_SOUND_ILLUSIONKNIGHT:
			//일루전 나이트 - 반투명
			RendAlpha = -180;
			break;

		case snCHAR_SOUND_MUDY:
			//머디
			RenderLatter = TRUE;
			break;

		case snCHAR_SOUND_WOLVERLIN:
			//울버린 색상
			if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
				sAddColorEffect[SMC_R] = 100;
				sAddColorEffect[SMC_G] = 100;
			}
			break;

		case snCHAR_SOUND_SEN:
			//센 조명
			if ( BodyModel ) {
				HvLeftHand.Socket = BodyModel->model->FindNode( "Bip01" );
			}
			else {
				HvLeftHand.Socket = smLib3d::NoIndex;
				HvRightHand.Socket = smLib3d::NoIndex;
			}
			break;

		case snCHAR_SOUND_MUTANTTREE:
			//뮤턴트 트리 연기
			if ( BodyModel ) {
				HvLeftHand.Socket = BodyModel->model->FindNode( "Bip05" );
			}
			else {
				HvLeftHand.Socket = smLib3d::NoIndex;
				HvRightHand.Socket = smLib3d::NoIndex;
			}
			break;

		case snCHAR_SOUND_SHADOW:
		case snCHAR_SOUND_DMYSTERY:
			//쉐도우
			if ( BodyModel ) {
				HvLeftHand.Socket = BodyModel->model->FindNode( "Bip01 L UpperArm" );
				HvRightHand.Socket = BodyModel->model->FindNode( "Bip01 R UpperArm" );
			}
			else {
				HvLeftHand.Socket = smLib3d::NoIndex;
				HvRightHand.Socket = smLib3d::NoIndex;
			}
			break;

		case snCHAR_SOUND_MRGHOST:
			RendAlpha = -80;
			break;

		case snCHAR_SOUND_FURY:
			AssaParticle_Fury_Eye(this);			//퓨리 눈빛

			switch( smCharInfo.Level )				//퀘스트용 퓨리에 색상 설정
			{
			case 118:
				sAddColorEffect[SMC_R] = 100;
				sAddColorEffect[SMC_G] = 100;
				RendAlpha = -80;
				break;
			case 119:
				sAddColorEffect[SMC_R] = 100;
				RendAlpha = -80;
				break;
			case 120:
				sAddColorEffect[SMC_B] = 100;
				RendAlpha = -80;
				break;
			}
			break;

		case snCHAR_SOUND_BEEVIL:							//벌
			RenderLatter = TRUE;
			break;

		case snCHAR_SOUND_GUARDIAN_SAINT:		//가디언-세인트 ( 몸에서 빛이 점멸 )
			sAddColorEffect[SMC_R] = 80;
			sAddColorEffect[SMC_G] = 80;
			sAddColorEffect[SMC_B] = 20;

			AssaParticleClanMonster(this);
			break;

		case  snCHAR_SOUND_CHAINGOLEM:			//체인골렘
			AssaParticle_MonsterIronChainGolem(this);
			break;

		case snCHAR_SOUND_RUNICGUARDIAN:		//루닉 가디안
			AssaParticle_MonsterRunicGuardianHand( this );
			break;

		case snCHAR_SOUND_BABEL:				//바벨 (루닉가디안 보스)
			AssaParticle_MonsterRunicGuardianBossWeapon(this);
			break;

		case snCHAR_SOUND_CHAOSCARA:
			ParkAssaParticle_MonsterIceChaosKara(this);
			break;

		case snCHAR_SOUND_DEATHKNIGHT:			//발렌토
			ParkAssaParticle_MonsterIceValentoBody(this);
			break;

		case snCHAR_SOUND_S_F_ELEMENTAL:		//소환몹 화이어엘리멘탈
			SkillArchMageFireElementalHand( this );
			break;

		case snCHAR_SOUND_NPC_SKILLMASTER:		//스킬마스터
			if ( BodyModel )
				AttackSocket = BodyModel->model->FindNode( "bip01 weapon" );
			break;

		case snCHAR_SOUND_NPC_MAGICMASTER:		//매직마스터
			if ( BodyModel )
				AttackSocket = BodyModel->model->FindNode( "Bip01 staff02" );
			break;

		case snCHAR_SOUND_CASTLE_SOLDER_A:
		case snCHAR_SOUND_CASTLE_SOLDER_B:
		case snCHAR_SOUND_CASTLE_SOLDER_C:
			if ( BodyModel )
				AttackSocket = BodyModel->model->FindNode( "Bip01 Effect" );
			break;

		case snCHAR_SOUND_KELVEZU:
			ParkKelvezuJin( this );
			break;
		case snCHAR_SOUND_REVIVED_KNIGHT:	// pluto 신규필드 몬스터 되살아난 나이트
			if( BodyModel )
			{
				HvRightHand.Socket = BodyModel->model->FindNode( "Bip01 R Hand" );
			}
			break;
		case snCHAR_SOUND_REVIVED_PIKEMAN:
			if( BodyModel )
			{
				AttackSocket = BodyModel->model->FindNode( "bip01 wea" );
			}
			break;
		case snCHAR_SOUND_REVIVED_ARCHER:
			if( BodyModel )
			{
				HvRightHand.Socket = BodyModel->model->FindNode( "Bip01 R Hand" );
			}
			break;
		}
		MonsterParticles::StartBody( this );



		if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS ) {
			//보스 몬스터
			if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
				sAddColorEffect[SMC_R] = 130;
				sAddColorEffect[SMC_G] = 50;
				sAddColorEffect[SMC_B] = 70;
			}
		}

	return TRUE;
}

int smCHAR::SetTransPlayerInfo( smTRNAS_PLAYERINFO *lpTransPlayerInfo )
{
	memcpy( &smCharInfo , &lpTransPlayerInfo->smCharInfo , sizeof( smCHAR_INFO ) );
	smCharInfo.lpMonInfo = nullptr;
	ResetAttackTrans();

	if ( !PatLoading )
		AddLoaderPattern( (smCHAR *)&Head , smCharInfo.szModelName , smCharInfo.szModelName2 );

	pX = lpTransPlayerInfo->x;
	pY = lpTransPlayerInfo->y;
	pZ = lpTransPlayerInfo->z;

	FormSetPlayerInfo();

	if ( smCharInfo.ClassClan )
	{
		//클랜 정보
		ClanInfoNum = ReadClanInfo( smCharInfo.ClassClan );
		dwClanInfoTime = dwPlayTime;

		if ( GetClanCode(smCharInfo.ClassClan)==rsBlessCastle.dwMasterClan )	//캐슬 마스터 클랜
			Clan_CastleMasterFlag = TRUE;
	}	

	PkMode_CharState = 0;

	return TRUE;
}

int smCHAR::SetTransPlayerInfoQuick( smTRNAS_PLAYERINFO_QUICK *lpTransPlayerInfo )
{
	int len = sizeof(smTRNAS_PLAYERINFO_QUICK) - lpTransPlayerInfo->size;

	ZeroMemory( &smCharInfo , sizeof(smCHAR_INFO) );
	smCharInfo.Life[0] = 10;
	smCharInfo.Life[1] = 50;

	memcpy( &smCharInfo , &lpTransPlayerInfo->smCharInfo , sizeof( smCHAR_INFO )-len );
	smCharInfo.lpMonInfo = nullptr;
	ResetAttackTrans();

	if ( !PatLoading )
		AddLoaderPattern( (smCHAR *)&Head , smCharInfo.szModelName , smCharInfo.szModelName2 );

	pX = lpTransPlayerInfo->x;
	pY = lpTransPlayerInfo->y;
	pZ = lpTransPlayerInfo->z;

	FormSetPlayerInfo();

	if ( smCharInfo.ClassClan ) 
	{
		//클랜 정보
		ClanInfoNum = ReadClanInfo( smCharInfo.ClassClan );
		dwClanInfoTime = dwPlayTime;

		if ( GetClanCode(smCharInfo.ClassClan)==rsBlessCastle.dwMasterClan )	//캐슬 마스터 클랜
			Clan_CastleMasterFlag = TRUE;
	}
	
	PkMode_CharState = 0;

	return TRUE;
}

int smCHAR::SendCharInfo( smWINSOCK *lpsmsock )
{

	smTRNAS_PLAYERINFO	TransPlayerInfo;

	memcpy( &TransPlayerInfo.smCharInfo , &smCharInfo , sizeof( smCHAR_INFO ) );
	TransPlayerInfo.smCharInfo.lpMonInfo = nullptr;
	TransPlayerInfo.size = sizeof( smTRNAS_PLAYERINFO );
	TransPlayerInfo.code = smTRANSCODE_PLAYERINFO;
	TransPlayerInfo.dwObjectSerial = dwObjectSerial;

	TransPlayerInfo.x = pX;
	TransPlayerInfo.y = pY;
	TransPlayerInfo.z = pZ;

	return lpsmsock->Send( (char *)&TransPlayerInfo , TransPlayerInfo.size , TRUE );
}

