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

#include "game/actors/ActorInternalState.h"
#include "game/actors/ActorLoadingState.h"

smCHAR::smCHAR()
{
	BodyModel.reset();
    BodyPose.reset();
	HeadModel.reset();
    HeadPose.reset();

	Init();
}

smCHAR::~smCHAR()
{

}

void smCHAR::Init()
{
	//######################################################################################
	//작 성 자 : 오 영 석
	TalkPose.reset();
    SocketPose.reset();
    SocketFrame = -1;
    BodyTalkNodes.clear();
    HeadTalkNodes.clear();
	TalkFrame = TalkSoundSum= 0;
	lpTalkModelParent = NULL;
	lpTalkMotionInfo = NULL;

	::ZeroMemory( &FrameInfo, sizeof(SMotionStEndInfo) );
	//######################################################################################

    BodyPose.reset(); HeadPose.reset();
    BodyModel.reset(); HeadModel.reset();
    MotionInfo = nullptr;
	frame = 0;
	action = 0;
	Flag = 0;
	pX=pY=pZ= 0;
	Angle.x = Angle.y = Angle.z = 0;
	MoveFlag = FALSE;
	FrameCnt = 0;
	Counter = 0;

	frame = 0;

	ZeroMemory( PlayBuff , sizeof( smPLAYBUFF ) * PLAYBUFF_SIZE );
	PlayBuffCnt = 0;
	PlayBuffPosi_End = 0;
	PlaybackPace = {};
	PlayHeldValid = FALSE;

	TransMinCnt = 8;
	TransLevel  = 0;
	TransDelayMax = PLAYCOUNT_PER_SECOND * 5;
	PatLoading = 0;

	HvLeftHand = {};
	HvRightHand = {};
	HvLeftHand.dwItemCode = 0;
	HvRightHand.dwItemCode = 0;

	HvLeftHand.ColorBlink = 0;
	HvRightHand.ColorBlink = 0;

//	int		ColorBlink;
//	short	sColors[4];
	/*
	HvRightHand.sColors[SMC_R] = 0;
	HvRightHand.sColors[SMC_G] = 0;
	HvRightHand.sColors[SMC_B] = 190;
	HvRightHand.sColors[SMC_A] = 96;

	HvLeftHand.sColors[SMC_R] = 0;
	HvLeftHand.sColors[SMC_G] = 0;
	HvLeftHand.sColors[SMC_B] = 0;
	HvLeftHand.sColors[SMC_A] = -180;
	*/


	wStickItems[0] = -1;
	wStickItems[1] = -1;
	wStickItems[2] = -1;
	wStickItems[3] = -1;

	DisplayFlag = 0;
	AnimDispMode = 0;
	PatDispMode = DISP_MODE_PATMAIN;
	MotionSelectFrame = 0;

	smMotionInfo = 0;

	//######################################################################################
	//작 성 자 : 오 영 석
	smMotionInfo2 = 0;
	//######################################################################################


	DisplayTools = TRUE;

	dwTarget	= FALSE;

	if ( smStage ) lpStage = smStage;

	//움직일 다음 목적 좌표
	ptNextTarget.x = 0;
	ptNextTarget.y = 0;
	ptNextTarget.z = 0;

	//목적 캐릭터 ~~ 
	lpTargetPlayInfo =0;		//목표 캐릭터 (서버용)
	lpTargetChar     =0;		//목표 캐릭터 (클라이언트용)

	lpMasterPlayInfo = 0;		//주인 캐릭터 ( 서버용 )

	//체력 임시 설정
	smCharInfo.Life[0] = 100;
	smCharInfo.Life[1] = 100;
	smCharInfo.State = 0;
	//smCharInfo.Brood = 0;

	dwLastTransTime = dwPlayTime;

	FrameCounter = 0;

	PatWidth = 0;
	PatHeight = 0;
	PatSizeLevel = 0;

	FrameStep = 80;
	MoveSpeed = 250;		//이동 움직임 값
	AttackSpeed = fONE;		//공격 속도

	lpExt1 = 0;
	lpExt2 = 0;
	lpExt3 = 0;
	lpExt4 = 0;

	//채팅 문자열 초기화
	dwChatMessageTimer = dwPlayTime;
	//전송 버퍼 초기화
	srTransBuffSize = 0;

	dwActionItemCode = 0;		//기본 액셕 아이템 

	ShootingMode = FALSE;
	ShootingFlag = FALSE;
	chrAttackTarget = 0;

	AttackToolRange = 0;
	AttackAnger = 0;
	AttackIce = 0;
	OnStageField = -1;
	OnStageFieldState = 0;
	OldMotionState = 0;

	OverLapPosi = 0;
	OverLapPosi2 = 0;
	lpCharOverLap = 0;			//겹친 캐릭터의 포인트

	TargetMoveCount = 0;		//목표 이동좌표 카운터

	AttackSocket = smLib3d::NoIndex;
    ShieldSocket = smLib3d::NoIndex;
    std::fill(std::begin(BackSockets), std::end(BackSockets), smLib3d::NoIndex);
    std::fill(std::begin(DualBackSockets), std::end(DualBackSockets), smLib3d::NoIndex);

	NearPlayCount = 256;		//근처에 유저 확인 카운터 ( 서버에서 사용 )
	AttackCritcal = 0;			//크리티컬 힛 설정

	AutoMoveStep = 0;

	LevelLog	= 0;

	dwNextMotionCode = 0;
	PosBeginCount = 0;

	EnableStateBar = 0;
	DisplayAlpha = 0;			//반투명도
	RendAlpha = 0;				//반투명 캐릭
	AttackSkil = 0;				//스킬공격
	AttackEffect = 0;			//공격용 효과 초기화

	dwDispAppSkill = 0;
	dwDispAppSkillMask = 0;

	HoSkillCode = 0;
	PartyFlag = 0;
	dwAttackPlayTime = 0;
	
	PlaySlowCount = 0;
	PlaySlowSpeed = 0;
	PlayCurseLazy = 0;
	PlayStunCount = 0;
	PlayStopCount = 0;
	ServerCode = 0;

	PlayHolyMind[1] =0;			//데미지 약화 기능 ( [0] 감소된 데미지% [1] 유지시간 )
	PlayHolyPower[1] =0;		//데미지 강화 기능 ( [0] 강화된 데미지% [1] 유지시간 )
	PlayPoison[1] = 0;			//독 공격 받음
	DispPoison = 0;				//독 표시
	PlayHolyIncantation[1] = 0;	//몬스터 현혹
	PlayVanish = 0;				//배니쉬 스킬 적용상태
	PlayCurseQuest = 0;			//저주 퀘스트
	PlayVague = 0;
	PlayDistortion = 0;
	PlayInvincible = 0;
//	Bless_HealLimit = 0;

	dwForceOfNatureTime = 0;	//포스오브 네이쳐 유지시간
	dwHallOfValhallaTime = 0;	//홀오브발할라 유지시간


	AttackSkillRange = 0;

	RecvExp = 0;				//이캐릭으로 부터 받은 경험치 

	sAddColorEffect[0] = 0;
	sAddColorEffect[1] = 0;
	sAddColorEffect[2] = 0;
	sAddColorEffect[3] = 0;

	((DWORD *)smCharInfo.wPlayClass)[0] = 0;

	RenderLatter = FALSE;
	dwUpdateCharInfoTime = 0;

	dwTradeMsgCode = 0;
	EventAttackCount = 0;

	dwClanManageBit = 0;

	lpAttackDamageList = 0;
	lpAttackDamageList_BlessCastle = 0;

	dwForceOrbCode = 0;		//포스오브 적용 코드
	dwForceOrbTime = 0;		//포스오브 유지시간

	// 박재원 - 데미지 부스터(생명력)
	dwLifeBoosterCode = 0; // 박재원 - 부스터 아이템(생명력) 코드
	dwLifeBoosterTime = 0; // 박재원 - 부스터 아이템(생명력) 유지시간
	// 박재원 - 데미지 부스터(기력)
	dwManaBoosterCode = 0; // 박재원 - 부스터 아이템(기력) 코드
	dwManaBoosterTime = 0; // 박재원 - 부스터 아이템(기력) 유지시간
	// 박재원 - 데미지 부스터(근력)
	dwStaminaBoosterCode = 0; // 박재원 - 부스터 아이템(근력) 코드
	dwStaminaBoosterTime = 0; // 박재원 - 부스터 아이템(근력) 유지시간

	// 장별 - 스킬 딜레이
	dwSkillDelayCode = 0;
	dwSkillDelayTime = 0;

	dwLinkObjectCode = 0;
	lpLinkPlayInfo = 0;
	lpLinkChar = 0;

	PkMode_CharState = 0;
	dwClanCode = 0;
	UseObject_VirtualLife = 0;


#ifndef _W_SERVER
	//(Only client)
	//Effects for weapons
	WeaponEffect = 0;
	dwWeaponEffectTime = 0;

	ClanInfoNum = -1;						//Clan Information initialized
	Clan_CastleMasterFlag = 0;				//Clan lords
	dwClanInfoTime = 0;
	TryAttackCount = 0;

	sBlessCastle_Damage[0] = sBlessCastle_Damage[1] = 0;	//Siege individual damage value added


#else
	dwTargetLockTime = 0;

	lpCompulsionPlayInfo = 0;	//Line Draw Characters
	dwCompulsionTime = 0;		//Attract attention time

	dwAssassinEyeTime = 0;		//Eosesin child applies Monster
	AssassinEyeParam = 0;		//Eosesin child applies Monster
	dwWarCryTime = 0;
	WarCryCritical = 0;
	dwVisTenusTime = 0;

	//Monster movement step configuration
	sMoveStepCount[0] = 0;
	sMoveStepCount[1] = 0;

	DontMoveFlag = 0;

	Clan_CastleMasterFlag = 0;				//Monster billing flag (for nine minutes for the server to not attack each other)


#endif

}

int smCHAR::Close()
{
	Flag = 0;

    TalkPose.reset();
    SocketPose.reset();
    SocketFrame = -1;
    BodyTalkNodes.clear();
    HeadTalkNodes.clear();
    MotionInfo = nullptr;
    lpTalkMotionInfo = nullptr;
    lpTalkModelParent = nullptr;
    DisplayFlag = FALSE;
    FlagShow = FALSE;
    BodyPose.reset(); HeadPose.reset();
    Priston::Assets::RetireCharacterModel(std::move(HeadModel));
    Priston::Assets::RetireCharacterModel(std::move(BodyModel));
    Priston::Assets::RetireCharacterModel(std::move(HvLeftHand.Model));
    Priston::Assets::RetireCharacterModel(std::move(HvRightHand.Model));

	HvLeftHand = {};
	HvRightHand = {};

	smMotionInfo = 0;
	smMotionInfo2 = 0;

	dwDispAppSkill = 0;

	if ( lpAttackDamageList ) {
		delete[] lpAttackDamageList;
		lpAttackDamageList = 0;
	}

	return TRUE;
}

