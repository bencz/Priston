#include "game/skills/SkillCodes.h"
#include "game/world/Stage.h"
#ifndef	_CHARACTER_HEADER

#define	_CHARACTER_HEADER

#include "assets/models/PatternCache.h"
#include "game/actors/RemotePlayback.h"
#include "game/actors/ActorSlots.h"
#include <optional>
namespace Priston::Assets { struct CharacterModel; }


#include "network/protocol/smPacket.h"

#define PLAYBUFF_SIZE		256
#define PLAYBUFF_MASK		255

// The most ticks a packet's last key links over to the next packet's first key: a monster's packets leave 4 between
// them, a player's 1.
constexpr int kPlayHeldGapMost = 8;

//초당 프로그램 진행 카운터
#define PLAYCOUNT_PER_SECOND		70
/*
#define DIST_TRANSLEVEL_NEAR	0x12000				//((64*3)^2)*2	
#define DIST_TRANSLEVEL_HIGH	0xC8000				//((64*8)^2)*2	
#define DIST_TRANSLEVEL_MHIGH	0x120000			//((64*12)^2)*2	
#define DIST_TRANSLEVEL_MID		0x200000			//((64*16)^2)*2		
#define DIST_TRANSLEVEL_LOW		0x320000			//((64*20)^2)*2	

#define DIST_TRANSLEVEL_DISCONNECT	0x320000			//((64*20)^2)*2	
#define DIST_TRANSLEVEL_CONNECT		0x200000			//((64*16)^2)*2	
*/

#define DIST_TRANSLEVEL_NEAR	0x12000				//((64*3)^2)*2	
#define DIST_TRANSLEVEL_HIGH	0x48000				//((64*6)^2)*2	
#define DIST_TRANSLEVEL_MHIGH	0xC8000				//((64*10)^2)*2	
#define DIST_TRANSLEVEL_MID		0x120000			//((64*12)^2)*2		
#define DIST_TRANSLEVEL_LOW		0x320000			//((64*20)^2)*2	

#define DIST_TRANSLEVEL_DISCONNECT	0x320000			//((64*20)^2)*2	
#define DIST_TRANSLEVEL_CONNECT		0x120000			//((64*12)^2)*2	

//파티 공유 제한 거리
#define	PARTY_GETTING_DIST		(18*64*18*64)
//파티 공유 제한 거리 ( 표시용 )
#define	PARTY_GETTING_DIST2		(17*64*17*64)


#define PLAYSERVER_SENDCOUNTER		(70*1)				//1초다

//######################################################################################
//작 성 자 : 오 영 석
#define	ICE_FOOT_COUNT_MAX		20
#define	ICE_FOOT_LIFE_TIME		5000
#define	ICE_FOOT_ALPHA_STEP		(200.f / float(ICE_FOOT_LIFE_TIME))
struct SIceFootInfo
{
	int     Life;
	int     TypeNum;
	DWORD   dwPlayTime;
	POINT3D FootPos;
	POINT3D FootAngle;
};
//######################################################################################



#define	DISP_MODE_PATMAIN	1
#define	DISP_MODE_PATSUB	2

//######################################################################################
//작 성 자 : 오 영 석
#define	DISP_MODE_PATTALK	4
//######################################################################################

#define CHAR_FRAME_MASK		0x00FFFFFF
#define CHAR_FRAME_SELSHIFT	24	

struct smCHARTOOL
{
	smLib3d::Index Socket = smLib3d::NoIndex;
	std::shared_ptr<const Priston::Assets::CharacterModel> Model;
    std::optional<smLib3d::Pose> Pose;
	DWORD	dwItemCode{};

	int	SizeMax{},SizeMin{};

	int		ColorBlink{};
	short	sColors[4]{};
	DWORD	DispEffect{};
	int		BlinkScale{};
	int		EffectKind{};

	int		TexMixCode{},TexScroll{};
};

#define	SKILL_EFFECT_FIREFLOWER		0x12000010


//스킬 적용 마스크
#define	SKILL_APPMASK_EXTREME_SHIELD		0x0001
#define	SKILL_APPMASK_PHYSICAL_ABSORB		0x0002
#define	SKILL_APPMASK_AUTOMATION			0x0004
#define	SKILL_APPMASK_ANGER					0x0008
#define	SKILL_APPMASK_SPARK_SHIELD			0x0010
#define	SKILL_APPMASK_GODLY_SHIELD			0x0020


#define	SKILL_APPMASK_HOLY_BODY				0x00010000


//스킬 적용 마스크 ( 몬스터 속성 )
//#define	SKILL_APPMASK_ICE					0x0010


//데미지를 준 유저를 기억시킴
struct	ATTACK_DAMAGE_LIST	{
	DWORD	dwUserCode;
	int		DamageCount;
	int		Count;
};

#define	ATTACK_DAMAGE_LIST_MAX			100


class smCHAR {

	DWORD	Head{};

public:

	int		DisplayFlag{};		//화면 출력 여부
	//int		DisplayHead;		//머리 츨력 여부
	int		DisplayTools{};		//무기 출력 여부

	Priston::World::Stage	*lpStage{};		//해당 배경 포인트
	DWORD		dwObjectSerial{};	//객체 고유 번호
	int			AutoPlayer{};		//자동 플레이어 ( TRUE 일 경우 서버로 부터 움직임을 받는다 )

    std::shared_ptr<const Priston::Assets::CharacterModel> BodyModel, HeadModel;
    std::optional<smLib3d::Pose> BodyPose, HeadPose, TalkPose;
    // The head's pose equals the body's at one frame (one skeleton and its tracks): it takes the body's evaluation.
    bool HeadSharesBodyPose{false};
    // What EvaluateModels last showed: the poses' revisions after it, the ticks sampled, the root and the speech
    // overlay. Equal inputs evaluate nothing; a held sampling (EvaluateModels' interval) only moves the root.
    struct ShownPoses
    {
        std::uint64_t body = 0, head = 0;
        int bodyTicks = 0, headTicks = 0;
        DWORD frame = 0;
        const smMOTIONINFO *motion = nullptr;
        smLib3d::Matrix root;
        std::optional<double> rotationEnd;
        bool talking = false;
        DWORD talkFrame = 0;
    } Shown;
    std::vector<smLib3d::Index> BodyTalkNodes, HeadTalkNodes;

    smCHARTOOL HvLeftHand{}, HvRightHand{};

	smLib3d::Matrix HvLeftHand_Matrix{};	//왼손 무기 행렬 복사
	smLib3d::Matrix HvRightHand_Matrix{}; //오른손 무기 행렬 복사

	int		Rend_HvLeftHand{};		//무기 렌더링 유무
	int		Rend_HvRightHand{};		//무기 렌더링 유무


	smLib3d::Index BackSockets[3] = {smLib3d::NoIndex, smLib3d::NoIndex, smLib3d::NoIndex};		//등쪽 무기 착용
	// The dual weapon's town sockets, right and left (Assassin daggers); none when it stays in the hands.
	smLib3d::Index DualBackSockets[2] = {smLib3d::NoIndex, smLib3d::NoIndex};
	smLib3d::Index AttackSocket = smLib3d::NoIndex;		//공격 패드 오브젝트
	smLib3d::Index ShieldSocket = smLib3d::NoIndex;		//방패 패드 오브젝트

	int		AttackToolRange{};	//공격 사정거리
	int		AttackAnger{};		//공격시 분도치 ( 그냥 보기 좋게 하기 위함 )
	int		AttackIce{};			//얼음 공격 받음

	
	Priston::Actors::ActorFlag	Flag;
	int		pX{},pY{},pZ{};		// 좌표
	int		AttackX{},AttackY{},AttackZ{};		// 좌표
	int		PHeight{};		// 바닥 높이 좌표
	int		FallHeight{};		// 떨어진 높이
	int		OnStageField{};	// 밟고 서있는 바닥 필드 번호
	int		OnStageFieldState{};	//바닥 필드의 속성값

	int		PatLoading{};		//현재 로딩 중인지...

	int		PatWidth{};		//캐릭터 넓이
	int		PatHeight{};		//캐릭터 높이

	int		PatSizeLevel{};	//캐릭터 크기 단계 ( 0 ~ 3 )

	int		OverLapPosi{};	//다른 캐릭터와 위치가 겹침
	int		OverLapPosi2{};	//다른 캐릭터와 위치가 겹침
	smCHAR	*lpCharOverLap{};	//겹친 캐릭터의 포인트

	POINT3D Posi{};
	POINT3D Angle{};

	int		MoveMode{};	//이동 모드 ( 0 - 걷기 1-달리기 )
	int		MoveFlag{};
	int		MoveCnt{};	// 통신시 받은 데이타가 없을경우 자동 이동할때 거리 제한 카운터
	int		tx{},tz{};		// 목표 이동 좌표
	int		TargetMoveCount{};	//목표 이동 좌표 카운터
	int		WaterHeight{};		//물 높이

	DWORD	dwActionItemCode{};	//주 움직임에 관련된 코드
	DWORD	dwItemSetting{};		//아이템 세팅 방법( 0-구분 없음 1-마을필드 구분 )
	DWORD	dwActionItemTwoHand{};	//양손 무기 첵크

	short	wStickItems[4]{};		//장착 아이템 번호

	//화살 및 던지기 모드
	int		ShootingMode{};	//발사형 공격 모드 ( TRUE )
	int		ShootingFlag{};	//현재 발사됬는지 여부
	int		ShootingKind{};	//발사 구분
	POINT3D	ShootingPosi{};	//발사 위치

	POINT3D	ShootingAngle{};	//발사 방향
	int		ShootingCount{};	//발사 카운터

	smCHAR	*chrAttackTarget{};	//공격 목표 캐릭터
	int		AttackCritcal{};		//크리티컬 공격 유무
	int		AttackCriticalCount{};//크리티컬 공격 카운터 ( 연속 공격시 )
	int		AttackExp{};			//공격시 경험치
	int		AttackSkil{};			//스킬 공격 코드
	int		AttackEffect{};		//공격시 특수 이펙트 표시
	int		LastSkillParam{};		//최근 스킬공격 구분 코드 ( 카오스카라 땜에 땜빵용으로 추가 )

	std::int64_t	RecvExp{};			//경험치 부여 받음

	POINT3D	ptNextTarget{};	//다음 이동 목표
	POINT3D	PosiAround{};		// 주변 위치 이곳을 멀리 벗어나지 못하게 함 (근처에서만..)
	int		DistAroundDbl{};	// 주변 경계 거리 한계치
	int		TragetTraceMode{};	//추적 모드 값 (서버사용 )

	POINT3D	PosBeginMove{};		//이동 시작시의 좌표
	DWORD	PosBeginCount{};

	DWORD	dwNextMotionCode{};	//다음 동작 예약

	int		ChargingFlag{};		//차징 플랙

	//######################################################################################
	//작 성 자 : 오 영 석
	DWORD	TalkFrame{};		// 표정 프레임
	DWORD	TalkSoundSum{};

	SMotionStEndInfo	FrameInfo{};
	//######################################################################################

	int		action{};
	DWORD	frame{};
	int		FrameCnt{};
	int		FrameStep{};		//프레임 바뀜 값
	int		MoveSpeed{};		//이동 움직임 값
	int		AttackSpeed{};	//공격 속도

	int		ActionPattern{};	// 움직임 패턴

	DWORD	dwEventFrameExt[4]{};	//이벤트 프레임 확장

	int		NearPlayCount{};	//근처에 다른 유저가 존재 하는지 확인 ( NPC/몬스터 )
	int		ReopenCount{};	//몬스터 시간이 지나 재출현 시킬 카운터
	int		AutoMoveStep{};	//자동 이동시 스텝 카운터
	short	sMoveStepCount[2]{};		//이동 스텝 루프 가운터

	int		Counter{};
	int		FrameCounter{};			//모션 시작부터 끝날때 까지 사용되는 카운터

	int		RendSucess{};				//화면상의 렌더링 성공 여부
	RECT	RendRect2D{};				//렌더링된 2D 좌표 영역
	POINT3D	RendPoint{};				//렌더링된 2D 좌표 ( x,y,z )
	int		FlagShow{};				//화면표시 플랙 ( 0 - 화면 출력 불허 )

	//채팅
	char	szChatMessage[256]{};		//채팅 문자열
	DWORD	dwChatMessageTimer{};		//채팅 문자를 표시 종료시간 기록

	//상점
	char	szTradeMessage[128]{};	//상점 메세지 문자열
	DWORD	dwTradeMsgCode{};			//상점 메세지 코드


	Priston::Actors::ActorBuffer<char, TRANS_BUFF_SIZE>	srTransBuff;	//전송할 데이타 대기용 버퍼
	int		srTransBuffSize{};				//전송할 데이타 대기용 버퍼 크기

	//통신 관련
	int		ServerCode{};				//해당 캐릭터 서버 코드

	smWINSOCK *TransSock{};

	int		TransSendWait{};			//통신 포트 기다림
	int		TransLastSendCnt{};		//통신 마지막 전송 시간
	int		TransLastSendTime{};		//통신 마지막 전송의 시간차 ( 속도 첵크용 )
	int		TransMinCnt{};			//최소 교신 카운터
	int		TransLevel{};				//통신의 중요 단계
	int		TransDelayMax{};			//통신 지연 최대치 ( 이시간을 넘으면 재시도 )

	Priston::Actors::ActorBuffer<smPLAYBUFF, PLAYBUFF_SIZE>	PlayBuff;	//플레이 진행 상황을 버퍼에 저장하여 통신시 버퍼링함
	int		PlayBuffCnt{};					//PlayBuff 의 카운터
	Priston::Game::RemotePlaybackPace	PlaybackPace{};
	smPLAYBUFF	PlayHeldKey{};				// the last packet's last key, played once the next packet links on to it
	int		PlayHeldTime{};
	BOOL	PlayHeldValid{};
	int		PlayBuffPosi_End{};				//PlayBuff 버퍼링 끝 위치

	DWORD	dwLastTransTime{};				//마지막 교신 시간
	int		LastPlayDataType{};				//마지막 교신한 데이타 타입

	smCHAR_INFO		smCharInfo{};				//유저 정보
	smCHAR_MONSTER_INFO	smMonsterInfo{};		//몬스터 관련 구조

	int		AnimDispMode{};			//동작 표시 모드 ( 0-모두 표시 1-한개씩 표시)
	int		PatDispMode{};			//패턴 표시 모드 ( 0-비표시 1-메인 2-서브만 3-모두 )

	int		MotionSelectFrame{};		//현재의 프레임의 모션의 번호 ( 0 , 1 )

	smMODELINFO		*smMotionInfo{};	//모델의 동작별 프레임과 정보
	smMODELINFO		*smMotionInfo2{};	//모델이 2개일 경우 1차모델에서 데이타가 없는경우 2차모델의 데이타를 출력
	smMOTIONINFO	*MotionInfo{};

	//######################################################################################
	//작 성 자 : 오 영 석
	const smMODELINFO		*lpTalkModelParent{};
	const smMOTIONINFO	*lpTalkMotionInfo{};
	//######################################################################################


	DWORD			OldMotionState{};			//이전의 모션 속성 정보
	DWORD			dwTarget{};				//상대방이 주인공을 겨냥한 액션일경우

	//소환된 캐릭터 ( 마스터 유저가 존재 )
	rsPLAYINFO		*lpMasterPlayInfo{};		//주인 캐릭터 (서버용)

	int						nCheckChar{};		//내가 불러낸 공격 캐릭터 구분 (서버용) // 장별 - 소울스톤

	//목적 캐릭터 ~~ 
	rsPLAYINFO		*lpTargetPlayInfo{};		//목표 캐릭터 (서버용)
	smCHAR			*lpTargetChar{};			//목표 캐릭터 (클라이언트용)
	int				AttackUserFlag{};			//몬스터가 유저를 공격함
	DWORD			dwTargetLockTime{};		//목표 변경 금지

	DWORD			dwLinkObjectCode{};		//연결된 오브젝트 코드
	rsPLAYINFO		*lpLinkPlayInfo{};		//연결된 플레이어
	smCHAR			*lpLinkChar{};			//연결된 캐랙터

	//공격당한 캐릭터 정보 ( 몬스터 경험치 배분을 목적 - 서버용 )
	rsPLAYINFO		*lpExpAttackPlayInfo{};
	int				ExpAttackLife{};
	DWORD			dwExpAttackTime{};
	TRANS_ATTACKDATA AttackTrans{};			//공격 데이타 버퍼
	DWORD			dwAttackPlayTime{};		//공격 적용 시간

	int				PotionLog{};				//포션 사용 기록
	int				LevelLog{};				//레벨 변화 기록
	int				CriticalLog{};			//크리티컬 로그

	int				EnableStateBar{};			//체력바 그리기 옵션
	int				MotionRecordCount{};		//모션 정보 기록 카운터
	int				OpenStartPostion{};		//캐릭터의 시작 출신깃발 번호 (서버용)

	int				DisplayAlpha{};			//반투명도 ( 임시 반투명 출력 )
	int				RendAlpha{};				//반투명도 ( 원래 반투명 캐릭터 )
	int				RenderLatter{};			//렌더링 나중에

	DWORD			dwDispAppSkill{};			//스킬 적용표시
	DWORD			dwDispAppSkillMask{};		//스킬 적용표시 마스크 ( 동기를 맞추기 위함 )
	int				HideWeapon{};				//무기 숨김
	int				MotionLoop{};				//반복 모션 횟수
	int				MotionLoopSpeed{};		//반복 모션용 프레임 속도
	int				MotionEvent{};			//모션 이벤트 플랙
	int				WeaponEffect{};			//무기용 속성 이펙트
	DWORD			dwWeaponEffectTime{};		//무기용 속성 이펙트 카운터
	int				EnchantEffect_Point{};	//스킬 EnchantWeapon 의 스킬 포인트

	rsPLAYINFO		*lpCompulsionPlayInfo{};	//시선끌기 캐릭터
	DWORD			dwCompulsionTime{};		//시선끌기 시간

	DWORD			dwAssassinEyeTime{};		//어세신아이 적용 몬스터
	int 			AssassinEyeParam{};		//어세신아이 적용 몬스터
	DWORD			dwWarCryTime{};			// War Cry (Martial Artist) ends, dwPlayServTime; 0 when not under it
	int				WarCryDamage[2]{};		// the Attack_Damage War Cry took
	int				WarCryCritical{};		// subtracted from the critical chance of its attackers (negative)
	DWORD			dwVisTenusTime{};		// Vis Tenus (Magician) ends (server: dwPlayServTime, client: dwPlayTime); 0 when not under it
	int				VisTenusLife{};			// the maximum life it took
	int				VisTenusDamage[2]{};	// the Attack_Damage it took
	short			VisTenusSkillDamage[2]{};	// the smMonsterInfo.SkillDamage it took
	short			VisTenusScale{};		// client: wPlayClass[1] before it shrank the monster


	////////////////////// 클랜 //////////////////////////
	int				ClanInfoNum{};			//클랜 정보 번호
	DWORD			dwClanInfoTime{};			//클랜 정보 받은 시간
	DWORD			dwClanManageBit{};		//클랜 관리 표시
	int				Clan_CastleMasterFlag{};	//성주 클랜원 이다!

	//확장용
	void			*lpExt1{};				//(서버) 필드 구조체 연결 포인터
	void			*lpExt2{};
	void			*lpExt3{};
	void			*lpExt4{};

	POINT3D			HoSkillPos{};				//스킬 관련 좌표
	int				HoSkillCode{};			//관련 스킬 코드
	int				HoSkillMode{};			//스킬 소환수 행동모드

	int				PartyFlag{};				//파티 플랙
	int				PartyParam{};				//파티 파라메터

	// 공격 받은 속성 
	int				PlaySlowCount{};		//느려지는 공격 받음
	int				PlaySlowSpeed{};		//느려지는 속도
	int				PlayCurseLazy{};		// Curse Lazy ticks on a monster; its play data shows the curse
	int				PlayStunCount{};		//중립 상태 카운터
	int				PlayStopCount{};		//움직임이 멈춤 카운터
	short			PlayHolyMind[2]{};	//데미지 약화 기능 ( [0] 감소된 데미지% [1] 유지시간 )
	short			PlayHolyPower[2]{};	//데미지 강화 기능 ( [0] 강화된 데미지% [1] 유지시간 )
	short			PlayPoison[2]{};		//독에 공격 ( [0] 감소될 데미지 [1] 해독시간 )
	short			PlayHolyIncantation[2]{};	//몬스터 현혹 스킬 ( [0] 임시 [1] 유지시간 )
	int				PlayVanish{};			//배니쉬 스킬적용
	int				PlayCurseQuest{};		//저주 퀘스트 모드
	int				PlayVague{};			//보그 스킬적용
	int				PlayDistortion{};		//디스토션 (몬스터 왜곡)
	int				PlayInvincible{};		//무적 아이템
	
	BOOL			CheckFlagIce{};		//아이스 속성 플래그값


	int				DispPoison{};			//독감염 표시

	DWORD			dwForceOfNatureTime{};	//포스오브 네이쳐 유지시간
	DWORD			dwHallOfValhallaTime{};	//홀오브발할라 유지시간


	int				AttackSkillRange{};		//몬스터가 스킬 범위 공격 사용

	int				EventAttackCount{};		//이벤트 공격 카운터 ( 뿅망치 등 )
	DWORD			dwEventAttackParam{};

	short			sAddColorEffect[4]{};		//색상추가
	int				DispLifeBar{};			//생명바 표시

	DWORD			dwUpdateCharInfoTime{};	//업데이트 시도 시간
	DWORD			dwLastRecvAttackTime{};	//마지막 공격 받은 시간

	int				TryAttackCount{};			//공격시도 횟수

	///////////////// Force Orb ////////////////////
	DWORD			dwForceOrbCode{};			//포스오브 적용 코드
	DWORD			dwForceOrbTime{};			//포스오브 유지시간

	// 박재원 - 데미지 부스터(생명력)
	DWORD			dwLifeBoosterCode{}; // 박재원 - 부스터 아이템(생명력) 코드
	DWORD			dwLifeBoosterTime{}; // 박재원 - 부스터 아이템(생명력) 유지시간
	// 박재원 - 데미지 부스터(기력)
	DWORD			dwManaBoosterCode{}; // 박재원 - 부스터 아이템(기력) 코드
	DWORD			dwManaBoosterTime{}; // 박재원 - 부스터 아이템(기력) 유지시간
	// 박재원 - 데미지 부스터(근력)
	DWORD			dwStaminaBoosterCode{}; // 박재원 - 부스터 아이템(근력) 코드
	DWORD			dwStaminaBoosterTime{}; // 박재원 - 부스터 아이템(근력) 유지시간

	//박재원 - 이터널 라이프, 페이틀 에지, 어버트 스크롤(공성 아이템 스크롤)
	DWORD			dwSiegeItem_ScrollCode_Eternal{};			// 이터널 라이프
	DWORD			dwSiegeItem_ScrollTime_Eternal{};
	DWORD			dwSiegeItem_ScrollCode_Fatal{};			//페이틀 에지
	DWORD			dwSiegeItem_ScrollTime_Fatal{};
	DWORD			dwSiegeItem_ScrollCode_Avert{};			//어버트 스크롤
	DWORD			dwSiegeItem_ScrollTime_Avert{};

	// 장별 - 스킬 딜레이
	DWORD			dwSkillDelayCode{};
	DWORD			dwSkillDelayTime{};

	////////////// 공성모드 State 백업 //////////////

	int				PkMode_CharState{};		//공성모드 객체의 속성 백업 ( smCHAR_STATE_NPC / ENEMY / USER )
	int				DontMoveFlag{};			//움직이지 않는 물체
	DWORD			dwClanCode{};				//클랜코드

	int				UseObject_VirtualLife{};	//물체 가상 생명력 사용
	short			sObject_VirtualLife[2]{};	//물체 가상의 생명력
	short			sObject_DisplayLife[2]{};	//물체 가상의 생명력 출력용

	int				sBlessCastle_Damage[2]{};		//0-Damage 1-Killing Count


	ATTACK_DAMAGE_LIST	*lpAttackDamageList{};				//공격을 한 유저와 공격치를 저장하는 경우
	ATTACK_DAMAGE_LIST	*lpAttackDamageList_BlessCastle{};	//공격을 한 유저와 공격치를 저장하는 경우 (블레스캐슬)


	smCHAR();
	~smCHAR();
	void Init();
	int Close();

	int SetPosi( int x, int y, int z , int angX, int angY, int angZ );

	int SetTargetPosi( int x, int z );
	int SetTargetPosi2( int x, int z );

	//공격 포인트 좌표를 구한다
	int GetAttackPoint( int *nX, int *nY, int *nZ );
	//도구 위치 포인트 구하기
	int GetToolBipPoint( smCHARTOOL *ChrTool, int *nX, int *nY, int *nZ );

	//다음 목적 좌표 설정
	int SetNextTarget( int x, int y, int z );

	int MoveAngle( int step );		//이동
	int MoveAngle2( int step );		//이동 ( 정밀 )

	int ChangeMoveMode();			//이동 모드 변경

	int StartHandEffect( int Mode );	//손에 효과 주기 ( 파이곤 용 )

	int SetAction( int nAction );
	//움직임 동작 설정
	int ChangeMotion( int Motion , int DpMode=0 );

	//######################################################################################
	//작 성 자 : 오 영 석
	int AutoChangeTalkMotion( int TalkModeType );
	//######################################################################################

	//프레임 번호로 동작을 찾는다
	int FindActionFromFrame( int sframe );

	//패턴 등록

//	int SetAnimatioInfo( const smMODELINFO *ModelInfo );
	//무기 장착
	int SetTool( DWORD dwItemCode , int hvPosi  );
	// Copies the right hand's aging/craft glow to the left copy of a dual weapon.
	void MirrorDualWeaponEffects();

	//패턴설정
	//2차 패턴 설정

	//PlayBuff에 동작을 저장
	int SavePlayBuff();

	//PlayBuff에 동작을 저장 / 몬스터 및 자동캐릭터용 프레임 저장 (서버용)
	int SavePlayBuff2();

	int Main();
	int Draw();
	int VirtualDraw();						//가상으로 그린다 ( 실제로는 그리지 않고 값만 세팅 )

	int ShootingMain();						//발사형 무기 메인함수
	
	int	ChargingSkill();					//스킬 차징
	int EventAttack( int Flag=0 );			//공격 이벤트

	int CheckShootingTest(smCHAR *lpChrTarget);		//발사형 무기 발사 테스트

	int CheckShootingTest_LastAttackTime( smCHAR *lpChar );	//공격받은 시간 검사하여 원거리 공격 탐지

	int	SetSmoking( int level );			//먼지 생성

	//######################################################################################
	//작 성 자 : 오 영 석	
	SIceFootInfo	m_IceFootInfo[ ICE_FOOT_COUNT_MAX ];

	void SetIceFoot( int TypeNum, DWORD dwPlayTime, int x, int z );
	int  DrawIceFoot(void);	
	//######################################################################################

	//그림자 그리기
	int DrawShadow(bool drawProjectedShadow = true);
	// 체력바 그리기
	int DrawStateBar( int x, int y );
	int DrawStateBar( int x, int y, int width );
	// 체력바 그리기
	int DrawStateBar2( int x, int y );
	// 차징 게이지 그리기
	int DrawChargingBar( int x, int y , int Charging , int ChargingMax );

	//무기 움직임에 잔상 남기기
	int DrawMotionBlurTool( smCHARTOOL *ChrTool );
	//움직임에 잔상 남기기
	int DrawMotionBlur();

	//캐릭터에 패턴을 설정
    enum class ModelLoadMode { Initial, Replacement };
    void SetModels(std::shared_ptr<const Priston::Assets::CharacterModel> body,
        std::shared_ptr<const Priston::Assets::CharacterModel> head = {},
        ModelLoadMode mode = ModelLoadMode::Replacement);
    void BindModelSockets();
    // interval: animation ticks (4800 a second) the shown sampling may lag the actor's frame by while its motion goes
    // on; the root follows the actor every call. Gameplay queries (GetNodeTransform) never read these poses.
    void EvaluateModels(const POINT3D &rotation, int interval = 0);
    // The facing Draw shows the actor at: the game's facing turned to the model's, side on in action mode.
    POINT3D ShownAngle() const;
    // A user's weapon and shield are in its hands (not on its back): unarmed setting, or out of town and not cheering.
    bool ToolsInHands() const;
    // The effects an actor emits once a tick, after its Main: Shield Strike's glow at the shield (it was emitted
    // once a drawn frame, so its 15 steps ran at the display's rate).
    void EmitTickEffects();
    // ActorAnimationInterval at the actor's squared distance to the actor camera (smCHAR_SetCameraPosi), on screen
    // when its hit rectangle grown four times each way meets the window.
    int ShownAnimationInterval(int distance) const;
    bool GetNodeTransform(smLib3d::Index node, int ticks, const POINT3D &rotation,
        smLib3d::Matrix &world);
    bool GetNodeTransform(smLib3d::Pose &pose, smLib3d::Index node, int ticks,
        const POINT3D &rotation, smLib3d::Matrix &world) const;
    bool GetNodeTransform(std::string_view name, int ticks, const POINT3D &rotation,
        smLib3d::Matrix &world);
	int SetLoadPattern( char *szName );

	//위치를 받아 예측데이타를 만들어 넣는다
	int MakePlayBuffFromPosi( int px, int py, int pz , int anX,int anY, int anZ , int act );
	//전송 받은 데이타로 PLAYBUFF에 예측 데이타를 만들어 넣는다
	int MakePlayBuffFromRecvData( smPLAYBUFF *StartBuff , smPLAYBUFF *EndBuff , int len );
	int AppendTransPlayData( smTRANS_PLAYDATA *lpTransPlayData );
	void ReleaseHeldPlayKey();

	//통신용 플레이 데이타를 지정한 버퍼에 작성 
	int MakeTransPlayData( char *lpTargetBuff , int SendTime , int pBuffStep=1 );

	//수신된 데이타의 장착 아이템에 이펙트 적용 
	int SetTransEffectItems(smEFFECT_ITEM *lpEffectItem);
	//수신된 데이타의 장착 무기에 속성 이펙트 적용 
	int SetTransEffectWeapon(smEFFECT_ITEM *lpEffectItem);

	//통신 오류 체크하여 보정
	int TransDelayCheck();
	//거리별 전송 시간차를 조절 한다
	int SetDistSendCnt( smCHAR *player );

	//모션 분류 코드로 모션을 바꾼다
	int SetMotionFromCode( DWORD MotionCode );

	//해당 모션의 갯수를 구한다
	int FindMotionCountFromCode( DWORD MotionCode );

	//상대 플레이어의 데이타 초기 설정
	int FormSetPlayerInfo();

	//수신 받은 상대 플레이어의 데이타 설정
	int SetTransPlayerInfo( smTRNAS_PLAYERINFO *lpTransPlayerInfo );

	//수신 받은 상대 플레이어의 데이타 설정
	int SetTransPlayerInfoQuick( smTRNAS_PLAYERINFO_QUICK *lpTransPlayerInfo );

	//받은 데미지 암화화 코드
	DWORD GetAttackTrans_XorCode();
	//받은데미지 수치 초기화
	int ResetAttackTrans();
	//받은데미지 수치 암호화 반전
	int XorAttackTrans();

	//공격 실행
	int PlayAttack( int EventFlag=0 );

	//데이타 입수 ( 그룹 처리용 )
	int RecvPlayData2( char *lpData );
	//데이타 입수
	int RecvPlayData( smTHREADSOCK *RecvData );
	//데이타 전송
	int SendPlayData( smCHAR *player );


	//캐릭터의 포괄적 정보를 소켓으로 상대방에 전송
	int SendCharInfo( smWINSOCK *lpsmsock );

	//자신의 데이타를 소켓을 통하여 다른 곳으로 전송 ( 서버에서 클라이언트로 전송용 )
	int SendPlayDataSock( smWINSOCK *lpsmsock , char *lpTransBuff , int ex, int ey, int ez );

	//특정 상대에게 공격을 가한다 ( 상대방의 소켓값 또는 캐릭터 포인터 [둘중 선택] )
	int SendTransAttack( smCHAR *lpChar , smWINSOCK *lpsmsock , int AttackCode , int Add_Damage=0 , int Resistance=0 );

	//공격 사정거리에 들어왔으면 공격 ( 좌표 와 사정거리 )
	int PlayAttackFromPosi( int ex, int ey, int ez, int Dist ,int attack=TRUE );

	//스킬시작
	int BeginSkill( int SkilCode , int Level , smCHAR *lpTarChar , int x, int y, int z );
	//스킬이벤트
	int EventSkill();
	//몬스터 스킬 시작
	int BeginSkill_Monster();
	//몬스터 스킬 이벤트
	int EventSkill_Monster();
	//몬스터 공격 시작
	int BeginAttack_Monster();
	//스킬동작종료
	int EndSkill();

};



/*
#define CHRMOTION_STAND		0
#define CHRMOTION_WALK		1
#define CHRMOTION_RUN		2
#define CHRMOTION_JUMP		3
#define CHRMOTION_ATTACK	4
*/
#define CHRMOTION_EXT		10

#define hvPOSI_RHAND	0x0001
#define hvPOSI_LHAND	0x0002


#define CHRMOTION_STATE_STAND		0x40
#define CHRMOTION_STATE_WALK		0x50
#define CHRMOTION_STATE_RUN			0x60
#define CHRMOTION_STATE_FALLDOWN	0x80

#define CHRMOTION_STATE_ATTACK		0x100
#define CHRMOTION_STATE_DAMAGE		0x110
#define CHRMOTION_STATE_DEAD		0x120
#define CHRMOTION_STATE_SOMETIME	0x130
#define CHRMOTION_STATE_EAT			0x140
#define CHRMOTION_STATE_SKILL		0x150

#define CHRMOTION_STATE_FALLSTAND	0x170
#define CHRMOTION_STATE_FALLDAMAGE	0x180

#define CHRMOTION_STATE_RESTART		0x200
#define CHRMOTION_STATE_WARP		0x210

#define CHRMOTION_STATE_YAHOO		0x220

//사운드 구분용 으로만 사용
#define CHRMOTION_STATE_HAMMER		0x300


//######################################################################################
//작 성 자 : 오 영 석
#define CHRMOTION_STATE_TALK_AR			0x400
#define CHRMOTION_STATE_TALK_E			0x410
#define CHRMOTION_STATE_TALK_OH			0x420
#define CHRMOTION_STATE_TALK_EYE		0x430
#define CHRMOTION_STATE_TALK_BLANK		0
#define CHRMOTION_STATE_TALK_SMILE		0x440
#define CHRMOTION_STATE_TALK_GRUMBLE	0x450
#define CHRMOTION_STATE_TALK_SORROW		0x460
#define CHRMOTION_STATE_TALK_STARTLED	0x470
#define CHRMOTION_STATE_TALK_NATURE		0x480
#define CHRMOTION_STATE_TALK_SPECIAL	0x490
//######################################################################################


// 캐릭터에 사용할 카메라 위치를 설정한다
int smCHAR_SetCameraPosi( int x,int y,int z, int angX,int angY,int angZ );

//크리티컬 섹션
extern CRITICAL_SECTION	cLoadSection;

//제거
//특정 오브젝트의 트리를 추적하여 애니메이션 시킴



int TestSetNewText( char *str ) ;

//모션부려 초기화
int InitMotionBlur();

//아이템 번호 찾기 코드로
int GetSinItemNumFromCode( DWORD CODE );


//패턴버퍼를 초기화
int InitPatterns();
//패턴버퍼를 말기화
int ClosePatterns();
//캐릭터에 패턴을 설정
int SetLoadPattern( smCHAR *smChar , char *szName , POINT3D *Posi , POINT3D *Angle );
//캐릭터에 패턴을 설정2
int SetLoadPattern( smCHAR *smChar , char *szName , char *szName2 , POINT3D *Posi , POINT3D *Angle );

int	AddLoaderPattern( smCHAR *lpChar , char *szName , char *szName2=0 );
//배경을 새 쓰레드에 통하여 로드 한다
int AddLoaderStage( Priston::World::Stage *lpStage , char *szName );
//특정 오브젝트의 트리를 추적하여 애니메이션 시킴

class scITEM {

public:
	DWORD	Head;

	int		DisplayFlag;		//화면 출력 여부

	int		Flag;
	int		pX,pY,pZ;

	char	szModelName[64];
	char	szName[64];

	int		StgArea;			// the server's StageArea[] index

	std::shared_ptr<const Priston::Assets::CharacterModel> Model;
	std::optional<smLib3d::Pose> Pose;

	int		PatLoading;

	int		ItemCode;

	DWORD	dwLastTransTime;		// 마지막으로 전송된 시간

	int		ServerCode;				//해당 캐릭터 서버 코드

	POINT3D	RendPoint;				//렌더링된 2D 좌표 ( x,y,z )


	POINT3D Posi;
	POINT3D Angle;


	scITEM();
	~scITEM();

	void Init();
	int Close();

	int SetPosi( int x, int y, int z );				//위치 설정
	int SetTransItem( TRANS_ITEM *lpTransItem );	//수신된 아이템 설정

	void SetModel(std::shared_ptr<const Priston::Assets::CharacterModel> model);
	int SetPosi( int x, int y, int z , int angX, int angY, int angZ );
	int Draw();					//아이템 그리기

};
//아이템을새 쓰레드에 통하여 로드 한다
int	AddLoaderItem( scITEM *lpItem , char *szName );
//고속 첵크용 코드 제작
DWORD GetSpeedSum( char *szName );



//공격 마크 보안 카운터 증가
int	Ptect_IncAttackCount( int Flag );
//공격 마크 보안 카운터 얻기
DWORD Ptect_GetAttackCount();

extern int	SkillChargingFlag;			//스킬 차징 플랙

extern TRANS_SKIL_ATTACKDATA	Trans_SplashCharList;		//팅겨서 맞는 공격 데이타 임시저장


extern int smCHAR_CameraX;
extern int smCHAR_CameraY;
extern int smCHAR_CameraZ;

//공성전 필드 좌표 정보
extern int CastleBattleZone_LineZ;
extern int CastleBattleZone_DoorLineZ;		//성문 입구
extern int CastleBattleZone_DoorLineX[2];	//성문 입구
extern int CastleBattleZone_BridgeZ;		//다리 입구
extern int CastleSoulFountain_Area[4];		//영혼의샘터

//캐슬 마스터 업데이트
int UpdateCastleMasterClan( DWORD dwMasterClan );
//플레이어 클랜 마스터 확인
int SetClanMaster_Player( DWORD dwMasterClan );


#endif