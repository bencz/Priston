#include "core/text/BoundedText.h"
#include <cstdio>
#include "core/jobs/JobSystem.h"
#include <memory>
#include <atomic>
#include "game/world/Stage.h"
#include "assets/models/PatternCache.h"
#include "render/scene/RenderMesh.h"
#include "core/diagnostics/GameLog.h"
#include "presentation/environment/StageLighting.h"
#include "presentation/environment/PhotometricExposure.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <climits>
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
#include "presentation/actors/ActorRenderSupport.h"
#include "assets/models/FieldModels.h"
#include "app/playmain.h"
#include "Sound/Dxwav.h"
#include "app/config/fileread.h"

#include "presentation/effects/particle.h"
#include "network/dispatch/netplay.h"

#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"

#include "game/world/field.h"
#include "presentation/audio/effectsnd.h"

#include "persistence/characters/record.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "game/combat/damage.h"

#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"

#include "Language/language.h"

#include "game/combat/damage.h"
#include "network/transport/AreaServer.h"

#include "Server/onserver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

extern int WinSizeX;
extern int WinSizeY;
extern HWND hwnd;
extern int MouseButton[3];

//필드맵 로딩
int LoadFieldMap( int PosNum , sFIELD *lpField , Priston::World::Stage *lpStage );


//무대 세트 클래스다!
Priston::World::Stage		*smStage = 0;
Priston::World::Stage		*smGameStage[2] = { 0,0 };
sFIELD			*StageField[2] = { 0,0 };


rsRECORD_DBASE	rsRecorder;					//서버에 게임데이타 기록장치

char szGameStageName[2][64];
DWORD			dwPlayTime=0;					//현재의 윈도우 시간 ( 플레이 용 )
DWORD			dwMemError=8080;				//메모리 에러 확인 코드

int	smStageCount = 0;
int SkipNextField = 0;				//다음 필드로 넘어감

int	NightDayTime=0;					//밤낮 구분

int invPlayerArmor = 0;

DWORD	dwBattleTime =0;				//최근 전투 시간
DWORD	dwBattleQuitTime =0;			//전투중 종료 하려 할때
DWORD	dwCloseBoxTime = 0;				//작업창 종료 메세지

int		RestartPlayCount = 0;					//재시작 무적 시작 카운트

DWORD SkillFalconPoint;					//팔콘 스킬 포인트 저장용

int InvArmorFileCode[] =
{ 0 ,9,1, 5 };

int	DarkLevel = 0;					//어둠 값
int	BackColor_R = 0;				//배경색 R
int	BackColor_G = 0;				//배경색 G
int	BackColor_B = 0;				//배경색 B

int	BackColor_mR = 0;				//배경색 변경값 R
int	BackColor_mG = 0;				//배경색 변경값 G
int	BackColor_mB = 0;				//배경색 변경값 B

int	DarkLevel_Fix = 0;				//어둠 값 고정

int	DarkLightRange = 180*fONE;		//어두울때 조명 범위

DWORD	dwGameWorldTime = 0;			//게임의 월드시간
DWORD	dwGameHour = 12;					//게임의 시
DWORD	dwGameMin  = 0;					//게임의 분
DWORD	dwGameTimeOffset = 0;
namespace
{
	DWORD gameClockMinuteTick = 0;
}

void UpdateGameClockFromWorldTime()
{
	const auto timeOfDay = Priston::Game::World::TimeOfDayMinutes(
		dwGameWorldTime, static_cast<std::int32_t>(dwGameTimeOffset));
	dwGameHour = timeOfDay / 60;
	dwGameMin = timeOfDay % 60;
	gameClockMinuteTick = GetCurrentTime();
}

DWORD GetGameTimeOfDayMinutes()
{
	return Priston::Game::World::TimeOfDayMinutes(
		dwGameWorldTime, static_cast<std::int32_t>(dwGameTimeOffset));
}

unsigned int StageCollisionGeneration = 0;

bool FieldTakesWeather( int stageField )
{
	return stageField>=0 && StageField[stageField] && StageField[stageField]->State!=FIELD_STATE_DUNGEON &&
		StageField[stageField]->FieldCode!=rsSOD_FIELD && StageField[stageField]->State!=FIELD_STATE_ICE;
}

float GetInterpolatedGameTimeOfDayMinutes()
{
	return Priston::Game::World::InterpolateTimeOfDay(dwGameWorldTime,
		static_cast<std::int32_t>(dwGameTimeOffset),
		gameClockMinuteTick ? GetCurrentTime() - gameClockMinuteTick : 0);
}

int DarkLight = 0;

//날씨 관련
int WeatherMode = 0;
int Thunder = 0;

//PK모드
int	PkMode = 0;

int DispApp_SkillPoint = 0;			//설정된 시간적용 스킬 포인트

int rcnt2;

int modelX = 255;
int modelZ = 512;
int wflag = 0;
int wrad = 0;

DWORD	UseEtherCoreCode = 0;			//에티르 코어 사용

int	RecordFailCount =0;				//저장 실피 카운터

//공격 받았을때 회피 카운터
int	Record_BlockCount = 0;
int	Record_DefenceCount = 0;
int Record_RecvDamageCount = 0;
int Record_TotalRecvDamageCount = 0;


//오토 마우스 감지용
DWORD	AutoMouse_LastCheckTime = 0;
DWORD	AutoMouse_StartCheckTime = 0;
int		AutoMouse_WM_Count = 0;
int 	AutoMouse_Distance = 0;
int		AutoMouse_Attack_Count = 0;

//화살

//화살
std::shared_ptr<const Priston::Assets::CharacterModel> PatArrow;
//방패 이펙트
std::shared_ptr<const Priston::Assets::CharacterModel> PatEffectShield;
//스파크쉴드 이펙트
std::shared_ptr<const Priston::Assets::CharacterModel> PatSparkShield;
//디바인인할레이션
std::shared_ptr<const Priston::Assets::CharacterModel> PatDivineShield;
//가들리 쉴드
std::shared_ptr<const Priston::Assets::CharacterModel> PatGodlyShield;
//블레스캐슬 왕관
std::shared_ptr<const Priston::Assets::CharacterModel> PatCrown;

//그림자
std::shared_ptr<const Priston::Render::ActorFrameMesh> PatShadow[SHADOW_PAT_MAX];

//######################################################################################
//작 성 자 : 오 영 석
std::shared_ptr<const Priston::Render::ActorFrameMesh> PatIceFoot[ICE_FOOT_PAT_MAX];
//######################################################################################

int	Moving_DblClick = 0;		//마우스 이동 첵크 더블 클릭
POINT3D	MousePos_DblClick;

POINT3D	TracePos_DblClick;
int TraceMode_DblClick = 0;

int	ActionGameMode = 0;	//액션게임 모드


//smCHAR	chrPlayer;
smCHAR		*lpCurPlayer = 0;

DWORD	dwRotPlayDelayTime = 0;			//주인공 포인터 변경 딜레이

/*
//회전 플레이어 포인터 선택
smCHAR *SelectRotPlayer( smCHAR *lpCurrentChar );
//회전 플레이어 포인터 종료
int	CloseRotPlayer();
//회전 플레이어 포인터 초기화
smCHAR *InitRotPlayer();

lpCurPlayer = InitRotPlayer();

*/


scITEM	scItems[ DISP_ITEM_MAX ];			//ITEM

smCHAR	chrOtherPlayer[OTHER_PLAYER_MAX];
// Loops over the other actors visit their occupied slots (OtherActorSlots.Next).
static_assert(OTHER_PLAYER_MAX <= Priston::Actors::ActorSlots::kCapacity, "the occupancy bitmap must cover every slot");
Priston::Actors::ActorSlots OtherActorSlots(&chrOtherPlayer[0].Flag, sizeof(smCHAR), OTHER_PLAYER_MAX);

smCHAR_INFO	smCharInfo_Back;			//NPC 설치시 기본 데이타 임시 저장


int	MatEachBox;				//얼굴 확대 테두리 그림 메트리얼
int	MatEachMenuBox;			//메뉴 버튼 테두리
int MatEnergyBox[2];		//에너지 메트리얼
int MatLight[4];				//조명 빛 이미지 메트리얼 //glow.bmp

int	MatEachTradeButton[2];	//메뉴 아이템 교환 버튼 
int MatMonBroodImage[8];	//몬스터 종족 이미지

//동료 회복 예약값
smTRANS_COMMAND	sPartyPosion;
DWORD			dwPartyPosionTime;

UiImageHandle	partyTradeButtonImages[4][2];			//메뉴및 트레이드 버튼
UiImageHandle	partyTradeTooltipImages[4];			//메뉴및 트레이드 툴팁


//불꽃 애니메이션
char *szFlame[8] = {
	"image\\flame1.bmp",
	"image\\flame2.bmp",
	"image\\flame3.bmp",
	"image\\flame4.bmp",
	"image\\flame5.bmp",
	"image\\flame6.bmp",
	"image\\flame7.bmp",
	"image\\flame8.bmp"
};

char *szShine[] = {
	"image\\shine0.bmp",
	"image\\shine2.bmp",
	"image\\shine4.bmp",
	"image\\shine6.bmp",
	"image\\shine8.bmp",
	""
};

char *szBlood1[] = {
	"image\\blood\\b1_001.tga",
	"image\\blood\\b1_002.tga",
	"image\\blood\\b1_003.tga",
	"image\\blood\\b1_004.tga"
};

char *szBlood2[] = {
	"image\\blood\\b2_001.tga",
	"image\\blood\\b2_002.tga",
	"image\\blood\\b2_003.tga",
	"image\\blood\\b2_004.tga"
};


char *szShadowImageFile = "image\\bshadow.bmp";
//char *szShadowImageFile = "image\\shadow.tga";

//######################################################################################
//작 성 자 : 오 영 석
char *g_IceFootImageFileBuff[ ICE_FOOT_PAT_MAX ] =
{
	"image\\mk-r.tga",
	"image\\mk-l.tga",
};
//######################################################################################



//배경 로더 초기화
void InitStageLoader()
{
	szGameStageName[0][0] = 0;
	szGameStageName[1][0] = 0;
	smGameStage[0]=0;
	smGameStage[1]=0;
}

//배경을 읽어 온다
namespace
{
// Makes a loaded stage one of the two field stages: the second slot beside lpSecondField when that holds the first,
// else the first. A stage whose reference field no longer holds a slot (a neighbour built while the player moved on)
// is released.
Priston::World::Stage *PublishStage( sFIELD *lpField , sFIELD *lpSecondField , Priston::World::Stage *lpstg )
{
	bool published = false;
	Utils_Log( LOG_GAME, "Stage loaded: %s", lpField->szName );
	Utils_LogTimeline( "stage loaded" );

	++StageCollisionGeneration;
	if ( lpSecondField && lpSecondField==StageField[0] )
	{
		published = true;
		if ( smGameStage[1] ) 
			delete smGameStage[1];
		smGameStage[1] = lpstg;
		StageField[1] = lpField;
		LoadFieldMap( 1, lpField , lpstg );				//필드맵 로딩
	}
	else
	{
		if ( !lpSecondField || lpSecondField==StageField[1] )
		{
			published = true;
			if ( smGameStage[0] ) 
				delete smGameStage[0];
			smGameStage[0] = lpstg;
			StageField[0] = lpField;
			LoadFieldMap( 0, lpField , lpstg );			//필드맵 로딩
		}
	}


	if ( StageField[0] ) 
		Priston::Text::Copy( szGameStageName[0] , StageField[0]->szName );

	if ( StageField[1] ) 
		Priston::Text::Copy( szGameStageName[1] , StageField[1]->szName );


	DWORD	dwTime = GetCurrentTime();

	if ( dwLastRecvGameServerTime && dwLastRecvGameServerTime<dwTime ) 
		dwLastRecvGameServerTime=dwTime;
	if ( dwLastRecvGameServerTime2 && dwLastRecvGameServerTime2<dwTime ) 
		dwLastRecvGameServerTime2 = dwTime;
	if ( dwLastRecvGameServerTime3 && dwLastRecvGameServerTime3<dwTime ) 
		dwLastRecvGameServerTime3 = dwTime;
	if ( dwLastRecvGameServerTime4 && dwLastRecvGameServerTime4<dwTime ) 
		dwLastRecvGameServerTime4 = dwTime;

	if ( AreaServerMode )
	{
		//지연 서버 데드락확인 시간 보정
		if ( lpWSockServer_Area[0] ) lpWSockServer_Area[0]->dwDeadLockTime = dwTime;
		if ( lpWSockServer_Area[1] ) lpWSockServer_Area[1]->dwDeadLockTime = dwTime;
	}

	if ( !published )
	{
		delete lpstg;
		return nullptr;
	}
	return lpstg;
}

// A neighbouring field's stage built on a job: its geometry and collision (LoadStage), then its props.
struct PendingStage
{
	sFIELD *field = nullptr;
	sFIELD *second = nullptr;
	std::unique_ptr<Priston::World::Stage> stage;
	Priston::Jobs::JobHandle job;
	std::shared_ptr<std::atomic<bool>> built;
	bool texturesRead = false;
};
PendingStage pendingStage;

void BuildStage( Priston::World::Stage &stage , sFIELD *lpField , const smLib3d::AseStageLighting &lighting ,
	std::atomic<bool> &built )
{
	if ( !Priston::World::LoadStage( stage , lpField->szName , lighting ) || !stage.Ready() )
		return;
	char szBuff[128];
	for( int cnt=0;cnt<lpField->StgObjCount;cnt++ )
	{
		const int Bip = lpField->GetStageObjectName( cnt , szBuff );
		if ( szBuff[0] ) {
			if ( Bip )
				Priston::World::LoadStageObject( stage.Objects(), szBuff , szBuff );
			else
				Priston::World::LoadStageObject( stage.Objects(), szBuff );
		}
	}
	built = true;
}

void DiscardPendingStage()
{
	if ( pendingStage.stage )
		Priston::Jobs::JobSystem::Instance().Wait( pendingStage.job );
	pendingStage = {};
}

// The pending stage of lpField, finished now (its job waited for, its textures made resident).
Priston::World::Stage *FinishPendingStageOf( sFIELD *lpField )
{
	return pendingStage.stage && pendingStage.field==lpField ? MainPendingStage( true ) : nullptr;
}
}

Priston::World::Stage *LoadStageFromField( sFIELD *lpField , sFIELD *lpSecondField )
{
	Priston::World::Stage *lpstg;
	char *szStageFile;
	int cnt;
	int	Bip;
	char	szBuff[128];

	szStageFile = lpField->szName;

	if ( lpField==StageField[0] ) 
		return smGameStage[0];
	if ( lpField==StageField[1] ) 
		return smGameStage[1];

	if ( Priston::World::Stage *pending = FinishPendingStageOf( lpField ) )
		return pending;

	Utils_LogTimeline( "stage load start" );
	lpstg = new Priston::World::Stage;

	// 라이트 벡터
	//배경을 새 쓰레드에 통하여 로드 한다
	AddLoaderStage( lpstg , szStageFile );

	if ( !lpstg->Ready() )
	{
		//알수 없는 에러
		//클라이언트 로그 파일 기록
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Stage Loading Error ( %s )",szStageFile );
		Record_ClinetLogFile( szBuff );
		delete lpstg;
		return NULL;
	}
	// The monsters and NPCs this field showed before load on background jobs.
	Priston::Assets::PreloadFieldModels( lpField->szName );

	//보조 오브젝트 추가
	for( cnt=0;cnt<lpField->StgObjCount;cnt++ )
	{
		Bip = lpField->GetStageObjectName( cnt , szBuff );
		if ( szBuff[0] ) {
			if ( Bip )
				Priston::World::LoadStageObject(lpstg->Objects(), szBuff , szBuff );
			else
				Priston::World::LoadStageObject(lpstg->Objects(), szBuff );
		}
	}

	if (lpField->StgObjCount && renderDevice.IsDevice())
	{
		ReadTextures();
		renderDevice.PreloadStage(*lpstg);
	}
	return PublishStage( lpField , lpSecondField , lpstg );
}

void RequestStageFromField( sFIELD *lpField , sFIELD *lpSecondField )
{
	if ( !lpField || lpField==StageField[0] || lpField==StageField[1] )
		return;
	if ( pendingStage.stage )
	{
		if ( pendingStage.field==lpField )
			return;
		DiscardPendingStage();
	}
	pendingStage.field = lpField;
	pendingStage.second = lpSecondField;
	pendingStage.stage = std::make_unique<Priston::World::Stage>();
	pendingStage.built = std::make_shared<std::atomic<bool>>( false );
	const smLib3d::AseStageLighting lighting{{smConfig.MapLightVector.x, smConfig.MapLightVector.y, smConfig.MapLightVector.z},
		smConfig.MapBright, smConfig.MapContrast};
	Priston::World::Stage *stage = pendingStage.stage.get();
	auto built = pendingStage.built;
	Utils_LogTimeline( "neighbour stage load start" );
	pendingStage.job = Priston::Jobs::JobSystem::Instance().Submit( [stage, lpField, lighting, built] {
		BuildStage( *stage , lpField , lighting , *built );
	}, Priston::Jobs::Priority::Normal );
}

Priston::World::Stage *MainPendingStage( bool wait )
{
	if ( !pendingStage.stage )
		return nullptr;
	if ( wait )
		Priston::Jobs::JobSystem::Instance().Wait( pendingStage.job );
	else if ( !pendingStage.job.Done() )
		return nullptr;
	if ( !*pendingStage.built )
	{
		char szBuff[128];
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Stage Loading Error ( %s )", pendingStage.field->szName );
		Record_ClinetLogFile( szBuff );
		pendingStage = {};
		return nullptr;
	}
	if ( renderDevice.IsDevice() )
	{
		if ( !pendingStage.texturesRead )
		{
			ReadTextures();
			pendingStage.texturesRead = true;
		}
		if ( !renderDevice.PreloadStage( *pendingStage.stage , wait ) && !wait )
			return nullptr;
	}
	sFIELD *lpField = pendingStage.field;
	sFIELD *lpSecondField = pendingStage.second;
	Priston::World::Stage *lpstg = pendingStage.stage.release();
	pendingStage = {};
	Priston::Assets::PreloadFieldModels( lpField->szName );
	return PublishStage( lpField , lpSecondField , lpstg );
}

Priston::World::Stage *LoadStageFromField2( sFIELD *lpField , sFIELD *lpSecondField )
{
	Priston::World::Stage *lpstg;
	char *szStageFile;
	int cnt;
	int Bip;
	char szBuff[128];


	szStageFile = lpField->szName;

	if ( lpField==StageField[0] ) return smGameStage[0];
	if ( lpField==StageField[1] ) return smGameStage[1];

	lpstg = new Priston::World::Stage;

	// 라이트 벡터
	//배경을 로드 한다

	//배경을 새 쓰레드에 통하여 로드 한다
	AddLoaderStage( lpstg , szStageFile );

	if ( !lpstg->Ready() ) {
		//알수 없는 에러
		//클라이언트 로그 파일 기록
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Stage Loading Error ( %s )",szStageFile );
		Record_ClinetLogFile( szBuff );
		delete lpstg;
		return NULL;
	}

	//보조 오브젝트 추가
	for( cnt=0;cnt<lpField->StgObjCount;cnt++ ) {
		Bip = lpField->GetStageObjectName( cnt , szBuff );
		if ( szBuff[0] ) {
			if ( Bip )
				Priston::World::LoadStageObject(lpstg->Objects(), szBuff , szBuff );
			else
				Priston::World::LoadStageObject(lpstg->Objects(), szBuff );
		}
	}

	if (lpField->StgObjCount && renderDevice.IsDevice()) {
		ReadTextures();
		renderDevice.PreloadStage(*lpstg);
	}



	++StageCollisionGeneration;
	if ( lpSecondField && lpSecondField==StageField[0] ) {
		if ( smGameStage[1] ) delete smGameStage[1];
		smGameStage[1] = lpstg;
		StageField[1] = lpField;
		//필드맵 로딩
		LoadFieldMap( 1, lpField , lpstg );
	}
	else {
		if ( !lpSecondField || lpSecondField==StageField[1] ) {
			if ( smGameStage[0] ) delete smGameStage[0];
			smGameStage[0] = lpstg;
			StageField[0] = lpField;
			//필드맵 로딩
			LoadFieldMap( 0, lpField , lpstg );
		}
	}

	if ( StageField[0] ) Priston::Text::Copy( szGameStageName[0] , StageField[0]->szName );
	if ( StageField[1] ) Priston::Text::Copy( szGameStageName[1] , StageField[1]->szName );

	DWORD	dwTime = GetCurrentTime();
	if ( dwLastRecvGameServerTime && dwLastRecvGameServerTime<dwTime ) dwLastRecvGameServerTime=dwTime;
	if ( dwLastRecvGameServerTime2 && dwLastRecvGameServerTime2<dwTime ) dwLastRecvGameServerTime2 = dwTime;
	if ( dwLastRecvGameServerTime3 && dwLastRecvGameServerTime3<dwTime ) dwLastRecvGameServerTime3 = dwTime;
	if ( dwLastRecvGameServerTime4 && dwLastRecvGameServerTime4<dwTime ) dwLastRecvGameServerTime4 = dwTime;

	if ( AreaServerMode ) {
		//지연 서버 데드락확인 시간 보정
		if ( lpWSockServer_Area[0] ) lpWSockServer_Area[0]->dwDeadLockTime = dwTime;
		if ( lpWSockServer_Area[1] ) lpWSockServer_Area[1]->dwDeadLockTime = dwTime;
	}

	return lpstg;
}

//배경을 읽어 온다
Priston::World::Stage *LoadStage( char *szStageFile )
{
	Priston::World::Stage *lpstg;

	if ( lstrcmpi( szGameStageName[0] , szStageFile )==0 ) return smGameStage[0];
	if ( lstrcmpi( szGameStageName[1] , szStageFile )==0 ) return smGameStage[1];

	lpstg = new Priston::World::Stage;

	// 라이트 벡터
	//배경을 새 쓰레드에 통하여 로드 한다
	AddLoaderStage( lpstg , szStageFile );

	smStageCount = (smStageCount+1)&1;

	if ( smGameStage[smStageCount] ) delete smGameStage[smStageCount];

	smGameStage[smStageCount] = lpstg;
	//ReadTextures();
	return lpstg;
}

//배경을 읽어 온다
Priston::World::Stage *LoadStage2( char *szStageFile )
{
	Priston::World::Stage *lpstg;

	if ( lstrcmpi( szGameStageName[0] , szStageFile )==0 ) return smGameStage[0];
	if ( lstrcmpi( szGameStageName[1] , szStageFile )==0 ) return smGameStage[1];

	lpstg = new Priston::World::Stage;

	// 라이트 벡터
	//배경을 새 쓰레드에 통하여 로드 한다
	Priston::World::LoadStage(*lpstg, szStageFile, smLib3d::AseStageLighting{{smConfig.MapLightVector.x, smConfig.MapLightVector.y, smConfig.MapLightVector.z}, smConfig.MapBright, smConfig.MapContrast});

	smStageCount = (smStageCount+1)&1;

	if ( smGameStage[smStageCount] ) delete smGameStage[smStageCount];

	smGameStage[smStageCount] = lpstg;
	//ReadTextures();
	return lpstg;
}


int PlayCounter = 0;

char PlayerName[64] = { 0,0,0,0 };


void InitStage()
{
//	int cnt;

	szGameStageName[0][0] = 0;
	szGameStageName[1][0] = 0;


	//필드 맵 초기화
	InitFieldMap();

	//필드 초기화
	InitField();

	if ( GameStartField<0 )
	{
		//필드 시작
		StartField();
	}
	else 
	{
		//저장된 곳부터 필드 시작

		 //CharacterPosX
		 //CharacterPosZ

		//WarpField( GameStartField , (int *)&smConfig.Posi_Player.x, (int *)&smConfig.Posi_Player.y );

		 if ( CharacterPosX==PrisonX && CharacterPosZ==PrisonZ ) 
		 {
			 //감옥살이
			WarpPrisonField( (int *)&smConfig.Posi_Player.x, (int *)&smConfig.Posi_Player.y );
		 }
		 else 
		 {
			WarpFieldNearPos( GameStartField , CharacterPosX, CharacterPosZ, (int *)&smConfig.Posi_Player.x, (int *)&smConfig.Posi_Player.y );
		}
	}


	Priston::Render::projectedGeometry.Color_R  = 0;
	Priston::Render::projectedGeometry.Color_G  = 0;
	Priston::Render::projectedGeometry.Color_B  = 0;
	Priston::Render::projectedGeometry.Color_A  = 0;


	//필드맵 로딩
	LoadFieldMap( 0, StageField[0] , smGameStage[0] );

/*
	for( cnt=0;cnt<smConfig.StageObjCnt;cnt++) {
		Priston::World::LoadStageObject(smStage->Objects(), smConfig.szFile_StageObject[cnt] );
	}
*/
}

void CloseStage()
{
	DiscardPendingStage();

	//if( smStage ) delete smStage;

	if ( smGameStage[1] ) delete smGameStage[1];
	if ( smGameStage[0] ) delete smGameStage[0];

}


void InitStageLightMaterials()
{
	// Both layers use the existing smooth radial texture, not the photographic
	// star/ring flare. Preserve diffuse RGB: SelfIllum forces it to white.
	for(int layer = 0; layer < 2; ++layer)
	{
		MatLight[layer] = CreateTextureMaterial("image\\glow02.bmp", 0, TRUE, FALSE, FALSE, SMMAT_BLEND_ADDCOLOR);
		if(MatLight[layer] >= 0)
			smMaterial[MatLight[layer]].SelfIllum = FALSE;
	}
}

struct DrawLightEntry
{
	const smLib3d::Light *light;
	POINT3D position;
	int screenX;
	int screenY;
	float depth;
};

constexpr int kMaxLensFlares = 64;
DrawLightEntry DrawLight[kMaxLensFlares];
int DrawLightCnt;

int DrawLightImage(Priston::World::Stage *stage, int cameraX, int cameraY, int cameraZ)
{
	if(!stage || !stage->Model())
		return FALSE;

	POINT screenPosition = {};
	RECT projectedRectangle = {};
	for(const auto &light : stage->Model()->Data().lights)
	{
        const auto world = light.position + stage->Model()->Data().origin;
        const POINT3D position{Priston::WorldToFixed(world.x), Priston::WorldToFixed(world.y), Priston::WorldToFixed(world.z)};
		if((light.flags & smLIGHT_TYPE_LENS) == 0 ||
			((light.flags & smLIGHT_TYPE_NIGHT) != 0 && Priston::Presentation::NightLampIntensity(DarkLevel, ShownRain()) <= 0.0f))
			continue;

		const int dx = (cameraX - position.x) >> FLOATNS;
		const int dy = (cameraY - position.y) >> FLOATNS;
		const int dz = (cameraZ - position.z) >> FLOATNS;
		const int distanceSquared = dx*dx + dy*dy + dz*dz;
		if(distanceSquared >= DIST_TRANSLEVEL_LOW || abs(dx) >= 64*38 ||
			abs(dz) >= 64*38 || DrawLightCnt >= kMaxLensFlares)
			continue;

		int cameraDepth = Priston::Render::projectedGeometry.GetRect2D(position.x, position.y, position.z,
			0, 0, &projectedRectangle, &screenPosition);
		if(cameraDepth <= 0 || screenPosition.x <= 0 || screenPosition.x >= WinSizeX ||
			screenPosition.y <= 0 || screenPosition.y >= WinSizeY)
			continue;

		// Probe in front of the fixture so its housing cannot classify its own lens
		// as hidden. Actual scene geometry farther toward the camera still occludes it.
		// Bias the visibility depth only. Do not discard nearby sources when
		// the proxy crosses the near plane; the sprite keeps its real depth.
		cameraDepth = std::max(cameraDepth - 64 * fONE, 16 * fONE);
		smRENDVERTEX projected = {};
		projected.tz = cameraDepth;
		DxProjectionWork(&projected);

		DrawLightEntry &draw = DrawLight[DrawLightCnt++];
		draw.light = &light;
		draw.position = position;
		draw.screenX = screenPosition.x;
		draw.screenY = screenPosition.y;
		draw.depth = projected.zb;
	}

	return TRUE;
}

int DrawLightImage()
{
	float visibility[kMaxLensFlares] = {};
	for(int index = 0; index < DrawLightCnt; ++index)
	{
		const DrawLightEntry &draw = DrawLight[index];
		visibility[index] = renderDevice.TestDepthVisibility(
			reinterpret_cast<std::uintptr_t>(draw.light),
			static_cast<float>(draw.screenX), static_cast<float>(draw.screenY),
			draw.depth);
	}

	Priston::Render::projectedGeometry.SetMaterialGroup(smMaterialGroup);
	Priston::Render::projectedGeometry.Init();
	const auto addFlare = [](const DrawLightEntry &draw, int material, int size, float opacity)
	{
		const int intensity = static_cast<int>(std::lround(opacity*255.0f));
		if(intensity <= 0 || material < 0)
			return;
		smFACE2D face = {};
		face.TexRect.left = 0;
		face.TexRect.right = 1;
		face.TexRect.top = 0;
		face.TexRect.bottom = 1;
		face.width = size*fONE;
		face.height = face.width;
		// ADDCOLOR scales by source RGB, so fade all channels as well as alpha.
		face.Transparency = intensity;
		// Preserve the emitter's authored chromaticity in additive energy, not
		// a white photographic flash. Do not change the actual point light.
		const auto tint = Priston::Presentation::LampGlowTint(static_cast<int>(std::lround(draw.light->color.x * 255)), static_cast<int>(std::lround(draw.light->color.y * 255)), static_cast<int>(std::lround(draw.light->color.z * 255)));
		face.r = static_cast<int>(std::lround(intensity * tint[0]));
		face.g = static_cast<int>(std::lround(intensity * tint[1]));
		face.b = static_cast<int>(std::lround(intensity * tint[2]));
		face.x = draw.position.x;
		face.y = draw.position.y;
		face.z = draw.position.z;
		face.MatNum = material;
		Priston::Render::projectedGeometry.AddFace2D(&face, Priston::Render::ProjectedGeometry::BillboardDepth::Source);
	};
	for(int index = 0; index < DrawLightCnt; ++index)
	{
		const DrawLightEntry &draw = DrawLight[index];
		const float visible = std::clamp(visibility[index], 0.0f, 1.0f);
		const float lampIntensity = (draw.light->flags & smLIGHT_TYPE_NIGHT) ?
			Priston::Presentation::NightLampIntensity(DarkLevel, ShownRain()) : 1.0f;
		const auto glow = Priston::Presentation::ResolveLampGlow(visible, lampIntensity);
		// A compact core and restrained halo share the source's visibility. Do not
		// replace an occluded source with a bright sprite drawn through the wall.
		addFlare(draw, MatLight[0], Priston::Presentation::kLampHaloSize, glow.haloAmplitude);
		addFlare(draw, MatLight[1], Priston::Presentation::kLampCoreSize, glow.coreAmplitude);
	}

	if(Priston::Render::projectedGeometry.nRendFace > 0)
	{
		Priston::Render::projectedGeometry.SetClipStates(SMCLIP_LEFT|SMCLIP_RIGHT|SMCLIP_TOP|SMCLIP_BOTTOM);
		Priston::Render::projectedGeometry.ClipRendFace();
		// GeomVertex2D(FALSE) still applies dynamic/object/global surface lighting.
		// Emission keeps the clipped face's own RGB and visibility, with no relighting.
		for(int index = 0; index < Priston::Render::projectedGeometry.nRendVertex; ++index)
		{
			auto &vertex = Priston::Render::projectedGeometry.VertexAt(index);
			DxProjectionWork(&vertex);
			Priston::Render::projectedGeometry.SetRendColor(&vertex);
			// Source visibility controls the complete lens, not each quad triangle.
			vertex.zb = 0.001f;
		}
		struct LampDepthScope
		{
			int automatic = Priston::Render::projectedGeometry.ZWriteAuto;
			bool write = renderDevice.DepthWriteEnabled();
			LampDepthScope()
			{
				Priston::Render::projectedGeometry.ZWriteAuto = FALSE;
				renderDevice.SetDepthWriteEnabled(false);
			}
			~LampDepthScope()
			{
				Priston::Render::projectedGeometry.ZWriteAuto = automatic;
				renderDevice.SetDepthWriteEnabled(write);
			}
		} depthScope;
		Priston::Render::projectedGeometry.RenderD3D();
	}

	return TRUE;
}

int SetStageDynLight(Priston::World::Stage *lpStage , int x, int y, int z)
{

	int dx,dy,dz,dist;
	int type;


	if (!lpStage || !lpStage->Model()) return FALSE;
    for (const auto &light : lpStage->Model()->Data().lights) {
        const auto world = light.position + lpStage->Model()->Data().origin;
        const POINT3D position{Priston::WorldToFixed(world.x), Priston::WorldToFixed(world.y), Priston::WorldToFixed(world.z)};
        // Photometric lamps: candela to byte light times squared world units at
        // this frame's exposure; their brightness needs no darkness scaling.
        const bool photometric = (light.flags & smLIGHT_TYPE_PHOTOMETRIC) != 0;
        const double scale = photometric ?
            Priston::Presentation::PhotometricLampScale(Priston::Presentation::CurrentSceneExposure()) : 255.0;
        const auto channel = [scale](double value) {
            return static_cast<int>(std::lround(std::clamp(value * scale, -2.0e9, 2.0e9)));
        };
        const int red = channel(light.color.x);
        const int green = channel(light.color.y);
        const int blue = channel(light.color.z);
        const int range = Priston::WorldToFixed(light.range * 256);
        const int sourceRadius = Priston::WorldToFixed(light.radius);

		dx = (x-position.x)>>FLOATNS;
		dy = (y-position.y)>>FLOATNS;
		dz = (z-position.z)>>FLOATNS;
		dist = dx*dx+dy*dy+dz*dz;

		//smLight->Type |= smLIGHT_TYPE_DYNAMIC;
		//smLight->Type |= smLIGHT_TYPE_NIGHT;

		type = light.flags;

		if ( dist<0x300000 && (type&smLIGHT_TYPE_DYNAMIC) && abs(dx)<0x2000 && abs(dz)<0x2000 ) {
			if ( (light.flags&smLIGHT_TYPE_NIGHT) ) {

				//######################################################################################
				//작 성 자 : 오 영 석
				Priston::Render::projectedGeometry.AddDynamicLight( light.flags,
										  position.x,position.y,position.z,
										  Priston::Presentation::NightLampChannel(red, DarkLevel, ShownRain()),
						Priston::Presentation::NightLampChannel(green, DarkLevel, ShownRain()),
						Priston::Presentation::NightLampChannel(blue, DarkLevel, ShownRain()),
										  0, range, sourceRadius );
				//######################################################################################
			}
			else if ( photometric ) {
				Priston::Render::projectedGeometry.AddDynamicLight( light.flags,
										  position.x,position.y,position.z,
										  red, green, blue, 0, range, sourceRadius );
			}
			else {
				if ( DarkLevel>0 ) {
					//######################################################################################
					//작 성 자 : 오 영 석
					Priston::Render::projectedGeometry.AddDynamicLight( light.flags,
											  position.x,position.y,position.z,
											  //r,g,b,
											  (red*DarkLevel)>>8,
											  (green*DarkLevel)>>8,
											  (blue*DarkLevel)>>8,
											  0 , range, sourceRadius );
					//######################################################################################
				}
			}
		}
	}

	return TRUE;

}




int doop = 0;



int DisplayStage(int x , int y, int z, int angX, int angY, int angZ )
{
/*
	if ( doop<100 ) {
		smStage->DrawStage( x, y, z, angX, angY, angZ );
		doop++;
		return TRUE;
	}
//smRender.RenderD3D();
//	smRender.GeomVertex2D();
	return smRender.RenderD3D();
*/



// 카메라 추적 메트릭스 만들기 ( sx,sy,sz -카메라  tx,ty,tz - 추적점 )
//int MakeTraceMatrix ( eCAMERA_TRACE *lpeTrace , int sx, int sy, int sz, int tx, int ty, int tz )
/*
	eCAMERA_TRACE	eTrace;

	MakeTraceMatrix( &eTrace , x,y,z, lpCurPlayer->pX , lpCurPlayer->pY , lpCurPlayer->pZ );

	if ( smGameStage[0] ) smGameStage[0]->DrawStage( x, y, z, eTrace.AngX, eTrace.AngY, angZ ,&eTrace.eRotMatrix );
	if ( smGameStage[1] ) smGameStage[1]->DrawStage( x, y, z, eTrace.AngX, eTrace.AngY, angZ ,&eTrace.eRotMatrix );
*/
	int cnt;
	int r,g,b,l;
/*
	int rnd;
	int dx,dy,dz,dist;

		rnd = GetCurrentTime();
		for(cnt=0;cnt<nLight;cnt++) {

//			smRender.AddDynamicLight( smLight[cnt].x,smLight[cnt].y,smLight[cnt].z,
//				smLight[cnt].r,smLight[cnt].g,smLight[cnt].b, 0 , smLight[cnt].Range );

			dx = (x-smLight[cnt].x)>>FLOATNS;
			dy = (y-smLight[cnt].y)>>FLOATNS;
			dz = (z-smLight[cnt].z)>>FLOATNS;
			dist = dx*dx+dy*dy+dz*dz;
			if ( dist<0x100000	 ) {
					smRender.AddDynamicLight( smLight[cnt].x,smLight[cnt].y,smLight[cnt].z,
						160,160,160,0,256*fONE );
			}
		}
*/


	DrawLightCnt = 0;
/*
	smRender.SetCameraPosi( x, y, z, angX, angY, angZ );
	if ( smGameStage[0] ) 
		SetStageDynLight(smGameStage[0] , x,y,z );
	if ( smGameStage[1] ) 
		SetStageDynLight(smGameStage[1] , x,y,z );
*/

	Priston::Render::projectedGeometry.ZWriteAuto = TRUE;

	//######################################################################################
	//작 성 자 : 오 영 석
	if( MipMapModeCreate )
	//######################################################################################
/*
	smRENDFACE *lpRenderFace[2] = {0,0};
	smRENDFACE *lpSelRendFace = 0;
	int			  DepthZ[2] = { 0,0 };
*/
 	for( cnt=0;cnt<2;cnt++ ) {
		if ( smGameStage[cnt] ) {

			//SetStageDynLight(smGameStage[cnt] , x,y,z );

			if ( DarkLevel>0 && StageField[cnt]->State==FIELD_STATE_VILLAGE ) {
				//마을에서는 조명 적용
				r = Priston::Render::projectedGeometry.Color_R;
				g = Priston::Render::projectedGeometry.Color_G;
				b = Priston::Render::projectedGeometry.Color_B;
				l = Priston::Render::projectedGeometry.nRendLight;

				Priston::Render::projectedGeometry.Color_R>>=1;
				Priston::Render::projectedGeometry.Color_G>>=1;
				Priston::Render::projectedGeometry.Color_B>>=1;
	
				if ( Priston::Render::projectedGeometry.nRendLight>0 && Priston::Render::projectedGeometry.smRendLight[0].Range==DarkLightRange ) {
					Priston::Render::projectedGeometry.smRendLight[0].Range = 0;
					Priston::Render::projectedGeometry.MarkLightStateDirty();
					l = 1;
				}
				else
					l = 0;

				if ( smGameStage[cnt]->DrawStage2( x, y, z, angX, angY, angZ  )==TRUE ) {

					//if ( Moving_DblClick )
					//	DepthZ[cnt] = smRender.FindRenderFace2D( &lpRenderFace[cnt] , MousePos_DblClick.x , MousePos_DblClick.y );

					DrawLightImage( smGameStage[cnt] , x,y,z );
					smGameStage[cnt]->Objects().Draw( x, y, z, angX, angY, angZ );
				}

				Priston::Render::projectedGeometry.Color_R = r;
				Priston::Render::projectedGeometry.Color_G = g;
				Priston::Render::projectedGeometry.Color_B = b;

				if ( l )
				{
					Priston::Render::projectedGeometry.smRendLight[0].Range=DarkLightRange;
					Priston::Render::projectedGeometry.MarkLightStateDirty();
				}



			}
			else {
				if ( smGameStage[cnt]->DrawStage2( x, y, z, angX, angY, angZ  )==TRUE ) {
					//if ( Moving_DblClick )
					//	DepthZ[cnt] = smRender.FindRenderFace2D( &lpRenderFace[cnt] , MousePos_DblClick.x , MousePos_DblClick.y );

					DrawLightImage( smGameStage[cnt] , x,y,z );
					smGameStage[cnt]->Objects().Draw( x, y, z, angX, angY, angZ );
				}
			}

		}
	}

/*
	if ( Moving_DblClick ) {
		lpSelRendFace = lpRenderFace[0];
		if ( !lpSelRendFace || ( lpRenderFace[1] && DepthZ[1]<DepthZ[0] ) ) {
			lpSelRendFace = lpRenderFace[1];
		}

		int x,y,z;
		int x1,z1,x2,z2;

		if ( lpSelRendFace ) {
			x=y=z=0;

			for(cnt=0;cnt<3;cnt++) { 
				x += ((smSTAGE_VERTEX *)lpSelRendFace->lpRendVertex[cnt]->lpSourceVertex)->x; 
				y += ((smSTAGE_VERTEX *)lpSelRendFace->lpRendVertex[cnt]->lpSourceVertex)->y; 
				z += ((smSTAGE_VERTEX *)lpSelRendFace->lpRendVertex[cnt]->lpSourceVertex)->z; 
			}
			x/=3;
			y/=3;
			z/=3;

			lpCurPlayer->MoveFlag = TRUE;

			x1 = lpCurPlayer->pX>>FLOATNS;
			z1 = lpCurPlayer->pZ>>FLOATNS;

			x2 = x>>FLOATNS;
			z2 = z>>FLOATNS;
		
			lpCurPlayer->Angle.y = GetRadian2D( x1 ,z1, x2, z2 );

			TracePos_DblClick.x = x;
			TracePos_DblClick.y = y;
			TracePos_DblClick.z = z;
			TraceMode_DblClick = TRUE;
		}

		Moving_DblClick = FALSE;
	}
*/


	//######################################################################################
	//작 성 자 : 오 영 석
	if( MipMapModeCreate )
	//######################################################################################

	Priston::Render::projectedGeometry.ZWriteAuto = FALSE;


//DarkLevel	
	//return smStage->DrawStage( x, y, z, angX, angY, angZ );
/*
	for(cnt=0;cnt<2;cnt++) {
		if ( smGameStage[cnt] ) {
			DrawLightImage( smGameStage[cnt] , x,y,z );
		}
	}
*/

	if ( (MaterialFrame&0x3F)==0 ) {
	//if ( (MaterialFrame&0x7F)==21 ) {
		//인벤토리 아이템 코드 확인
		CheckInvenItemCode();
	}

	return TRUE;
}

//######################################################################################
//작 성 자 : 오 영 석
namespace
{
std::shared_ptr<const Priston::Render::ActorFrameMesh> CreateGroundEffectMesh(
    int sizeX, int sizeZ, int material, int subdivisions, bool flipV)
{
    using namespace Priston::Render;
    const int columns = subdivisions + 1;
    std::vector<WorldVertex> grid(columns * columns);
    for (int row = 0; row < columns; ++row)
        for (int column = 0; column < columns; ++column)
        {
            auto &vertex = grid[row * columns + column];
            vertex.x = static_cast<float>(-sizeX + column * (2 * sizeX / subdivisions)) / fONE;
            vertex.z = static_cast<float>(-sizeZ + row * (2 * sizeZ / subdivisions)) / fONE;
            vertex.ny = -1;
            // Self-illuminated materials (the blob shadow) are white, as classic drew them.
            vertex.light[0] = vertex.light[1] = vertex.light[2] = smMaterial[material].SelfIllum != 0 ? 255 : 208;
            vertex.light[3] = 255;
            vertex.uv[0][0] = static_cast<float>(column) / subdivisions;
            vertex.uv[0][1] = static_cast<float>(row) / subdivisions;
            if (flipV) vertex.uv[0][1] = 1 - vertex.uv[0][1];
        }
    std::vector<WorldVertex> vertices;
    std::vector<unsigned> indices;
    vertices.reserve(subdivisions * subdivisions * 6);
    indices.reserve(subdivisions * subdivisions * 6);
    for (int row = 0; row < subdivisions; ++row)
        for (int column = 0; column < subdivisions; ++column)
        {
            const int base = row * columns + column;
            const int corners[] = {base, base + 1, base + columns,
                base + columns, base + 1, base + columns + 1};
            for (int corner = 0; corner < 6; ++corner)
            {
                auto vertex = grid[corners[corner]];
                // The large shadow's third triangle authors U=0 for vertex 1.
                // Its face-corner mapping is intentionally distinct from the grid.
                if (subdivisions == 2 && row == 0 && column == 1 && corner == 0)
                    vertex.uv[0][0] = 0;
                indices.push_back(static_cast<unsigned>(vertices.size()));
                vertices.push_back(vertex);
            }
        }
    std::vector<MeshBatch> batches(1);
    FillMeshBatchMaterial(&batches[0], smMaterialGroup, material);
    batches[0].indexCount = static_cast<unsigned>(indices.size());
    auto mesh = std::make_shared<ActorFrameMesh>();
    mesh->SetData(vertices, indices, batches);
    return mesh;
}
}

void CreatePatIceFoot(int Num, int sizeX, int sizeZ)
{
    const int material = CreateTextureMaterial(g_IceFootImageFileBuff[Num], 0, 0, 0, 0, SMMAT_BLEND_ALPHA);
    PatIceFoot[Num] = CreateGroundEffectMesh(sizeX, sizeZ, material, 1, true);
}

void CreatePatShadow(int Num, int sizeX, int sizeZ)
{
    const int material = CreateTextureMaterial(szShadowImageFile, 0, 0, 0, 0, SMMAT_BLEND_SHADOW);
    smMaterial[material].SelfIllum = 1;
    PatShadow[Num] = CreateGroundEffectMesh(sizeX, sizeZ, material, 1, false);
}

void CreatePatShadow2(int Num, int sizeX, int sizeZ)
{
    const int material = CreateTextureMaterial(szShadowImageFile, 0, 0, 0, 0, SMMAT_BLEND_SHADOW);
    smMaterial[material].SelfIllum = 1;
    PatShadow[Num] = CreateGroundEffectMesh(sizeX, sizeZ, material, 2, false);
}


//관리자 캐릭터 모드
int AdminCharMode = 0;
//관리자 캐릭터 모드시 상대방에 데이타 송출 금지
int AdminCharDisable = 0;

//캐릭터 파일 리스트
static char szDataDirectory[256];
char szCharFileList[256][256];
int CharFileCnt;
int CharPlayCnt = 0;

//파일 이름으로 부터 디렉토리를 찾아 설정
static char *SetCharacterDirectoryFromFile( char *filename )
{
	int len;
	int cnt;

	Priston::Text::Copy( szDataDirectory , filename );

	len = lstrlen( szDataDirectory );

	for( cnt=len; cnt>=0 ; cnt-- )
		if ( szDataDirectory[cnt]=='\\' ) break;

	szDataDirectory[cnt+1] = '\0';

	return szDataDirectory;
}

//캐릭터 파일 리스트 설정
int SetCharFileList( char *szCharFile )
{
	CharFileCnt = 0;
	char szFindPath[256];

	SetCharacterDirectoryFromFile( szCharFile );

	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;

	Priston::Text::Copy( szFindPath , szDataDirectory );
	Priston::Text::Append( szFindPath , "\\*.ini" );

	//파일을 찾음( 확장자 변경 파일 )
	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle==INVALID_HANDLE_VALUE ) 
	{
		FindClose( hFindHandle );
		return 0;
	}
	while(1) 
	{
		Priston::Text::Copy( szCharFileList[CharFileCnt] , szDataDirectory );
		Priston::Text::Append( szCharFileList[CharFileCnt] , fd.cFileName );
		CharFileCnt++;

		if ( FindNextFile( hFindHandle , &fd )==FALSE ) 
			break;
		if ( CharFileCnt>255 )
			break;
	}
	FindClose( hFindHandle );

	return TRUE;
}

void SetNextPlayerPattern()
{
	if ( lpCurPlayer->PatLoading ) 
		return;

	//관리자 캐릭터 모드시 상대방에 데이타 송출 금지
	AdminCharDisable = TRUE;

	if ( AdminCharMode ) 
	{
		memcpy( &lpCurPlayer->smCharInfo , &smCharInfo_Back , sizeof( smCHAR_INFO ) );
		ReformCharForm();
		AdminCharMode = 0;
		lpCurPlayer->PatLoading = TRUE;
		AddLoaderPattern( lpCurPlayer , lpCurPlayer->smCharInfo.szModelName, lpCurPlayer->smCharInfo.szModelName2 );
		lpCurPlayer->DisplayTools = TRUE;
		return;
	}

	AdminCharMode = 0;
	lpCurPlayer->PatLoading = TRUE;
	AddLoaderPattern( lpCurPlayer , szCharFileList[CharPlayCnt], lpCurPlayer->smCharInfo.szModelName2 );
	lpCurPlayer->DisplayTools = TRUE;

	CharPlayCnt++;
	if ( CharPlayCnt>=CharFileCnt ) CharPlayCnt = 0;
}

void SetPlayerBodyPattern( char *szBodyFile )
{
	char szBuff[256];

	if ( lpCurPlayer->PatLoading ) 
		return;

	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "char\\tmABCD\\%s.ini" , szBodyFile );
	FILE *fp = fopen(szBuff, "rb");
	if ( !fp ) return;
	fclose(fp);
/*
	//관리자 캐릭터 모드시 상대방에 데이타 송출 금지
	AdminCharDisable = TRUE;
	AdminCharMode = 0;
*/
	lpCurPlayer->PatLoading = TRUE;
	AddLoaderPattern( lpCurPlayer , szBuff , lpCurPlayer->smCharInfo.szModelName2 );
	lpCurPlayer->DisplayTools = TRUE;
}

void SetPlayerPattern( char *szFile )
{
	if ( lpCurPlayer->PatLoading ) 
		return;

	FILE *fp = fopen(szFile, "rb");
	if ( !fp ) return;
	fclose(fp);

	lpCurPlayer->PatLoading = TRUE;
	AddLoaderPattern( lpCurPlayer , szFile , 0 );
	lpCurPlayer->DisplayTools = TRUE;

	ReformCharForm();

	lpCurPlayer->smCharInfo.bUpdateInfo[0]++;
	SendSetObjectSerial( lpCurPlayer->dwObjectSerial ); 

}

char szNpcFileList[64][64];
int NpcFileCnt;
int NpcPlayCnt = 0;

char *NpcSelectedName = 0;

//캐릭터 파일 리스트 설정
int SetNpcFileList( char *szNpcDirectory )
{
	NpcFileCnt = 0;
	char szFindPath[256];

//	SetCharacterDirectoryFromFile( szCharFile );

	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;

	Priston::Text::Copy( szFindPath , szNpcDirectory );
	Priston::Text::Append( szFindPath , "*.npc" );

	//파일을 찾음( 확장자 변경 파일 )
	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle==INVALID_HANDLE_VALUE ) 
	{
		FindClose( hFindHandle );
		return 0;

	}
	while(1)
	{
		Priston::Text::Copy( szNpcFileList[NpcFileCnt] , szNpcDirectory ); 
		Priston::Text::Append( szNpcFileList[NpcFileCnt] , fd.cFileName );
		NpcFileCnt++;

		if ( FindNextFile( hFindHandle , &fd )==FALSE ) 
			break;
		if ( NpcFileCnt>64 ) 
			break;

	}
	FindClose( hFindHandle );

	return TRUE;
}

void SetNextNpcPattern()
{
	if ( lpCurPlayer->PatLoading ) 
		return;

	if ( AdminCharMode==0 )
		memcpy( &smCharInfo_Back , &lpCurPlayer->smCharInfo , sizeof( smCHAR_INFO ) );

	//관리자 캐릭터 모드시 상대방에 데이타 송출 금지
	AdminCharDisable = TRUE;

	AdminCharMode = 1;				//NPC 설정 모드


	lpCurPlayer->smCharInfo.dwCharSoundCode = 0;

	//캐릭터 정보 파일에서 해독하여 설정한다
	if ( smCharDecode( szNpcFileList[NpcPlayCnt] , &lpCurPlayer->smCharInfo ,0 ) ) {
		lpCurPlayer->PatLoading = TRUE;
		AddLoaderPattern( lpCurPlayer , lpCurPlayer->smCharInfo.szModelName );

		lpCurPlayer->DisplayTools = FALSE;
		lpCurPlayer->smCharInfo.SizeLevel = 1;

		NpcSelectedName = szNpcFileList[NpcPlayCnt];

		NpcPlayCnt++;
		if ( NpcPlayCnt>=NpcFileCnt ) NpcPlayCnt = 0;
	}
	ReformCharForm();
}

//////////////// 동료 회복 함수 ////////////////
int LaunchPartyPostion()
{
	int x,y,z,dist,ddist;
	int cnt;
	smCHAR *lpChar;

	x = lpCurPlayer->pX;
	y = lpCurPlayer->pY+48*fONE;
	z = lpCurPlayer->pZ;

	if ( sPartyPosion.code==smTRANSCODE_PARTY_POTION ) {

		if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
			CheckCharForm();
			if ( sPartyPosion.WParam ) {
				sinSetLife( sinGetLife()+sPartyPosion.WParam );
				StartEffect( x,y,z, EFFECT_POTION1 );
			}
			if ( sPartyPosion.LParam ) {
				sinSetMana( sinGetMana()+sPartyPosion.LParam );	
				StartEffect( x,y,z, EFFECT_POTION2 );
			}
			if ( sPartyPosion.SParam ) {
				sinSetStamina( sinGetStamina()+sPartyPosion.SParam );
				StartEffect( x,y,z, EFFECT_POTION3 );
			}
			ResetEnergyGraph( 3 );						//에너지 그래프 첵크 초기화
			ReformCharForm();
			sinPlaySound(SIN_SOUND_EAT_POTION,GetDistVolume(x,y,z) );			//물약먹는 소리

		}



		for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
			if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial && chrOtherPlayer[cnt].PartyFlag &&
				chrOtherPlayer[cnt].dwObjectSerial!=sPartyPosion.EParam && 
				chrOtherPlayer[cnt].MotionInfo->State!=CHRMOTION_STATE_DEAD &&
				chrOtherPlayer[cnt].RendSucess ) {

				x = chrOtherPlayer[cnt].pX;
				y = chrOtherPlayer[cnt].pY+48*fONE;
				z = chrOtherPlayer[cnt].pZ;

				if ( sPartyPosion.WParam ) 	StartEffect( x,y,z, EFFECT_POTION1 );
				if ( sPartyPosion.LParam ) 	StartEffect( x,y,z, EFFECT_POTION2 );
				if ( sPartyPosion.SParam ) 	StartEffect( x,y,z, EFFECT_POTION3 );
			}
		}


	}

	switch( sPartyPosion.code ) {
		case smTRANSCODE_HEALING:
			//치료
			if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
				CheckCharForm();
				if ( sPartyPosion.WParam ) {
					sinSetLife( sinGetLife()+sPartyPosion.WParam );
				}
				ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
				ReformCharForm();
			}
			break;

		case smTRANSCODE_GRAND_HEALING:
			//그랜드 힐링
			if ( sPartyPosion.EParam==lpCurPlayer->dwObjectSerial ) {
				lpChar = lpCurPlayer;
			}
			else
				lpChar = FindAutoPlayer( sPartyPosion.EParam );

			if ( !lpChar ) break;

			ddist = sPartyPosion.SParam*sPartyPosion.SParam;

			x = (lpCurPlayer->pX - lpChar->pX)>>FLOATNS;
			y = (lpCurPlayer->pY - lpChar->pY)>>FLOATNS;
			z = (lpCurPlayer->pZ - lpChar->pZ)>>FLOATNS;
			dist = x*x+y*y+z*z;
			if ( dist<ddist && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
				//유효거리내 힐링 실행
				if ( sPartyPosion.LParam ) {
					CheckCharForm();
					sinSetLife( sinGetLife()+sPartyPosion.LParam );
					ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
					ReformCharForm();
				}

				if ( lpChar!=lpCurPlayer )
					sinSkillEffect_Great_Healing_Party( lpCurPlayer );
			}


			//파티원들 힐링 이펙트
			for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
				if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial && lpChar!=&chrOtherPlayer[cnt] &&
					chrOtherPlayer[cnt].PartyFlag && chrOtherPlayer[cnt].MotionInfo->State!=CHRMOTION_STATE_DEAD ) {

					x = (chrOtherPlayer[cnt].pX - lpChar->pX)>>FLOATNS;
					y = (chrOtherPlayer[cnt].pY - lpChar->pY)>>FLOATNS;
					z = (chrOtherPlayer[cnt].pZ - lpChar->pZ)>>FLOATNS;
					dist = x*x+y*y+z*z;

					if ( dist<ddist ) {
						sinSkillEffect_Great_Healing_Party( &chrOtherPlayer[cnt] );
					}
				}
			}
			break;

		case smTRANSCODE_VAMPRIC_CUSPID:
			if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
				CheckCharForm();
				if ( sPartyPosion.WParam ) {
					sinSetLife( sinGetLife()+sPartyPosion.WParam );
				}
				ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
				ReformCharForm();
			}
			break;

		// 장별 - 뱀피릭 커스핏 EX
		case smTRANSCODE_VAMPRIC_CUSPID_EX: 
			if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
				CheckCharForm();
				if ( sPartyPosion.WParam ) {
					sinSetLife( sinGetLife()+sPartyPosion.WParam );
				}
				ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
				ReformCharForm();
			}
			break;

		case smTRANSCODE_MANA_RECHARGING:
			if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
				CheckCharForm();
				if ( sPartyPosion.WParam ) {
					sinSetMana( sinGetMana()+sPartyPosion.WParam );
				}
				ResetEnergyGraph( 1 );						//에너지 그래프 첵크 초기화
				ReformCharForm();
			}
			break;

	}




	sPartyPosion.code = 0;
	dwPartyPosionTime = 0;


	return TRUE;
}

//동료 회복 설정
int SetPartyPosion( smTRANS_COMMAND *lpTransCommand )
{
	if ( dwPartyPosionTime ) {
		//이미 예약중
		LaunchPartyPostion();
	}

	dwPartyPosionTime = dwPlayTime+1000;
	memcpy( &sPartyPosion , lpTransCommand , sizeof(smTRANS_COMMAND) );

	return TRUE;
}



char szPlayerCode[32];
int CharacterJob = 0;			//직업 코드 넘겨줌

char *szAnimShieldEffectFile[] = {
	"Weapons\\test1.tga",
	"Weapons\\test2.tga",
	"Weapons\\test3.tga",
	"Weapons\\test2.tga"
};

char *szBangImage = "weapons\\bang2.bmp";
char *szClowImage = "weapons\\crown.tga";

extern	char *szNpcInfoPath;

DWORD	dwSoD_ResultTime = 0;		//SoD 상황창 갱신 시간

sBILLING_INFO	*sBiInfo = 0;

int InitPat3D()
{
	int cnt,cnt2,size;
	POINT3D Posi,Angle;

//	smMODELINFO	modelInfo;
	DWORD nsize = 62;

	if ( !sBiInfo ) {
		sBiInfo = new sBILLING_INFO;
		ZeroMemory( sBiInfo , sizeof(sBILLING_INFO) );
	}

	if ( PlayerName[0]==0 )
		GetComputerName( PlayerName , &nsize );

	InterfaceParty.chatbuild_INIfiles();	//동료->친구	초기설정

	//자동 세이브 초기화
	rsRecorder.dwRecordTime = 0;
	rsRecorder.dwNextRecordTime = GetCurrentTime()+10*60*1000;


//인터페이스 설정값(태국수정)
	cInterFace.sInterFlags.CameraAutoFlag = 2;			//카메라 고정 ( 기본 )

	cInterFace.sInterFlags.MapOnFlag = TRUE;			//미니맵 표시
	cInterFace.sInterFlags.RunFlag = TRUE;				//달리기 모드

	if ( ((GetCurrentTime()>>4)&1)==0 ) Priston::Text::Copy( szPlayerCode , "p" );
	else Priston::Text::Copy( szPlayerCode , "f" );

	//######################################################################################
	//작 성 자 : 오 영 석
	CreatePatIceFoot( 0, 6*fONE, 6*fONE );
	CreatePatIceFoot( 1, 6*fONE, 6*fONE );
	//######################################################################################

	//그림자 만들기
	CreatePatShadow(0, 12*fONE , 10*fONE );
	CreatePatShadow(1, 17*fONE , 14*fONE );
	CreatePatShadow2(2, 26*fONE , 20*fONE );
	CreatePatShadow2(3, 38*fONE , 30*fONE );

//	sizeX = 10*fONE;
//	sizeZ = 8*fONE;

	Posi.x = smConfig.Posi_Player.x;
	Posi.z = smConfig.Posi_Player.y;
	Posi.y = 0;
	Angle.x = 0;
	Angle.y = 0;
	Angle.z = 0;

//	cnt = GetInvenToryItem(100);
	invPlayerArmor = 0;//cnt;

	//캐릭터 파일 리스트 설정
	//SetCharFileList( smConfig.szFile_Player );
	SetCharFileList( "char\\tmABCD\\a001.ini");
	//SetCharFileList( "char\\montest\\Skeleton.INI" );//smConfig.szFile_Player );

	//DRZ_EDIT (crash here. why do the client need to read ServerDir)
#ifdef _W_SERVER
	//캐릭터 파일 리스트 설정
	SetNpcFileList( szNpcInfoPath );
#endif

	// Started with the opening; here they are found preloading or loaded.
	StartOftenModelPreloads();

	LoadOftenModels();		//기타 모델 로딩

	//신바람에 캐릭터 포인터 설정
	sinChar = &lpCurPlayer->smCharInfo;

	CheckCharForm();

	//플레이어 설정
	if ( CharacterName1[0] ) 
	{
		cnt = NewCharInfo.Dexterity+NewCharInfo.Health+NewCharInfo.Spirit+NewCharInfo.Strength+NewCharInfo.Talent;

		lpCurPlayer->smCharInfo.JOB_CODE	= NewCharInfo.JobCode;

		if ( cnt<103 ) 
		{
			//캐릭터 셀렉트에서 넘어온 기본 데이타 값
			lpCurPlayer->smCharInfo.Dexterity	= NewCharInfo.Dexterity;
			lpCurPlayer->smCharInfo.Health		= NewCharInfo.Health;
			lpCurPlayer->smCharInfo.Spirit		= NewCharInfo.Spirit;
			lpCurPlayer->smCharInfo.Strength	= NewCharInfo.Strength;
			lpCurPlayer->smCharInfo.Talent		= NewCharInfo.Talent;
		}
		else 
		{
			lpCurPlayer->smCharInfo.Dexterity	= 1;
			lpCurPlayer->smCharInfo.Health		= 8;//NewCharInfo.Health;
			lpCurPlayer->smCharInfo.Spirit		= 1;//NewCharInfo.Spirit;
			lpCurPlayer->smCharInfo.Strength	= 8;//NewCharInfo.Strength;
			lpCurPlayer->smCharInfo.Talent		= 1;//NewCharInfo.Talent;
			lpCurPlayer->smCharInfo.StatePoint = 0;//NewCharInfo.Talent;
		}
	}

	//플레이어 설정
	if ( CharacterName1[0] ) 
	{
		SetLoadPattern( lpCurPlayer , CharacterName1 , CharacterName2 , &Posi , &Angle );

		cnt2 = 0;
		for(cnt=0;cnt<(int)lpCurPlayer->smMotionInfo->MotionCount;cnt++)
		{
			if ( lpCurPlayer->smMotionInfo->MotionInfo[cnt].State==CHRMOTION_STATE_DEAD )
			{
				//죽는 동작 확인
				size = lpCurPlayer->smMotionInfo->MotionInfo[cnt].EndFrame-lpCurPlayer->smMotionInfo->MotionInfo[cnt].StartFrame;
				if ( size>8 ) cnt2++;
			}

			if ( lpCurPlayer->smMotionInfo->MotionInfo[cnt].State==CHRMOTION_STATE_ATTACK ) 
			{
				size = lpCurPlayer->smMotionInfo->MotionInfo[cnt].EndFrame-lpCurPlayer->smMotionInfo->MotionInfo[cnt].StartFrame;
				if ( size<40 && !smConfig.DebugMode ) 
				{
					DisconnectFlag = GetCurrentTime();
					quit = TRUE;
				}
			}
		}

		if ( cnt2==0 && !smConfig.DebugMode ) 
		{
			//죽는 동작이 없는 경우
			DisconnectFlag = GetCurrentTime();
			quit = TRUE;
		}
	}
	else
		SetLoadPattern( lpCurPlayer , smConfig.szFile_Player ,0 , &Posi , &Angle );


	lpCurPlayer->smCharInfo.Level = 1;

	lpCurPlayer->smCharInfo.Attack_Damage[0] = 5;
	lpCurPlayer->smCharInfo.Attack_Damage[1] = 10;

	Priston::Text::Copy( lpCurPlayer->smCharInfo.szName , PlayerName );
	lpCurPlayer->smCharInfo.State = smCHAR_STATE_USER;				//캐릭터 속성 설정
	lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_RESTART );		//시작모션

	lpCurPlayer->smCharInfo.SizeLevel = 1;							//보통 크기
	lpCurPlayer->PatSizeLevel = 1;									//보통 크기

	lpCurPlayer->smCharInfo.Attack_Rating = 100;
	lpCurPlayer->smCharInfo.Next_Exp = 1000;

	lpCurPlayer->smMonsterInfo.dwAutoCharCode = 0;

	lpCurPlayer->smCharInfo.Life[0] = 1000;
	lpCurPlayer->smCharInfo.Life[1] = 1000;

	lpCurPlayer->MoveMode = TRUE;
	lpCurPlayer->MoveCnt = 0;

	PkMode = 0;				//PK기능 초기화

	ReformCharForm();
	

	//바닥 확인
	lpCurPlayer->OnStageField = -1;
	if ( smGameStage[0] ) {
		cnt = smGameStage[0]->GetFloorHeight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ , lpCurPlayer->BodyModel->heightFixed );
		lpCurPlayer->OnStageField = 0;
		if ( cnt==CLIP_OUT && smGameStage[1] ) {
			lpCurPlayer->OnStageField = 1;
		}
	}


	for( cnt=0 ; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		chrOtherPlayer[cnt].Init();
	}


    const auto loadEquipment = [](const char *path, const char *glowTexture = nullptr) {
        try
        {
            auto result = Priston::Assets::LoadCharacterModel(path);
            if (glowTexture)
            {
                const auto material = result->model->FindMaterialByTexture(glowTexture);
                if (material != smLib3d::NoIndex)
                {
                    auto data = result->model->Data();
                    data.materials[material].blend = smLib3d::BlendMode::Add;
                    data.materials[material].emissive = {1, 1, 1};
                    auto variant = std::make_shared<Priston::Assets::CharacterModel>(*result);
                    variant->model = std::make_shared<const smLib3d::Model>(std::move(data));
                    result = std::move(variant);
                }
            }
            return result;
        }
        catch (const std::exception &error)
        {
            Utils_Log(LOG_ERROR, "Equipment effect load failed: %s: %s", path, error.what());
            return std::shared_ptr<const Priston::Assets::CharacterModel>{};
        }
    };
    PatArrow = loadEquipment("weapons/arrow.ase");
    PatEffectShield = loadEquipment("weapons/Test8.ASE", szBangImage);
    PatSparkShield = loadEquipment("weapons/Mc3_sparkShield.ASE");
    PatDivineShield = loadEquipment("weapons/Nt3_DivineI.ASE");
    PatGodlyShield = loadEquipment("weapons/Godly_Shield.ASE");
    PatCrown = loadEquipment("weapons/Crown.ASE", szClowImage);


	// 피지크 데이타 초기화

	//테두리얼굴 박스
	MatEachBox = CreateTextureMaterial( "image\\cw.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	//메뉴 버튼 테두리
	MatEachMenuBox = CreateTextureMaterial( "image\\cw-1.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatEachTradeButton[0] = CreateTextureMaterial( "image\\CW-trade0.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatEachTradeButton[1] = CreateTextureMaterial( "image\\CW-trade1.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

#ifdef	_NEW_PARTRADE

	//파티 트레이드 집합
	partyTradeButtonImages[0][0] = LoadUiImage( "image\\party\\icon-c5_.bmp" );
	partyTradeButtonImages[0][1] = LoadUiImage( "image\\party\\icon-c5.bmp" );

	partyTradeButtonImages[1][0] = LoadUiImage( "image\\party\\icon-c1_.bmp" );
	partyTradeButtonImages[1][1] = LoadUiImage( "image\\party\\icon-c1.bmp" );

	partyTradeButtonImages[2][0] = LoadUiImage( "image\\party\\icon-c2_.bmp" );
	partyTradeButtonImages[2][1] = LoadUiImage( "image\\party\\icon-c2.bmp" );

	partyTradeButtonImages[3][0] = LoadUiImage( "image\\party\\icon_clan_.bmp" );
	partyTradeButtonImages[3][1] = LoadUiImage( "image\\party\\icon_clan.bmp" );


	partyTradeTooltipImages[0] = LoadUiImage( "image\\party\\ButtonInfo-c5.bmp" );
	partyTradeTooltipImages[1] = LoadUiImage( "image\\party\\ButtonInfo-c1.bmp" );
	partyTradeTooltipImages[2] = LoadUiImage( "image\\party\\ButtonInfo-c0.bmp" );
	partyTradeTooltipImages[3] = LoadUiImage( "image\\party\\ButtonInfo-c10.bmp" );


#endif

	//에너지 게이지
	MatEnergyBox[0] = CreateTextureMaterial( "image\\Energy_Red.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatEnergyBox[1] = CreateTextureMaterial( "image\\Energy_Blue.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	//조명
	InitStageLightMaterials();

	MatMonBroodImage[0] = CreateTextureMaterial( "image\\M_Nm.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatMonBroodImage[1] = CreateTextureMaterial( "image\\M_Mt.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatMonBroodImage[2] = CreateTextureMaterial( "image\\M_Un.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatMonBroodImage[3] = CreateTextureMaterial( "image\\M_D.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	MatMonBroodImage[4] = CreateTextureMaterial( "image\\M_mc.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	//파티클 초기화
	InitParticle();
	//동적 광원 초기화
	InitDynLight();

	UseEtherCoreCode = 0;			//귀환 아이템 사용코드

	dwPartyPosionTime =0;			//동료 회복 예약 시간

	//예약 이펙트 초기화
	InitTimeEffect();


	ResetEnergyGraph( 3 );
	ResetInvenItemCode();				//이벤 아이템 코드 초기화
	ResetInvenMoney();					//이벤토리 돈 검사 초기화


	ZeroMemory( &rsBlessCastle , sizeof(rsBLESS_CASTLE) );		//블레스 캐슬 공성정보 초기화

	return TRUE;

}

int ClosePat3D()
{
	int cnt;

	// The model caches outlive the world: returning to the character choice and back finds the models loaded
	// (ClosePatterns clears them when the client closes).

	//######################################################################################
	//작 성 자 : 오 영 석
	PatArrow.reset();

	PatEffectShield.reset();
    PatSparkShield.reset();
    PatDivineShield.reset();
    PatGodlyShield.reset();
    PatCrown.reset();
	//######################################################################################

	//######################################################################################
	//작 성 자 : 오 영 석
	for (auto &foot : PatIceFoot) foot.reset();
	//######################################################################################


	for(cnt=SHADOW_PAT_MAX-1;cnt>=0;cnt--)
		PatShadow[cnt].reset();

	//파티 트레이드 버튼 제거
	if ( partyTradeButtonImages[0][0] )	partyTradeButtonImages[0][0]->Release();
	if ( partyTradeButtonImages[0][1] )	partyTradeButtonImages[0][1]->Release();
	if ( partyTradeButtonImages[1][0] )	partyTradeButtonImages[1][0]->Release();
	if ( partyTradeButtonImages[1][1] )	partyTradeButtonImages[1][1]->Release();
	if ( partyTradeButtonImages[2][0] )	partyTradeButtonImages[2][0]->Release();
	if ( partyTradeButtonImages[2][1] )	partyTradeButtonImages[2][1]->Release();
	if ( partyTradeButtonImages[3][0] )	partyTradeButtonImages[3][0]->Release();
	if ( partyTradeButtonImages[3][1] )	partyTradeButtonImages[3][1]->Release();

	if ( partyTradeTooltipImages[0] )	partyTradeTooltipImages[0]->Release();
	if ( partyTradeTooltipImages[1] )	partyTradeTooltipImages[1]->Release();
	if ( partyTradeTooltipImages[2] )	partyTradeTooltipImages[2]->Release();
	if ( partyTradeTooltipImages[3] )	partyTradeTooltipImages[3]->Release();

	if ( sBiInfo ) delete sBiInfo;

	return TRUE;
}

int PartCnt = 0;
//int LoadTest = 0;

int		MsTraceCount = 0;
int		MsTraceMode = 0;
RECT	MsSelRect;
POINT	MsSelPos;

int		SelMouseButton =0;			//사용 선택된 마우스 버튼

smCHAR	*lpCharSelPlayer = 0;		//선택 캐릭터
smCHAR	*lpCharMsTrace = 0;			//이동 목표 캐릭터

scITEM	*lpSelItem = 0;				//선택된 아이템
scITEM	*lpMsTraceItem = 0;			//이동 목표 아이템

int AttFlag = 0;
int	AttCancel;						//공격 취소
int	AttAutoCont = 0;				//연속 공격 모드

//공격 설정
int TraceAttackPlay()
{
	if ( lpCharSelPlayer ) {
		MsTraceMode = TRUE;
		lpCharMsTrace = lpCharSelPlayer;
		AttFlag = TRUE;
		if ( VRKeyBuff[VK_SHIFT] && lpCharSelPlayer->smCharInfo.State==smCHAR_STATE_ENEMY ) AttAutoCont = TRUE;
		else AttAutoCont = FALSE;


		if ( VRKeyBuff['O'] && smConfig.DebugMode )
			SkillWarriorBetserker( lpCharSelPlayer , 15 );

		return TRUE;
	}

	if ( lpSelItem ) {
		MsTraceMode = TRUE;
		lpMsTraceItem = lpSelItem;
		return TRUE;
	}

	return FALSE;

}

//공격 취소
int CancelAttack()
{
	SelMouseButton = 0;
	MsTraceMode = FALSE;
	lpCharMsTrace = 0;
	lpMsTraceItem = 0;
	AttFlag = 0;

	return TRUE;
}

//데미지에 따른 경험치 상승
int	DamageExp( smCHAR *lpChar , int AttackDamage )
{
	int AttackResult;


	//때리기만 해도 경험치 올라감
	if ( AttackDamage && lpChar->smCharInfo.State==smCHAR_STATE_ENEMY && 
		lpChar->smCharInfo.Brood!=smCHAR_MONSTER_USER && lpChar->smCharInfo.Life[0]>0 ) {

		AttackResult = (AttackDamage<<8)/lpChar->smCharInfo.Life[1];
		if ( AttackResult>256 ) AttackResult=256;
		const std::uint64_t attackExp = ( GetExp64( &lpChar->smCharInfo )*AttackResult )>>8;
		AttackResult = attackExp>INT_MAX ? INT_MAX : static_cast<int>(attackExp);
		AttackResult/=10;
		if ( AttackResult<=0 ) AttackResult = 1;
		lpCurPlayer->AttackExp = AttackResult;
	}

	return TRUE;
}

#define AUTO_DEAD_COUNT		(70*60*8)
int AutoDeathCounter = 0;
int FixedWidth = 200;
DWORD	dwClassDelayTime = 0;
DWORD	dwClassDelayNpcSerial = 0;

//DWORD	dwLastModuleChk = 0;

int PlayPat3D()
{
	//DWORD dwMod;

	int cnt;
	int attack;
	int	attack_UserMonster;
	int	attack_RegState;

	int wx, wz,x,z;
	int	attackMode;
	sSKILL *lpAttackSkill;
	smWINSOCK *lpsmSock;
	int	skFlag;

#ifdef	_WINMODE_DEBUG

	if ( SkipNextField ) {
		if ( SkipNextField==1 ) {
			WarpNextField( &wx , &wz );
			lpCurPlayer->SetPosi( wx , 0, wz , 0,0,0 );
			SkipNextField = 0;
			TraceCameraPosi.x = lpCurPlayer->pX;
			TraceCameraPosi.y = lpCurPlayer->pY;
			TraceCameraPosi.z = lpCurPlayer->pZ;
			TraceTargetPosi.x = lpCurPlayer->pX;
			TraceTargetPosi.y = lpCurPlayer->pY;
			TraceTargetPosi.z = lpCurPlayer->pZ;
		}
		else {
			//커스텀 필드로 이동
			WarpCustomField( &wx, &wz );
			lpCurPlayer->SetPosi( wx , 0, wz , 0,0,0 );
			SkipNextField = 0;
			TraceCameraPosi.x = lpCurPlayer->pX;
			TraceCameraPosi.y = lpCurPlayer->pY;
			TraceCameraPosi.z = lpCurPlayer->pZ;
			TraceTargetPosi.x = lpCurPlayer->pX;
			TraceTargetPosi.y = lpCurPlayer->pY;
			TraceTargetPosi.z = lpCurPlayer->pZ;

		}
	}

#endif

	//인벤토리 돈 검사
	//CheckInvenMoney();


	lpCurPlayer->Main();
	lpCurPlayer->EmitTickEffects();

	EachPlayerMain();					//확대 캐릭터 메인

	//시간이 되면 주인공 자동으로 죽게 만듬
	AutoDeathCounter++;

	if ( PkMode>0 ) PkMode--;			//PK모드 시간 카운터

	if ( VRKeyBuff[VK_CONTROL] ) PkMode = TRUE;

	else PkMode = FALSE;


	//스턴 공격 받았다
	if ( lpCurPlayer->PlayStunCount ) {
		if ( MsTraceMode ) {
			CancelAttack();
			lpCurPlayer->MoveFlag = 0;
			MouseButton[0] = 0;
			MouseButton[1] = 0;
			MouseButton[2] = 0;
		}
		if ( lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_WALK || lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_RUN ) {
			lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_STAND );
			CancelAttack();
			lpCurPlayer->MoveFlag = 0;
			MouseButton[0] = 0;
			MouseButton[1] = 0;
			MouseButton[2] = 0;
		}
		lpCurPlayer->dwNextMotionCode = 0;
		lpCurPlayer->MotionLoop = 0;
	}


	if ( MsTraceMode && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_ATTACK && lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_EAT &&
		lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_SKILL ) {

		attackMode = FALSE;
		AttCancel = FALSE;
		attack_UserMonster = FALSE;


		if ((MsTraceCount&0x1F)==0 ) {
			//마우스로 찍은 캐릭터 따라감
			//lpCurPlayer->SetTargetPosi( 0,0 );
			lpCurPlayer->MoveFlag = TRUE;
			lpCurPlayer->Angle.y = GetMouseSelAngle();
		}

		int AttackRange = 0;
		int	AttackResult = 0;

		lpAttackSkill = 0;
		//선택된 마우스 버튼으로 적용 스킬 연결
		switch( SelMouseButton ) {
		case 1:
			if ( sinSkill.pLeftSkill && sinSkill.pLeftSkill->CODE!=SKILL_NORMAL_ATTACK )
				lpAttackSkill = sinSkill.pLeftSkill;
			break;
		case 2:
			if ( sinSkill.pRightSkill && sinSkill.pRightSkill->CODE!=SKILL_NORMAL_ATTACK )
				lpAttackSkill = sinSkill.pRightSkill;
			break;
		}

		//마을에서 공격 스킬 불가
		if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE )
			lpAttackSkill = 0;

		if ( lpCharMsTrace ) {
			if ( lpCharMsTrace->smCharInfo.Life[0]<=0 || 
				(lpCharMsTrace->dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ||
				cTrade.OpenFlag ) {
				//이미 죽었음 / 화면 밖에서 사람짐
				CancelAttack();
			}
			else {
				//if ( !MouseButton[0] ) AttFlag = 0;
				if ( !MouseButton[0] && !MouseButton[1] ) AttFlag = 0;

				if ( lpCurPlayer->smCharInfo.State==smCHAR_STATE_ENEMY ) {
					//주인공 몬스터 스킨
					attackMode = TRUE;
				}
				else {
					if ( PkMode )
						attackMode = TRUE;
					//VRKeyBuff[VK_CONTROL];
				}

				if ( lpCharMsTrace->smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) {
					AttackRange = 130*fONE;							//맨속 공격 거리 
				}
				else
					AttackRange = 50*fONE;							//맨속 공격 거리 

				if ( lpCurPlayer->dwActionItemCode ) {
					AttackRange += lpCurPlayer->AttackToolRange;	//무기 길이 더함
				}

				//원거리 공격 거리
				if ( lpCurPlayer->ShootingMode && lpCharMsTrace->smCharInfo.State ) {
					if ( lpCharMsTrace->smCharInfo.State!=smCHAR_STATE_USER || attackMode )
						AttackRange = lpCurPlayer->smCharInfo.Shooting_Range*fONE;

					//임시 모라이온 지팡이 사정거리
					//if ( lpCurPlayer->smCharInfo.JOB_CODE>=7 ) 
					//	AttackRange = 60*fONE;
				}

				if ( lpCharMsTrace->smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_TOWER_B )
					AttackRange += 40*fONE;	//발할라탑 길이 더함

				attack = lpCharMsTrace->smCharInfo.State;

				if ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_USER ) {
					if ( !attackMode ||
						( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE) )
					attack = 0;
				}

				if ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_ENEMY && lpCharMsTrace->smCharInfo.Brood==smCHAR_MONSTER_USER ) {
					if ( !PkMode )	{
						attack_UserMonster = TRUE;;
						attack = 0;
					}
				}

				if ( lpAttackSkill ) {
					if ( lpAttackSkill->CODE==SKILL_HEALING || lpAttackSkill->CODE==SKILL_ENCHANT_WEAPON || 
						lpAttackSkill->CODE==SKILL_VIRTUAL_LIFE || lpAttackSkill->CODE==SKILL_TRIUMPH_OF_VALHALLA ||
						lpAttackSkill->CODE==SKILL_HOLY_BENEDIC || lpAttackSkill->CODE==SKILL_THIRD_ANIMA )
					{
						if ( attack_UserMonster && lpAttackSkill->CODE==SKILL_HEALING )		//소환몬스터 힐링 가능하도록 처리
							attack_UserMonster = 0;

						skFlag = 1;
					}
					else
						skFlag = 0;

					if ( ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_ENEMY && !attack_UserMonster )  || 
						( PkMode && lpCharMsTrace->smCharInfo.State==smCHAR_STATE_USER ) || skFlag  ) {

						//스킬 적용 거리를 구한다
						cnt = GetSkillDistRange( lpAttackSkill , AttackRange , attack );
						if ( cnt )
							AttackRange = cnt;

						attack = 0;			//스킬은 긴본 공격 오프
					}
				}

				if ( !lpCurPlayer->ShootingFlag && 
					lpCurPlayer->PlayAttackFromPosi( 
							lpCharMsTrace->pX ,
							lpCharMsTrace->pY ,
							lpCharMsTrace->pZ ,
							AttackRange , attack )==TRUE && 
							lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_EAT ) {//&& 
							//!attack_UserMonster ) {
					
					LastAttackDamage = 0;			//최신 공격 데미지 초기화
					AutoMouse_Attack_Count ++;		//오토마우스 감지용 카운터

					if ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_USER ) {
						if ( lpCharMsTrace->dwTradeMsgCode ) {		//개인상점 정보 오픈
							Send_ShowMyShopItem(lpCharMsTrace);
						}
						else {
							EachTradeButton = 1;

#ifdef  __CLANSUBCHIP__
							if ( (cldata.myPosition==101 || cldata.myPosition==104) && !lpCharMsTrace->smCharInfo.ClassClan )
#else
							if ( cldata.myPosition==101 && !lpCharMsTrace->smCharInfo.ClassClan )
#endif
								EachTradeButtonMode = TRUE;						//클랜장이 클랜원 모집
							else
								EachTradeButtonMode = FALSE;					//클랜 모집 메뉴 금지
						}

					}
					else {
						EachTradeButton = 0;
					}

					if ( !lpCharMsTrace->smCharInfo.State ) {
						OpenEachPlayer( lpCharMsTrace );
						DispEachMode = TRUE;
					}

					lpCurPlayer->chrAttackTarget = lpCharMsTrace;
					lpCurPlayer->AttackExp = 0;
				/*
					if ( ((lpCurPlayer->dwActionItemCode^sinWM1)&sinITEM_MASK2)!=0 &&	//마법지팡이 크리티컬 없음
						(rand()%100)<sinGetCritical( lpCharMsTrace->smCharInfo.Level ) ) {

						lpCurPlayer->AttackCritcal = TRUE;			//크리티컬 공격 성공
					}
					else
						lpCurPlayer->AttackCritcal = FALSE;
				*/
					lpCurPlayer->AttackCritcal = FALSE;

					//마을 외에서만 공격 됨
					if ( !attack_UserMonster && 
						( lpCharMsTrace->smCharInfo.State!=smCHAR_STATE_USER ||
						(lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State!=FIELD_STATE_VILLAGE) ) ) {

						AttackResult = TRUE;

						//스킬 사용 공격
						if ( !PlaySkillAttack( lpAttackSkill , lpCharMsTrace ) ) {
							//발사형 무기 메인함수
							if ( attack || lpCharMsTrace->smCharInfo.State!=smCHAR_STATE_USER ) {

								if ( lpCurPlayer->ShootingMode && lpCharMsTrace->smCharInfo.State!=smCHAR_STATE_NPC ) {
									if ( lpCurPlayer->CheckShootingTest(lpCharMsTrace)==TRUE ) {
										//AttackResult = lpCurPlayer->SendTransAttack( lpCharMsTrace, smWsockServer , 0,0, 0 );
										AttackResult =  dm_SendTransDamage( lpCharMsTrace , 0,0 , 0, 0, 
											lpCurPlayer->AttackSkil , TRUE );

									}
									else {
										lpCurPlayer->AttackCritcal = -1;				//빗나감
										lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_STAND );
									}
								}
								else {
									attack_RegState = 0;

									if ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_NPC ) {
										if (sinQuest_ChangeJob2.CODE) {
											//퀘스트 연동
											attack_RegState = (sinQuest_ChangeJob2.CODE<<16);		//퀘스트 코드
											if ( sinQuest_ChangeJob2.CODE==SIN_QUEST_CODE_CHANGEJOB2_NPC_M ||
												sinQuest_ChangeJob2.CODE==SIN_QUEST_CODE_CHANGEJOB2_NPC_D ) {
													//빈병이 없음
													if ( !cInvenTory.SearchItemCode( sinMA1|sin01 ) &&
														!cInvenTory.SearchItemCode( sinQT1|sin04 ) && 
														!cInvenTory.SearchItemCode( sinQT1|sin05 ) )
														attack_RegState|=1;

											}
										}

										//if ( smConfig.DebugMode ) {		//디버그 모드에서만 테스트중
											const DWORD npcSerial = lpCharMsTrace->dwObjectSerial;
											const bool duplicateNpcClick = dwClassDelayNpcSerial==npcSerial &&
												static_cast<std::int32_t>(dwClassDelayTime-dwPlayTime)>0;
											if ( !duplicateNpcClick ) {
												if ( lpCharMsTrace->smCharInfo.wPlayClass[0] ) {
													switch( lpCharMsTrace->smCharInfo.wPlayClass[0] ) {
														//NPC 퀘스트 처리
													case 1001:
														if (lpCurPlayer->smCharInfo.JOB_CODE <= MAX_JOBNUM)
															sinCheckLevelQuest30();
														break;
													case 1002:
														if (IsMorionJob(lpCurPlayer->smCharInfo.JOB_CODE))
															sinCheckLevelQuest30();
														break;
													case 1003:
														if (!IsMorionJob(lpCurPlayer->smCharInfo.JOB_CODE))
															sinCheckLevelQuest55();
														break;
													case 1004:
														if (IsMorionJob(lpCurPlayer->smCharInfo.JOB_CODE))
															sinCheckLevelQuest55_2();
														break;
														case 1005:
															sinCheckLevelQuest70();
															sinCheckLevelQuest80();
															sinCheckLevelQuest85();
															break;
														case 1006:
															sinCheckLevelQuest90();
															break;

														case 1010:
															sinCheckLevelQuest80_2(0);
															break;
														case 1011:
															sinCheckLevelQuest80_2(1);
															break;
														case 1012:
															sinCheckLevelQuest80_2(0);
															sinCheckLevelQuest90_2(0);
															break;
														case 1013:
															sinCheckLevelQuest90_2(1);
															chaQuest.showFuryQuest();
															break;
														case Priston::ChangeJob5Quest::HOSEAN_NPC_CLASS:
															ChangeJob5QuestAtHosean();
															break;
													}

													//Ha퀘스트 NPC 만났을때의 처리
													if ( !cSinHelp.sinGetHelpShowFlag() ) EliteQuestAtNpc( lpCharMsTrace->smCharInfo.wPlayClass[0] );
													HaCheckQuestNpc( lpCharMsTrace->smCharInfo.wPlayClass[0] );

													dwClassDelayNpcSerial = npcSerial;
													dwClassDelayTime = dwPlayTime+500;
												}
											}	
										//}

									}

									//AttackResult = lpCurPlayer->SendTransAttack( lpCharMsTrace, smWsockServer , 0,0, attack_RegState );
									AttackResult =  dm_SendTransDamage( lpCharMsTrace , 0,0 , 0, attack_RegState, 
											lpCurPlayer->AttackSkil , TRUE );

								}

								// 장별 - 스킬 수정
								if ( (AttackResult && lpCurPlayer->WeaponEffect==(sITEMINFO_LIGHTING+1) || AttackResult && lpCurPlayer->WeaponEffect==(sITEMINFO_ICE+1) || AttackResult && lpCurPlayer->WeaponEffect==(sITEMINFO_FIRE+1) )
									&& lpCurPlayer->EnchantEffect_Point>0 && lpCurPlayer->EnchantEffect_Point<=10 ) {
									//라이트닝 속성은 범위 공격 추가
									if ( lpCurPlayer->AttackCritcal>=0 ) {
										//범위형 공격 범위 선정 (원)
										dm_SelectRange( lpCharMsTrace->pX, lpCharMsTrace->pY, lpCharMsTrace->pZ, 50 , TRUE );
										//범위공격 설정후 전송
										dm_SendRangeDamage( lpCharMsTrace->pX, lpCharMsTrace->pY, lpCharMsTrace->pZ, 0 ,0, 0, 0, 0, 
											(SKILL_PLAY_ENCHANT_WEAPON|(lpCurPlayer->EnchantEffect_Point<<8)) );
									}
								}
							}
							if ( !lpAttackSkill && !AttackResult ) {
								lpCurPlayer->AttackCritcal = -1;
							}
							else {
								//데미지에 따른 경험치 상승
								DamageExp( lpCharMsTrace , AttackResult );
							}
						}
					}
					/*
					if ( LastAttackDamage==0 ) {
						lpCurPlayer->AttackCritcal = -1;
					}
					*/
				
					if ( !AttackResult )	lpCurPlayer->AttackCritcal = -1;

					if ( !AttCancel ) {

						lpCurPlayer->MoveFlag = FALSE;
						lpCurPlayer->CriticalLog = lpCurPlayer->AttackCritcal;

						if (lpCharMsTrace && ( lpCharMsTrace->smCharInfo.State==smCHAR_STATE_NPC || lpCharMsTrace->dwTradeMsgCode  ) ) {
							MouseButton[0] = 0;
							MouseButton[1] = 0;
							AttAutoCont = FALSE;
						}

						if( !AttFlag && !AttAutoCont ) {
							MsTraceMode = 0;
							lpCharMsTrace = 0;
						}
					}
				}
				else {
					if ( !lpCharMsTrace->Flag || lpCharMsTrace->MotionInfo->State == CHRMOTION_STATE_DEAD ) {
						lpCharMsTrace = NULL;
						MsTraceMode = 0;
						lpCurPlayer->MoveFlag = FALSE;
						AttAutoCont = FALSE;
					}
				}
			}
		}

		if ( lpMsTraceItem ) {
			if ( lpCurPlayer->PlayAttackFromPosi( 
						lpMsTraceItem->pX ,
						lpMsTraceItem->pY ,
						lpMsTraceItem->pZ ,
						8000 , FALSE )==TRUE ) 
			{
				//lpCurPlayer->SendTransAttack( &chrOtherPlayer[MsTracePlayer], smWsockServer , 0);
				//아이템을 취하려고 함
				smTRANS_ACITON_ITEM		TransActionItem;
				char	szBuff[64];
				int		len;

				TransActionItem.code = smTRANSCODE_PUTITEM;
				TransActionItem.size = sizeof(smTRANS_ACITON_ITEM);

				TransActionItem.x = lpMsTraceItem->pX;
				TransActionItem.y = lpMsTraceItem->pY;
				TransActionItem.z = lpMsTraceItem->pZ;
				TransActionItem.StgArea = lpMsTraceItem->StgArea;


				//임시저장된 아이템 큐에 아이템 대기중인지 검사
				if ( CheckRecvTrnsItemQue()==TRUE ) {

					cnt = 0;

					if ( (lpMsTraceItem->ItemCode&sinITEM_MASK2)==sinCH1 )
					{
						switch( lpMsTraceItem->ItemCode ) 
						{
							case (sinCH1|sin01):
								if ( IsFemaleJob(lpCurPlayer->smCharInfo.JOB_CODE) )
								{
									cMessageBox.ShowMessage(MESSAGE_NOT_PICKUP_MALE);
									cnt = 1;										
								}
								break;
							case (sinCH1|sin02):
								if ( !IsFemaleJob(lpCurPlayer->smCharInfo.JOB_CODE) ) {
										
										cMessageBox.ShowMessage(MESSAGE_NOT_PICKUP_FEMALE);
										cnt = 1;										
									}
								break;
							case (sinCH1|sin03):
							case (sinCH1|sin04):
								//사탕
								if ( IsFemaleJob(lpCurPlayer->smCharInfo.JOB_CODE) ) {
										
										cMessageBox.ShowMessage(MESSAGE_NOT_PICKUP_MALE);
										cnt = 1;
										
									}
								break;


						}
					}

					if ( !cnt ) {
						if ( lpMsTraceItem->ItemCode==(sinGG1|sin01) ) {
							Priston::Text::Copy( szBuff , lpMsTraceItem->szName );
							len = lstrlen( szBuff );
							for(cnt=0;cnt<len;cnt++) {
								if ( szBuff[cnt]<'0' || szBuff[cnt]>'9' ) {
									szBuff[cnt] = 0;
									break;
								}
							}
							cnt = atoi( szBuff );			//이름에서 금액을 얻는다
							if ( cInvenTory.CheckMoneyLimit(cnt)==TRUE ) {
								lpsmSock = GetServerSock(lpMsTraceItem->ServerCode);		//지역서버 소켓을 찾음
								if ( lpsmSock ) {
									lpsmSock->Send2( (char *)&TransActionItem , TransActionItem.size , TRUE );
								}
							}
						}
						else {
							lpsmSock = GetServerSock(lpMsTraceItem->ServerCode);		//지역서버 소켓을 찾음
							if ( lpsmSock ) {
								lpsmSock->Send2( (char *)&TransActionItem , TransActionItem.size , TRUE );
							}
						}
					}
				}

				MsTraceMode = 0;
				lpMsTraceItem = NULL;
				lpCurPlayer->MoveFlag = FALSE;
				MouseButton[0] = 0;
			}
			else {
				if ( !lpMsTraceItem->Flag ) {
					lpMsTraceItem=NULL;
					MsTraceMode = 0;
					lpCurPlayer->MoveFlag = FALSE;
				}
			}
		}


	}
	MsTraceCount++;

	for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag ) {
			chrOtherPlayer[cnt].Main();
			chrOtherPlayer[cnt].EmitTickEffects();
			if ( chrOtherPlayer[cnt].dwTarget ) {
				if ( lpCurPlayer->MotionInfo->State!=CHRMOTION_STATE_DAMAGE && 
					chrOtherPlayer[cnt].MotionInfo->State==CHRMOTION_STATE_ATTACK ) 
//					lpCurPlayer->ChangeMotion( 67 );
					lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_DAMAGE );
			}
		}
	}


#ifdef _WINMODE_DEBUG
	//######################################################################################
	//작 성 자 : 오 영 석
	//if ( smConfig.DebugMode && VRKeyBuff[VK_SHIFT] ) {
	if ( smConfig.DebugMode && VRKeyBuff[VK_SHIFT] && ! VRKeyBuff[VK_CONTROL] ) {	
	//######################################################################################
		if ( VRKeyBuff[VK_F4] ) {
			SetNextPlayerPattern();
			VRKeyBuff[VK_F4] = 0;
		}
		if ( VRKeyBuff[VK_F3] ) {
			SetNextNpcPattern();
			VRKeyBuff[VK_F3] = 0;
		}
	}
#endif
	//DRZ_EDIT (remove for prevent crashing)
	//Check_CodeSafe2();				//프로그램 코드검사

	//필드 미니 맵
	MainFieldMap();

	//파티클 실행
	PlayParticle();
	//동적 광원 메인
	DynLightMain();

	BGMain();		//배경 메인

	//배경음악 메인
	BGM_Main();

	//SoD 메인
	SodScoreMain();


	PlayCounter ++;
	//필드 자동 변경 메인
	FieldMain( lpCurPlayer->pX, 0, lpCurPlayer->pZ );


	int fldSky,fflag;

	int	RainTime = 0x200;		//비오는 시간
	int	RainLength = 60*7;		//7시간
	int	BackSel = 0;

	fldSky = -1;
	fflag = 0;

	if ( (PlayCounter & 0xFF)==0 && lpCurPlayer->dwObjectSerial ) {
/*
				if ( cldata.myPosition==100 || cldata.myPosition==101 ) {
					//클랜 가입원
					lpCurPlayer->smCharInfo.ClassClan = cldata.intClanMark;
				}
				else
					lpCurPlayer->smCharInfo.ClassClan = 0;

				if ( cldata.myPosition )
					InitClanMode = cldata.myPosition;
*/
/*
		if ( !InitClanMode && cldata.myPosition ) {
			//클랜 데이타 입수
			if ( cldata.myPosition==100 || cldata.myPosition==101 ) {
				//클랜 가입원
				lpCurPlayer->smCharInfo.ClassClan = cldata.intClanMark;
				lpCurPlayer->smCharInfo.bUpdateInfo[0]++;
				SendSetObjectSerial( lpCurPlayer->dwObjectSerial );
			}
			InitClanMode = cldata.myPosition;
		}
*/


		if ( dwSoD_ResultTime<dwPlayTime ) {
			//SoD 상황창 떠 있음
			dwSoD_ResultTime = dwPlayTime+12000;		//12초 간격
			if ( cSinHelp.GetSodRankBoxState()==TRUE ) {
				SendCommand_AreaServer( smTRANSCODE_SOD_RESULT2 , 0 , 0 , 0 , 0 );		//SoD 결과 전송 요구
			}
		}

		if ( cldata.myPosition ) {
			if ( lpCurPlayer->smCharInfo.ClassClan!=cldata.intClanMark ) {
#ifdef  __CLANSUBCHIP__				
				if ( cldata.myPosition==100 || cldata.myPosition==101 || cldata.myPosition==104) {
#else
				if ( cldata.myPosition==100 || cldata.myPosition==101 ) {
#endif
					//클랜 가입원
					lpCurPlayer->smCharInfo.ClassClan = cldata.intClanMark;
					lpCurPlayer->dwClanManageBit = cldata.CNFlag;
					lpCurPlayer->smCharInfo.bUpdateInfo[0]++;
					SendUpdateClanInfo();					//서버에 변경된 클랜 정보 보냄

					//SendSetObjectSerial( lpCurPlayer->dwObjectSerial );

					//테스트
					//클랜원 정보 전송용 함수
					//SendClanCommandUser( smWsockDataServer , smTRANSCODE_CLAN_UPDATE  , 0,0, cldata.clanWon , cldata.szRegiD char **szClanUserList , int ClanUserCount )

				}
				else {
					cldata.intClanMark = 0;
					lpCurPlayer->smCharInfo.ClassClan = 0;
					lpCurPlayer->smCharInfo.bUpdateInfo[0]++;
					//SendSetObjectSerial( lpCurPlayer->dwObjectSerial );
					SendUpdateClanInfo();					//서버에 변경된 클랜 정보 보냄
				}
			}
		}


		if ( lpCurPlayer->smCharInfo.wPlayerKilling[0]>0 ) {
			lpCurPlayer->smCharInfo.wPlayerKilling[0]--;
			if ( lpCurPlayer->smCharInfo.wPlayerKilling[0]==0 ) {

				//마을에서 다시 시작
				lpCurPlayer->MoveFlag = FALSE;
				WarpStartField( &x,&z );
				lpCurPlayer->SetPosi( x,0, z ,0,0,0 );
				TraceCameraPosi.x = lpCurPlayer->pX;
				TraceCameraPosi.y = lpCurPlayer->pY;
				TraceCameraPosi.z = lpCurPlayer->pZ;
				TraceTargetPosi.x = lpCurPlayer->pX;
				TraceTargetPosi.y = lpCurPlayer->pY;
				TraceTargetPosi.z = lpCurPlayer->pZ;
				lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_RESTART );		//시작모션
				StartEffect( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ, EFFECT_GAME_START1 );
				SetDynLight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ, 100, 100,100,0, 200 );
				CharPlaySound( lpCurPlayer );

				//바닥 확인
				lpCurPlayer->OnStageField = -1;
				if ( smGameStage[0] ) {
					cnt = smGameStage[0]->GetFloorHeight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ ,lpCurPlayer->BodyModel->heightFixed );
					lpCurPlayer->OnStageField = 0;
					if ( cnt==CLIP_OUT && smGameStage[1] ) {
						lpCurPlayer->OnStageField = 1;
					}
				}
			}
		}


		if ( WeatherMode==0 )
			BackSel = Priston::Game::World::SkyPeriod(static_cast<float>(GetGameTimeOfDayMinutes()));

		//배경음악 바꾸기
		if ( lpCurPlayer->OnStageField>=0 ) {

			if ( StageField[ lpCurPlayer->OnStageField ]->FieldCode==rsSOD_FIELD ) {
				//SOD 필드 하늘설정
				cnt = rsGetSoD_AreaCode( lpCurPlayer->pX , lpCurPlayer->pY, lpCurPlayer->pZ );
				switch( cnt ) {
					case 0:
					case 1:
					case 2:
					case 3:
						fldSky = FIELD_BACKIMAGE_SODNONE;
						break;

					case 4:
						fldSky = FIELD_BACKIMAGE_SODSUN;
						break;
					case 5:
						fldSky = FIELD_BACKIMAGE_SODMOON;
						break;
					case 6:
						fldSky = FIELD_BACKIMAGE_SODSKY;
						break;
				}
				if ( cnt==2 )	
					esPlayEffectBgm( 4 );		//바람의 방
				else
					esPlayEffectBgm( 3 );		//일반 방

				if ( fldSky>=0 ) ChangeSky(fldSky);
			}
			else if ( StageField[ lpCurPlayer->OnStageField ]->FieldCode==BabelPlayField && dwBabelPlayTime>dwPlayTime ) {
				//아이언 바벨 출현
				ChangeSky(FIELD_BACKIMAGE_IRONBOSS);
				esPlayEffectBgm( 11 );		//바벨
			}
			else {
				fldSky = StageField[ lpCurPlayer->OnStageField ]->BackImageCode[BackSel];

				if ( !WeatherMode && fldSky>=0 ) ChangeSky(fldSky);	//ChangeBG(fldSky);

				if ( WeatherMode==0 ) {
					switch( StageField[lpCurPlayer->OnStageField]->State ) {
					//배경 효과음 (바람소리)
					case FIELD_STATE_RUIN:
						esPlayEffectBgm( 3 );
						break;

					case FIELD_STATE_DESERT: 
						esPlayEffectBgm( 4 );
						break;

					case FIELD_STATE_DUNGEON: 
						if ( StageField[lpCurPlayer->OnStageField]->FieldCode<=16 || 
							StageField[lpCurPlayer->OnStageField]->FieldCode==32 ) {
							esPlayEffectBgm( 5 );		//던전
							break;
						}
						if ( StageField[lpCurPlayer->OnStageField]->FieldCode<=23 ) {
							esPlayEffectBgm( 6 );		//신전
							break;
						}
						if ( StageField[lpCurPlayer->OnStageField]->FieldCode<=25 ) {
							esPlayEffectBgm( 7 );		//동굴
							break;
						}
						if ( StageField[lpCurPlayer->OnStageField]->FieldCode<=26 ) {
							esPlayEffectBgm( 8 );		//성전
							break;
						}
						break;


					case FIELD_STATE_FOREST:
						if ( dwGameHour<GAME_HOUR_DAY || dwGameHour>=GAME_HOUR_DARKNESS ) {
							esPlayEffectBgm( 2 );			//밤
						}
						else {
							esPlayEffectBgm( 1 );			//낮
						}
						break;

					case FIELD_STATE_VILLAGE:
						esPlayEffectBgm( 0 );
						break;

					case FIELD_STATE_ROOM:
						esPlayEffectBgm( -1 );
						break;

					case FIELD_STATE_IRON:
						esPlayEffectBgm( 9 );		//아이언
						break;

					case FIELD_STATE_ICE: 
						esPlayEffectBgm( 12 );
						break;

					}
				}
				else
					esPlayEffectBgm( -1 );

				if ( StageField[lpCurPlayer->OnStageField ]->BackMusicCode )
					ChangeBGM( StageField[ lpCurPlayer->OnStageField ]->BackMusicCode );
			}
			AssaParticle_FieldSnow( IsSnowSky( StageField[ lpCurPlayer->OnStageField ]->BackImageCode[BackSel] ) );
				
		}
	}

	if ( (PlayCounter&0x3)==0 ) {
		//밤 낮의 변화
		if ( StageField[lpCurPlayer->OnStageField]->State!=FIELD_STATE_ROOM &&
		(dwGameHour<GAME_HOUR_DAY || dwGameHour>=GAME_HOUR_DARKNESS || 
			StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_DUNGEON) )
		{
			NightDayTime = 1;
		}
		else
		{
			NightDayTime = 0;
		}
				
		if(!UpdateSkyLighting(GetInterpolatedGameTimeOfDayMinutes()))
		{
			cnt = DarkLight;
			if( DarkLevel < cnt)
				DarkLevel++;
			if( DarkLevel > cnt)
				DarkLevel--;

			if ( (PlayCounter&0x7)==0 ) {
				if ( BackColor_mR<BackColor_R ) BackColor_R--;
				if ( BackColor_mR>BackColor_R ) BackColor_R++;

				if ( BackColor_mG<BackColor_G ) BackColor_G--;
				if ( BackColor_mG>BackColor_G ) BackColor_G++;

				if ( BackColor_mB<BackColor_B ) BackColor_B--;
				if ( BackColor_mB>BackColor_B ) BackColor_B++;
			}
		}

if ( smConfig.DebugMode ) {
			if ( DarkLevel_Fix ) DarkLevel = DarkLevel_Fix;
		}
/*
		if ( VRKeyBuff['9'] ) {
			BackColor_mR = 20;
			BackColor_mG = -10;
			BackColor_mB = -10;
			DarkLevel = 220;
		}

		if ( VRKeyBuff['8'] ) {
			BackColor_mR = 20;
			BackColor_mG = 20;
			BackColor_mB = -20;
			DarkLevel = 0;
		}

		if ( VRKeyBuff['7'] ) {
			BackColor_mR = 0;
			BackColor_mG = 0;
			BackColor_mB = 0;
		}
*/

		//날씨 조절 카운터
		if ((PlayCounter&0xFF)==0) {
/*
			dwMod = GetModuleCheckSum( "wsock32.dll" );
			if ( dwLastModuleChk && dwLastModuleChk!=dwMod ) {
				dwLastModuleChk = dwMod;
			}
			dwLastModuleChk = dwMod;
*/
			//공격 마크 보안 카운터 얻기
			Ptect_GetAttackCount();

			if ( (PlayCounter&0xFFF)==0 ) {
				//인벤토리 아이템 포지션 정보 보내기
				if ( (PlayCounter&0x3FFF)==0 )
					SendUsingItemListToServer2();
				else
					SendUsingItemListToServer();
			}

			//비오는 설정 일단 금지 (차후에 다시)

			// pluto 해외 비
			if( smConfig.WeatherSwitch )
			{
				cnt = dwGameWorldTime&0x1FFF;//4000

				if ( cnt>RainTime && cnt<(RainTime+RainLength) ) {
					if ( cnt>RainTime+60 && cnt<(RainTime+RainLength-60) ) {
						if ( WeatherMode!=2 && FieldTakesWeather( lpCurPlayer->OnStageField ) ) {

							PlayWav( 1 , 1 , 400 , 2205 );
							WeatherMode = 2;	//날씨 비옴
							ChangeSky(0);	//ChangeBG(0);			//흐린 하늘
						}
					}
					else {
						switch(WeatherMode) {
						case 0:
							ChangeSky(0);	//ChangeBG(0);			//흐린 하늘
							break;
						case 2:
							StopWav( 1 );
							break;
						}

						WeatherMode = 1;		//날씨 흐림
					}
				}
				else
					WeatherMode = 0;		//날씨 맑음
			}


			if ( lpCurPlayer->smCharInfo.dwEventTime_T ) {
				if ( GetPlayTime_T()>lpCurPlayer->smCharInfo.dwEventTime_T ) {
					//커진 머리를 정상으로 돌려준다
					ChangeBigHeadMode( 0 , 0 );
					StartSkill( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ, 0,0,0, SKILL_UP1 );
					SkillPlaySound( SKILL_SOUND_LEARN , lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ );			//스킬 효과음

					//갑옷 모양 바꾸기
					cnt = PlayerArmor;
					PlayerArmor = -1;
					SetPlayerArmor( cnt );

					cInvenTory.IncreViewDamage ( 0 );			//가상 데미지 초기화

					if ( RestartPlayCount<350 ) RestartPlayCount=350;		//잠시동안 무적 (3초)
				}
			}

			/////////////////////// 자동 게임 저장 ////////////////////////
			if ( rsRecorder.dwNextRecordTime<dwPlayTime ) {

				if ( GetSaveResult()==TRUE ) {
					//게임을 저장
					SaveGameData();
					//Check_CodeSafe2();			//코드보호
				}
			}
			if ( rsRecorder.dwRecordTime && (rsRecorder.dwRecordTime+1000*8)<dwPlayTime ) {
#ifdef _WINMODE_DEBUG
				if ( smConfig.DebugMode ) AddChatBuff( "SaveGame TimeOut / Retry SaveGame" );
#endif
				RecordFailCount++;
				//저장 시간 초과
				rsRecorder.dwRecordTime = 0;
				//게임을 저장 재시도
				SaveGameData();
			}

			//6회 이상 저장 실패
			if ( !DisconnectFlag && RecordFailCount>=6 ) {
				//연속 저장 실패 오류 서버에 알림
				SendSetHackUser2( 2700 , RecordFailCount );
				DisconnectFlag = dwPlayTime;
#ifdef _WINMODE_DEBUG
				if ( smConfig.DebugMode ) AddChatBuff( "SaveGame Failed over times" );
#endif
			}

			//반디불 
			if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_FOREST &&
				 ( dwGameHour<GAME_HOUR_DAY || dwGameHour>=GAME_HOUR_DARKNESS ) && (PlayCounter&0x1FF)==0 ) {

				if ( ((dwPlayTime>>3)&1)==0 ) {
					StartEffect( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ , EFFECT_BANDI1 );
				}
			}
		}

/*
		if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->FieldCode==13 ) {
			//물체 거리에 따른 사운드
			esPlayObjectSound( 5 , -15385*fONE, 100*fONE , -24949*fONE );
		}
		else {
			esPlayObjectSound( -1 , 0,0,0 );
		}
*/
		if ( lpCurPlayer->OnStageField>=0 ) {
			//배경 효과음 연주 ( 주기적 호출 )
			StageField[lpCurPlayer->OnStageField]->PlayAmbient();
		}
		else {
			if ( ResetLastVolumeDist()>800 ) {
				esPlayObjectSound2( -1 , 0,0,0,0 );
			}
		}

/*
			cnt = 0;
			//물체 거리에 따른 사운드
			esPlayObjectSound2( 0 , 128, -15385*fONE, 100*fONE , -24949*fONE );
			esPlayObjectSound2( 1 , 128, -14047*fONE, 100*fONE , -25762*fONE );
			//cnt += esPlayObjectSound2( 1 , -15385*fONE, 100*fONE , -24949*fONE , 0 );

		}

		if ( ResetLastVolumeDist()>800 ) {
			esPlayObjectSound2( -1 , 0,0,0,0 );
		}
*/
	}
/*
*/


	dsMenuCursorPos( &pCursorPos , 4 );
	//파티 메뉴 메인
	MainInterfaceParty();
	dsMenuCursorPos( &pCursorPos , 0 );


	//워프 필드 검사
	if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ] ) {
		StageField[ lpCurPlayer->OnStageField ]->CheckWarpGate( lpCurPlayer->pX , lpCurPlayer->pY , lpCurPlayer->pZ );
	}

	if ( RestartPlayCount>0 ) RestartPlayCount--;


	if ( (PlayCounter&0xFFF)==0 ) {
		//1분 마다 실행
		 //크랙을 다시 찾는다
		//캐릭터 정보 인증 확인
		CheckCharForm();

#ifdef _WINMODE_DEBUG
		if ( smConfig.DebugMode ) AddChatBuff( "1Min." );
#endif

		//주인공 캐릭터 포인터 변경
		if ( !lpCurPlayer->HoSkillCode && !lpCurPlayer->dwDispAppSkill ) {

			if ( !dwRotPlayDelayTime || dwRotPlayDelayTime<dwPlayTime ) {
				smCHAR	*lpTempChar;
				smCHAR	*lpOldChar;

				lpOldChar = lpCurPlayer;

				lpTempChar =  SelectRotPlayer( lpCurPlayer );
				if ( lpTempChar ) {
					lpCurPlayer = lpTempChar;
					sinChar = &lpCurPlayer->smCharInfo;

					//변경된 포인터 보정
					for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
						if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].chrAttackTarget==lpOldChar)
							chrOtherPlayer[cnt].chrAttackTarget=lpCurPlayer;
					}

				}
			}
		}
		else {
			dwRotPlayDelayTime = dwPlayTime+30*1000;			//30초 이후에 변경 가능하도록 설정
		}
/*
		if (  (PlayCounter&0x3FFF)==0 && (dwDebugBack^dwDebugXor)!=0 ) {
			//서버에 관리자 모드 설정 확인
			SendAdminMode2( dwDebugBack^dwDebugXor );
		}
*/
		if (  (PlayCounter&0x3FFF)==0 && smConfig.DebugMode ) {
			//서버에 관리자 모드 설정 확인
			SendAdminMode2( smConfig.DebugMode );
		}

		//에너지 그래프 오류 첵크
		CheckEnergyGraphError();
	}

	//예약 이펙트 실행
	TimeEffectMain();
	//에너지 그래프의 오류 첵크
	CheckEnergyGraph();

	//sinSetLife(500);



	//동료 회복 실행
	if ( dwPartyPosionTime && dwPartyPosionTime<dwPlayTime ) {
		//이미 예약중
		LaunchPartyPostion();
	}

	//cInvenTory.HackCharStateCheck(sinChar,&sinCharDisplay);

	if ( (PlayCounter&0x1FF)==0 ) {
		//인벤토리 아이템 코드 확인
		//CheckInvenItemCode();
		//에너지 그래프 오류 첵크
		CheckEnergyGraphError();
		//인벤토리 돈 검사
		//CheckInvenMoney();
/*
//오토 마우스 감지용
DWORD	AutoMouse_LastCheckTime = 0;
DWORD	AutoMouse_StartCheckTime = 0;
int		AutoMouse_WM_Count = 0;
int		AutoMouse_Attack_Count = 0;
*/
		//오토 마우스 감지
		if ( AutoMouse_StartCheckTime ) {
			if ( (AutoMouse_StartCheckTime+30000)<dwPlayTime ) {

				if ( AutoMouse_Distance>20000 && AutoMouse_Attack_Count>20 && AutoMouse_WM_Count>110 && (AutoMouse_LastCheckTime+30*60*1000)<dwPlayTime ) {
					AutoMouse_LastCheckTime = dwPlayTime;
					//신고
					SendSetHackUser2( 8100 , AutoMouse_WM_Count );
					if ( smConfig.DebugMode ) AddChatBuff( ">Warning AutoMouse" , 0 );
				}
				/*
				if ( smConfig.DebugMode ) {
					char szBuff[256];
					wsprintf( szBuff , "CM : Distance( %d ) Target( %d ) WM( %d )" ,
						AutoMouse_Distance , AutoMouse_Attack_Count , AutoMouse_WM_Count );
					AddChatBuff( szBuff );
				}
				*/

				AutoMouse_StartCheckTime = dwPlayTime;
				AutoMouse_WM_Count = 0;
				AutoMouse_Distance = 0;
				AutoMouse_Attack_Count = 0;
			}
		}
		else {
			AutoMouse_StartCheckTime = dwPlayTime;
			AutoMouse_WM_Count = 0;
			AutoMouse_Distance = 0;
			AutoMouse_Attack_Count = 0;
		}


	}

	HackTrap_CheckOpenFlag();			//핵툴 체크용 NPC오픈플렉 검사

#ifdef _TEST_SERVER
	//치트 시물레이션
	if ( smConfig.DebugMode && VRKeyBuff[VK_CONTROL] && VRKeyBuff['N'] && sinGetKeyClick('M' ) ) {
		/*
		sinPlusMoney( 2101234532 );
		//lpCurPlayer->smCharInfo.szName[0] = 0;
		lpCurPlayer->smCharInfo.Level = 2;
		ReformCharForm();
		*/
		/*
		if ( MouseItem.Flag ) {
			MouseItem.sItemInfo.PotionCount = 200;
		}
		*/

		if ( !ParkPlaying )
			Play_ParkPlayer( "mms://hapkido.re.kr/hapkido/8833/movie_158.asf" , 200,200, 300,300 , 150 );
		else
			Stop_ParkPlayer();

	}
#endif

	return TRUE;
}

extern int BGMatNum[2];
extern int RestoreTexFlag;
extern POINT	pCursorPos;


//마우스로 찍은 플레이어로의 각도를 구해준다
int GetMouseSelAngle( )
{
	int x1,x2,z1,z2;

	if ( lpCharMsTrace ) {
		x1 = lpCurPlayer->pX>>FLOATNS;
		z1 = lpCurPlayer->pZ>>FLOATNS;

		x2 = lpCharMsTrace->pX>>FLOATNS;
		z2 = lpCharMsTrace->pZ>>FLOATNS;
	
		return GetRadian2D( x1 ,z1, x2, z2 );
	}

	if ( lpMsTraceItem ) {
		x1 = lpCurPlayer->pX>>FLOATNS;
		z1 = lpCurPlayer->pZ>>FLOATNS;

		x2 = lpMsTraceItem->pX>>FLOATNS;
		z2 = lpMsTraceItem->pZ>>FLOATNS;
	
		return GetRadian2D( x1 ,z1, x2, z2 );
	}

	return -1;
}

//2명의 플레이어의 각도를 구해준다
int GetCharAngle( smCHAR *lpChar1 , smCHAR *lpChar2 )
{
	int x1,x2,z1,z2;

		x1 = lpChar1->pX>>FLOATNS;
		z1 = lpChar1->pZ>>FLOATNS;

		x2 = lpChar2->pX>>FLOATNS;
		z2 = lpChar2->pZ>>FLOATNS;
	
		return GetRadian2D( x1 ,z1, x2, z2 );
}


int testframe = 0;
int	LastRendSucessCount = 0;			//최근 렌더링 성공한 캐릭터 수
int	DispCharLimitMode = 0;				//0-전체 표시 1-근방만 표시

#define	DISP_CHAR_LIMIT			20
#define	DISP_CHAR_LIMIT_MAX		30
#define	DISP_CHAR_NEAR_DIST		( (10*64)*(10*64) )

int DrawPat3D( int x, int y, int z, int ax, int ay, int az )
{
//	POINT3D cp , ca;
//	POINT3D pp , pa;

	int cnt;
	int SelZ;
	int sez;
	RECT	rect;
	RECT	SelRect;
	POINT	SelPos;
	RECT	*lpRect;
//	POINT	Pos;
	smCHAR	*lpSelChar;
	scITEM	*lpItem;
	int		dx,dz;
	int		pow;

	POINT	sPos;
	int		RendSucessCount;			//렌더링 성공 캐릭터 카운터
	int		DispFlag;
	int		r,g,b;
	DWORD	dwDispAppSKill;


	dwDispAppSKill = lpCurPlayer->dwDispAppSkill;		//스킬 상태
	lpCurPlayer->dwDispAppSkill = 0;

	for(cnt=0;cnt<10;cnt++) {
		if ( ContinueSkill[cnt].Flag ) {
			switch( ContinueSkill[cnt].CODE ) {
			case SKILL_EXTREME_SHIELD:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_EXTREME_SHIELD;
				break;

			case SKILL_PHYSICAL_ABSORB:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
				break;

			case SKILL_AUTOMATION:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_AUTOMATION;
				break;

			case SKILL_MAXIMIZE:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_AUTOMATION;
				break;

			case SKILL_CRITICAL_HIT:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_ANGER;
				break;

			case SKILL_HOLY_BODY:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_HOLY_BODY;
				DispApp_SkillPoint = ContinueSkill[cnt].Point;
				break;

			case SKILL_AMPLIFIED:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_PHYSICAL_ABSORB;
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_HOLY_BODY;
				break;

			case SKILL_ZENITH:
			case SKILL_THIRD_ANIMA:
				lpCurPlayer->dwDispAppSkill |= SKILL_APPMASK_ANGER;
				break;

			case SKILL_SPARK_SHIELD:
			case SKILL_DIVINE_INHALATION:
				lpCurPlayer->dwDispAppSkill |=  SKILL_APPMASK_SPARK_SHIELD;
				break;

			case SKILL_GODLY_SHIELD:		//가들리 쉴드
			case SKILL_FROST_JAVELIN:		//프로스트 제블린 과 겸용
			case SKILL_SUMMON_RAMIEL:
			case SKILL_SUMMON_MUSPELL:		//서몬부스펠 과 겸용
				lpCurPlayer->dwDispAppSkill |=  SKILL_APPMASK_GODLY_SHIELD;
				break;
			}
		}
	}

	//피지컬  사운드 오프
	if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_PHYSICAL_ABSORB)==0 && (dwDispAppSKill&SKILL_APPMASK_PHYSICAL_ABSORB)!=0 ) {
		SkillStopSound(SKILL_SOUND_PHYSICAL_ABSORB3);
	}
	//맥시마이즈 또느 오토매이션  사운드 오프
	if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_AUTOMATION)==0 && (dwDispAppSKill&SKILL_APPMASK_AUTOMATION)!=0 ) {
		SkillStopSound(SKILL_SOUND_SKILL_AUTOMATION3);
	}
	//홀리바디 사운드 오프
	if ( (lpCurPlayer->dwDispAppSkill&SKILL_APPMASK_HOLY_BODY)==0 && (dwDispAppSKill&SKILL_APPMASK_HOLY_BODY)!=0 ) {
		SkillStopSound(SKILL_SOUND_PHYSICAL_ABSORB3);
	}



	/*
				AttackAnger+=2;
				if ( AttackAnger>100 ) AttackAnger=100;
	*/


	SelZ = 65536*16384;

	Priston::Render::projectedGeometry.SetCameraPosi( x, y, z, x, ay, az );
	if ( smGameStage[0] ) 
		SetStageDynLight(smGameStage[0] , x,y,z );
	if ( smGameStage[1] ) 
		SetStageDynLight(smGameStage[1] , x,y,z );


	// 캐릭터에 사용할 카메라 위치를 설정한다
	smCHAR_SetCameraPosi( x,y,z, ax,ay,az );
	EvaluateShownActors();
	if ( !DebugPlayer )	{

		cnt = RestartPlayCount;
		if ( lpCurPlayer->PlayInvincible>0 ) cnt = lpCurPlayer->PlayInvincible;

		if ( cnt && (cnt&0x10)==0 ) {
			r = Priston::Render::projectedGeometry.Color_R;
			g = Priston::Render::projectedGeometry.Color_G;
			b = Priston::Render::projectedGeometry.Color_B;

			Priston::Render::projectedGeometry.Color_R += 80;
			Priston::Render::projectedGeometry.Color_B += 80;
			//smRender.Color_B += 80;


			lpCurPlayer->Draw();

			Priston::Render::projectedGeometry.Color_R = r;
			Priston::Render::projectedGeometry.Color_G = g;
			Priston::Render::projectedGeometry.Color_B = b;

		}
		else {
			if ( lpCurPlayer->PlayVanish<=0 ) lpCurPlayer->Draw();
		}

		//플레이어 클랜 마스터 확인
		if ( rsBlessCastle.dwMasterClan && lpCurPlayer->smCharInfo.ClassClan )
			SetClanMaster_Player( rsBlessCastle.dwMasterClan );

	}

		lpSelChar = 0;
		RendSucessCount = 0;

		for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
			if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].DisplayAlpha==0 ) {

				DispFlag = TRUE;

				if ( DispCharLimitMode ) {
					//최근 그려진 캐릭터수가 많은 경우 멀리 있는 캐릭터 출력 중지시킴
					dx = (lpCurPlayer->pX-chrOtherPlayer[cnt].pX)>>FLOATNS;
					dz = (lpCurPlayer->pZ-chrOtherPlayer[cnt].pZ)>>FLOATNS;
					if ( (dx*dx+dz*dz)>DISP_CHAR_NEAR_DIST ) DispFlag = FALSE;
				}

				if ( DispFlag ) {

					r = Priston::Render::projectedGeometry.Color_R;
					g = Priston::Render::projectedGeometry.Color_G;
					b = Priston::Render::projectedGeometry.Color_B;

					//스카우트호크
					if ( lpCurPlayer->HoSkillCode && chrOtherPlayer[cnt].smCharInfo.Life[0] ) {
						switch( lpCurPlayer->HoSkillCode ) {
						case SKILL_SCOUT_HAWK:
							pow = GetSkillPower( lpCurPlayer , &chrOtherPlayer[cnt] , 0,0,0 );
							if ( pow ) {
//								chrOtherPlayer[cnt].AttackAnger = 100;
								//if ( (dwPlayTime&0x20)==0 ) {
									pow = DarkLevel>>2;
									Priston::Render::projectedGeometry.Color_R += 40+pow;
									Priston::Render::projectedGeometry.Color_G += 40+pow;
									Priston::Render::projectedGeometry.Color_B += 100+pow;
								//}
							}
							break;
						}
					}

					if ( lpCharSelPlayer && lpCharSelPlayer==&chrOtherPlayer[cnt] ) {
						//######################################################################################
						// 작 성 자 : 오 영 석						
						DWORD OutLineColor;
						switch( lpCharSelPlayer->smCharInfo.State )
						{
						case smCHAR_STATE_USER:
							OutLineColor = RGBA_MAKE( 255, 255, 255, 255 );
							break;

						case smCHAR_STATE_NPC:
							OutLineColor = RGBA_MAKE( 0, 255, 100, 255 );
							break;

						default:
							OutLineColor = RGBA_MAKE( 255, 30, 0, 255 );
							break;
						}

						int ix = (lpCharSelPlayer->pX - smCHAR_CameraX) >> FLOATNS;
						int iy = (lpCharSelPlayer->pY - smCHAR_CameraY) >> FLOATNS;
						int iz = (lpCharSelPlayer->pZ - smCHAR_CameraZ) >> FLOATNS;
						
						int Dist = (int)sqrt(ix*ix + iy*iy + iz*iz);
						Priston::Render::projectedGeometry.SetD3D_OutLine( 1, Dist, 1.4f, 0, OutLineColor );
						//######################################################################################

					}

					if ( !chrOtherPlayer[cnt].RenderLatter && chrOtherPlayer[cnt].AttackIce==0 && chrOtherPlayer[cnt].RendAlpha==0 && chrOtherPlayer[cnt].PlayVanish<=0 )  {
						//( chrOtherPlayer[cnt].RendAlpha==0 || chrOtherPlayer[cnt].MotionInfo->State>=0x100 ))  {

						if ( chrOtherPlayer[cnt].PlayInvincible && (chrOtherPlayer[cnt].PlayInvincible&0x10)==0 ) {		//무적 카운트
							Priston::Render::projectedGeometry.Color_R += 80;
							Priston::Render::projectedGeometry.Color_B += 80;
						}

						chrOtherPlayer[cnt].Draw();
					}
					else {
						chrOtherPlayer[cnt].VirtualDraw();
					}

					Priston::Render::projectedGeometry.Color_R = r;
					Priston::Render::projectedGeometry.Color_G = g;
					Priston::Render::projectedGeometry.Color_B = b;

					//######################################################################################
					// 작 성 자 : 오 영 석
					Priston::Render::projectedGeometry.SetD3D_OutLine( 0 );
					//######################################################################################

					if ( chrOtherPlayer[cnt].RendSucess ) {

						RendSucessCount++;

						sez = chrOtherPlayer[cnt].RendPoint.z;
						lpRect = &chrOtherPlayer[cnt].RendRect2D;

						if ( chrOtherPlayer[cnt].smCharInfo.Life[0]>0 && sez>(96*fONE) && sez<SelZ && 
							lpRect->left<pCursorPos.x && lpRect->right>pCursorPos.x &&
							lpRect->top<pCursorPos.y && lpRect->bottom>pCursorPos.y ) {
	
							SelZ = sez;
							lpSelChar = &chrOtherPlayer[cnt];
						}
					}
				}
				else {
					chrOtherPlayer[cnt].RendSucess = FALSE;
					RendSucessCount++;
				}
			}
		}


		LastRendSucessCount = RendSucessCount;

		//화면 표시 캐릭터 모드 조절
		if ( DispCharLimitMode ) {
			if ( RendSucessCount<DISP_CHAR_LIMIT )
				DispCharLimitMode = FALSE;
		}
		else {
			if ( RendSucessCount>DISP_CHAR_LIMIT_MAX )
				DispCharLimitMode = TRUE;
		}

		if ( VRKeyBuff['A'] ) {
			lpSelChar = 0;
			SelZ = 65536*16384;
		}


		lpItem = 0; 

		for(cnt=0;cnt<DISP_ITEM_MAX;cnt++) {
			if ( scItems[cnt].Flag ) {
				if ( scItems[cnt].ItemCode!=0 || DisplayDebug ) {
				scItems[cnt].Draw();

				Priston::Render::projectedGeometry.SetCameraPosi( x,y,z,ax,ay,az );

					sez = Priston::Render::projectedGeometry.GetRect2D( scItems[cnt].pX , scItems[cnt].pY+(16*fONE) ,  scItems[cnt].pZ ,
						32*fONE , 32*fONE , &rect , &sPos );

					scItems[cnt].RendPoint.x = sPos.x;
					scItems[cnt].RendPoint.y = sPos.y;
					scItems[cnt].RendPoint.z = sez;

					if ( sez>0 && sez<SelZ && 
						rect.left<pCursorPos.x && rect.right>pCursorPos.x &&
						rect.top<pCursorPos.y && rect.bottom>pCursorPos.y ) {
	
						SelZ = sez;
						lpItem = &scItems[cnt];
						memcpy( &SelRect , &rect , sizeof( RECT ) );
						memcpy( &SelPos , &sPos , sizeof( POINT ) );				
					}
				}

			}
		}

		if ( lpSelChar ) {
			lpCharSelPlayer = lpSelChar;
			lpItem = 0;
		}
		else
			lpCharSelPlayer = 0;

		if ( lpItem ) {
			lpSelItem = lpItem;
			memcpy( &MsSelRect , &SelRect , sizeof( RECT ) );
			memcpy( &MsSelPos , &SelPos , sizeof( POINT ) );
		}
		else
			lpSelItem = 0;

	////////// 마우스 커서 모양 설정 /////////

	if ( cShop.OpenFlag || cCharShop.OpenFlag ) {

		lpCharSelPlayer = 0;
		lpSelItem = 0;

		if ( CursorClass==SIN_CURSOR_ATTACK  ||
			CursorClass==SIN_CURSOR_TALK  ||
			CursorClass==SIN_CURSOR_GETITEM2  ||
			CursorClass==SIN_CURSOR_GETITEM1 ) {

			CursorClass = 1;
		}
		return TRUE;
	}

	if ( MouseItem.Flag ) {
		CursorClass = 0;
	}
	else {
		CursorClass = 1;

		if (lpCharSelPlayer) {
			switch(lpCharSelPlayer->smCharInfo.State) {
			case smCHAR_STATE_ENEMY:
				//if ( (dwPlayTime&0x200)==0 )
					CursorClass = SIN_CURSOR_ATTACK;
				break;
			case smCHAR_STATE_USER:
				break;
			case smCHAR_STATE_NPC:
				CursorClass = SIN_CURSOR_TALK;
				break;
			}
		}

		if ( lpSelItem ) {
			if ( MouseButton[0] )
				CursorClass = SIN_CURSOR_GETITEM2;
			else
				CursorClass = SIN_CURSOR_GETITEM1;
		}
	}

	return TRUE;
}

int DrawPat3D_Alpha()
{
	int cnt;
	int DispFlag;
	int dx,dz;
	int ap;
	int	RendFalg;
	int BackFrame;
	int cnt2;


	//배니쉬사용 반투명 처리
	if ( lpCurPlayer->PlayVanish>0 ) {
		ap = lpCurPlayer->DisplayAlpha;		//임시알파 백업
		lpCurPlayer->DisplayAlpha = -160;

		if ( lpCurPlayer->PlayVague ) {
			SetItem2PassTexture( 8 , smTEXSTATE_FS_SCROLL5 );
			lpCurPlayer->DisplayAlpha = -60;
		}
		lpCurPlayer->Draw();

		SetItem2PassTexture( -1 );
		lpCurPlayer->DisplayAlpha = ap;
	}
	//쉐도우 마스터 잔상
	if ( ( lpCurPlayer->AttackSkil&0xFF )==SKILL_PLAY_SHADOW_MASTER && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_SKILL ) {
		ap = lpCurPlayer->DisplayAlpha;		//임시알파 백업
		BackFrame = lpCurPlayer->frame;
		lpCurPlayer->DisplayAlpha = -140;
		for(cnt2=0;cnt2<6;cnt2++) {
			lpCurPlayer->frame-=160*2;
			if ( lpCurPlayer->frame>(lpCurPlayer->MotionInfo->StartFrame*160) ) {
				lpCurPlayer->Draw();
			}
			lpCurPlayer->DisplayAlpha-=20;
		}
		lpCurPlayer->frame = BackFrame;
		lpCurPlayer->DisplayAlpha = ap;
	}

	for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag ) {
			RendFalg = 0;
			if ( chrOtherPlayer[cnt].DisplayAlpha!=0 || chrOtherPlayer[cnt].RendAlpha!=0 || chrOtherPlayer[cnt].AttackIce!=0 || chrOtherPlayer[cnt].RenderLatter || chrOtherPlayer[cnt].PlayVanish )  {
				DispFlag = TRUE;

				if ( DispCharLimitMode && chrOtherPlayer[cnt].AttackIce==0 ) {
					//최근 그려진 캐릭터수가 많은 경우 멀리 있는 캐릭터 출력 중지시킴
					dx = (lpCurPlayer->pX-chrOtherPlayer[cnt].pX)>>FLOATNS;
					dz = (lpCurPlayer->pZ-chrOtherPlayer[cnt].pZ)>>FLOATNS;
					if ( (dx*dx+dz*dz)>DISP_CHAR_NEAR_DIST ) DispFlag = FALSE;
				}

				if ( chrOtherPlayer[cnt].PlayVanish>0 && lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->FieldCode==rsCASTLE_FIELD ) {
					//공성필드에서의 배니시
					if ( lpCharSelPlayer!=&chrOtherPlayer[cnt] ) {
						dx = (lpCurPlayer->pX-chrOtherPlayer[cnt].pX)>>FLOATNS;
						dz = (lpCurPlayer->pZ-chrOtherPlayer[cnt].pZ)>>FLOATNS;
						if ( (dx*dx+dz*dz)>DIST_TRANSLEVEL_NEAR ) DispFlag = FALSE;
					}
				}

				if ( DispFlag ) {
					//######################################################################################
					// 작 성 자 : 오 영 석
					if( lpCharSelPlayer && lpCharSelPlayer == &chrOtherPlayer[cnt] )
					{
						DWORD OutLineColor;
						switch( lpCharSelPlayer->smCharInfo.State )
						{
						case smCHAR_STATE_USER:
							OutLineColor = RGBA_MAKE( 255, 255, 255, 255 );
							break;

						case smCHAR_STATE_NPC:
							OutLineColor = RGBA_MAKE( 0, 255, 100, 255 );
							break;

						default:
							OutLineColor = RGBA_MAKE( 255, 30, 0, 255 );
							break;
						}

						int ix = (lpCharSelPlayer->pX - smCHAR_CameraX) >> FLOATNS;
						int iy = (lpCharSelPlayer->pY - smCHAR_CameraY) >> FLOATNS;
						int iz = (lpCharSelPlayer->pZ - smCHAR_CameraZ) >> FLOATNS;
						
						int Dist = (int)sqrt(ix*ix + iy*iy + iz*iz);
                        Priston::Render::projectedGeometry.SetD3D_OutLine( 1, Dist, 1.4f, 0, OutLineColor );
					}
					//######################################################################################

					ap = chrOtherPlayer[cnt].DisplayAlpha;		//임시알파 백업

					if ( chrOtherPlayer[cnt].PlayVanish>0 ) {
						chrOtherPlayer[cnt].DisplayAlpha=-160;	//배니쉬 반투명처리
						if ( chrOtherPlayer[cnt].PlayVague ) SetItem2PassTexture( 8 , smTEXSTATE_FS_SCROLL5 );
					}

					if ( chrOtherPlayer[cnt].RendAlpha && ap>chrOtherPlayer[cnt].RendAlpha ) {
						//if ( chrOtherPlayer[cnt].MotionInfo->State<0x100 || chrOtherPlayer[cnt].AttackIce!=0 ) {
							chrOtherPlayer[cnt].DisplayAlpha = chrOtherPlayer[cnt].RendAlpha;	//원래 알파 캐릭인 경우

							if ( chrOtherPlayer[cnt].MotionInfo->State>=0x100 && 
								( chrOtherPlayer[cnt].smCharInfo.dwCharSoundCode==snCHAR_SOUND_ILLUSIONKNIGHT || chrOtherPlayer[cnt].PlayVanish>0 ) ) {
									chrOtherPlayer[cnt].DisplayAlpha = ap;
								}

							chrOtherPlayer[cnt].Draw();
							chrOtherPlayer[cnt].DisplayAlpha = ap;		//임시알파 복구
						//}
					}
					else {
						chrOtherPlayer[cnt].Draw();
					}
					RendFalg ++;

					SetItem2PassTexture( -1 );
					chrOtherPlayer[cnt].DisplayAlpha = ap;
					//######################################################################################
					// 작 성 자 : 오 영 석
					Priston::Render::projectedGeometry.SetD3D_OutLine( 0 );
					//######################################################################################

				}
			}

			if ( RendFalg==0 ) {
				if ( ( chrOtherPlayer[cnt].AttackSkil&0xFF )==SKILL_PLAY_SHADOW_MASTER && chrOtherPlayer[cnt].MotionInfo->State==CHRMOTION_STATE_SKILL ) {
					ap = chrOtherPlayer[cnt].DisplayAlpha;		//임시알파 백업
					BackFrame = chrOtherPlayer[cnt].frame;
					chrOtherPlayer[cnt].DisplayAlpha = -160;
					for(cnt2=0;cnt2<4;cnt2++) {
						chrOtherPlayer[cnt].frame-=160*4;
						if ( chrOtherPlayer[cnt].frame>(chrOtherPlayer[cnt].MotionInfo->StartFrame*160) ) {
							chrOtherPlayer[cnt].Draw();
						}
					}
					chrOtherPlayer[cnt].frame = BackFrame;
					chrOtherPlayer[cnt].DisplayAlpha = ap;
				}
			}
		}
	}

	return TRUE;
}

//그림자 그리기
int DrawPatShadow(int x, int y, int z, int ax, int ay, int az )
{
	int cnt;

	smCHAR_SetCameraPosi( x,y,z, ax,ay,az );
//	AddDepthZ = -6;



	cnt = 0;
	const bool drawProjectedShadow = !renderDevice.DirectionalShadowsActive();

	lpCurPlayer->DrawShadow(drawProjectedShadow);

	//######################################################################################
	//작 성 자 : 오 영 석
	if( lpCurPlayer->OnStageField >= 0 )
	{
		if( StageField[ lpCurPlayer->OnStageField ]->State == FIELD_STATE_ICE )
			lpCurPlayer->DrawIceFoot();
	}
	//######################################################################################

	for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].DisplayAlpha==0 && chrOtherPlayer[cnt].RendAlpha==0 ) {
			//그림자 그리기
			chrOtherPlayer[cnt].DrawShadow(drawProjectedShadow);
		}
	}
//	AddDepthZ = 0;

	return TRUE;
}

extern BYTE VRKeyBuff[256];

int Draw2DCounter = 0;

int DrawPat2D( int x, int y, int z, int ax, int ay, int az )
{
//	smFACE2D face2d;

//smCHAR	chrPenguin[10];
//	POINT3D posi,angle;
//	int rx,ry,rz;
	int cnt;

	if ( lpCurPlayer->BodyModel==0 ) return FALSE;

	smCHAR_SetCameraPosi( x,y,z, ax,ay,az );
		Priston::Render::projectedGeometry.SetMaterialGroup( smMaterialGroup );

	for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag ) {
			chrOtherPlayer[cnt].DrawMotionBlur();
		}
	}

	lpCurPlayer->DrawMotionBlur();

	DrawParticle( x,y,z, ax,ay,az );


	
/*
	posi.x = lpCurPlayer->pX;
	posi.y = lpCurPlayer->pY;
	posi.z = lpCurPlayer->pZ;

	angle.x = GetRadian( lpCurPlayer->Angle.x );
	angle.y = GetRadian( lpCurPlayer->Angle.y );
	angle.z = GetRadian( lpCurPlayer->Angle.z );
	angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

	if ( lpCurPlayer->BodyModel->TmParent ) {
		lpCurPlayer->BodyModel->TmParent->SetPosi(  &posi , &angle );
		lpCurPlayer->BodyModel->TmParent->SetFrame ( lpCurPlayer->BodyModel->Frame );
	}

//	smFACE2D face2d;

	face2d.TexRect.left = 0;
	face2d.TexRect.right = 1;
	face2d.TexRect.top = 0;
	face2d.TexRect.bottom = 1;
	face2d.width  = 50 << FLOATNS;
	face2d.height = 100 << FLOATNS;
	face2d.Transparency = 255;
	face2d.r = 255; face2d.g = 255; face2d.b = 255;
	face2d.x = (-100)<<FLOATNS;
	face2d.z = (-2500)<<FLOATNS;
	face2d.y = (200<<FLOATNS);


	face2d.MatNum = FlameMaterial;

	smRender.Init();

	smRender.SetCameraPosi( x,y,z, ax,ay,az );

	if ( smRender.AddFace2D ( &face2d ) ) {
		smRender.SetClipStates( SMCLIP_LEFT|SMCLIP_RIGHT|SMCLIP_TOP|SMCLIP_BOTTOM );
		smRender.ClipRendFace();							// 전체 렌더링 페이스를 클리핑
		smRender.GeomVertex2D( FALSE );				// 버텍스를 2D좌표로 변환  
		smRender.RenderD3D();
	}



	face2d.TexRect.left = 0;
	face2d.TexRect.right = 1;
	face2d.TexRect.top = 0;
	face2d.TexRect.bottom = 1;
	face2d.width  = 20 << FLOATNS;
	face2d.height = 20 << FLOATNS;
	face2d.Transparency = 255;
	face2d.r = 255; face2d.g = 255; face2d.b = 255;
	face2d.x = (28*64)<<FLOATNS;
	face2d.z = (28*64)<<FLOATNS;
	face2d.y = (250<<FLOATNS);
	face2d.MatNum = ShineMaterial;

	smRender.Init();

	smRender.SetCameraPosi( x,y,z, ax,ay,az );

	if ( smRender.AddFace2D ( &face2d ) ) {
		smRender.SetClipStates( SMCLIP_LEFT|SMCLIP_RIGHT|SMCLIP_TOP|SMCLIP_BOTTOM );
		smRender.ClipRendFace();							// 전체 렌더링 페이스를 클리핑
		smRender.GeomVertex2D( FALSE );				// 버텍스를 2D좌표로 변환  
		smRender.RenderD3D();
	}
*/

	Draw2DCounter++;

	//광원 이미지 그리기
	DrawLightImage();


	return TRUE;

}

extern int ViewPointLen ;
//int ViewPointLen = 28*SizeMAPCELL;
extern DWORD smBackColor;

int BGFace[2][3] = {
	{ 0 ,  1 , 2 },
	{ 1 ,  3 , 2 }
};


const Priston::Render::TextureReference* *hBGTexture;
const Priston::Render::TextureReference* *hBGTexture2;

UiImageHandle *BackVideoSurface;
int BackVideoFrame;
int LastFrame ;

int BGMatNum[2];


#include "presentation/environment/pbackground.h"

smBACKGROUND	smBackMesh[2];
smBACKGROUND	*lpCurrentBG;


int InitBackGround()
{

	//smBackMesh[0].Init( 0 );
	//lpCurrentBG = &smBackMesh[0];

	lpCurrentBG = 0;
	//ChangeBG( 0 );
	ChangeSky( 0 );

	return TRUE;
}

int CloseBackGround()
{

	smBackMesh[1].Close();
	smBackMesh[0].Close();
	return TRUE;

}

int BgFrame = 0;

int BGMain()
{
	smBackMesh[0].Main();
	smBackMesh[1].Main();

	if ( lpCurrentBG && lpCurrentBG->FadeShowCount==0 ) {
		if ( &smBackMesh[0]!=lpCurrentBG && smBackMesh[0].Mesh )
			smBackMesh[0].Close();

		if ( &smBackMesh[1]!=lpCurrentBG && smBackMesh[1].Mesh )
			smBackMesh[1].Close();
	}

	return TRUE;
}

int ChangeBG( int BgNum )
{

	if ( !lpCurrentBG ) {
		smBackMesh[0].Init( BgNum );
		lpCurrentBG = &smBackMesh[0];
		if ( smBackMesh[0].lpMaterialGroup )
			smBackMesh[0].lpMaterialGroup->ReadTextures();

		smBackMesh[0].FadeShowCount = 0;

		return TRUE;
	}

	if ( lpCurrentBG->BackGroundNum==BgNum ) return FALSE;

	if ( &smBackMesh[0]!=lpCurrentBG && !smBackMesh[0].Mesh ) {
		smBackMesh[0].Init( BgNum );
		lpCurrentBG = &smBackMesh[0];
		if ( smBackMesh[0].lpMaterialGroup )
			smBackMesh[0].lpMaterialGroup->ReadTextures();
		return TRUE;
	}

	if ( &smBackMesh[1]!=lpCurrentBG && !smBackMesh[1].Mesh ) {
		smBackMesh[1].Init( BgNum );
		lpCurrentBG = &smBackMesh[1];
		if ( smBackMesh[1].lpMaterialGroup )
			smBackMesh[1].lpMaterialGroup->ReadTextures();
		return TRUE;
	}
	
	return FALSE;
}

int DrawBG( int x, int y, int z, int ax, int ay, int az )
{


	if ( StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_DUNGEON ) return TRUE;
	if ( StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_ROOM ) return TRUE;

	renderDevice.SetDepthTestEnabled(FALSE);

	if ( smBackMesh[0].FadeShowCount>smBackMesh[1].FadeShowCount ) { 
		smBackMesh[0].Draw( x,y,z,ax,ay,az );
		smBackMesh[1].Draw( x,y,z,ax,ay,az );
	}
	else {
		smBackMesh[1].Draw( x,y,z,ax,ay,az );
		smBackMesh[0].Draw( x,y,z,ax,ay,az );
	}

	renderDevice.SetDepthTestEnabled(TRUE);

	return TRUE;
}
/*
RECT	PartyTradeButtonRect[3] = {
	{	700,116, 20, 20	},	
	{	725,116, 20, 20	},	
	{	750,116, 20, 20	},	
};

RECT	PartyTradeToolTipRect = { 701,134,70,28 };
*/
/*
RECT	PartyTradeButtonRect[3] = {
	{	700,120, 20, 20	},	
	{	725,120, 20, 20	},	
	{	750,120, 20, 20	}
};

RECT	PartyTradeToolTipRect = { 701,138,70,28 };
*/
RECT	PartyTradeButtonRect[4] = {
	{	00,0, 20, 20	},	
	{	25,0, 20, 20	},	
	{	50,0, 20, 20	},	
	{	75,0, 20, 20	}	
};

RECT	PartyTradeToolTipRect = { 1,18,70,28 };

POINT	PartyButtonPoint = { -1, -1 };

//파티 거래 신청 버튼 위치를 얻음
int GetPartyTradeButtonPos( int x, int y )
{
	int cnt,sx;
	int AdjustX;
	int MaxCnt;

	int wx,wy;
	if ( PartyButtonPoint.x<0 ) return -1;

	wx = PartyButtonPoint.x;
	wy = PartyButtonPoint.y;

	if ( EachTradeButtonMode ) { AdjustX = -10; MaxCnt=4; }
	else { AdjustX = 0; MaxCnt=3; }

	for( cnt=0;cnt<MaxCnt;cnt++ ) {
		sx = PartyTradeButtonRect[cnt].left+AdjustX+wx;
		if ( sx<x && (sx+PartyTradeButtonRect[cnt].right)>x &&
			PartyTradeButtonRect[cnt].top+wy<y && (PartyTradeButtonRect[cnt].top+wy+PartyTradeButtonRect[cnt].bottom)>y ) {

				return cnt;

			}
	}

	return -1;
}

//파티 트레이드 신청 버트 클릭
int DisplayPartyTradeButton()
{

	int SelNum;
	int cnt;
	int AdjustX;
	int MaxCnt;

	int wx,wy;
	if ( PartyButtonPoint.x<0 ) return -1;
	wx = PartyButtonPoint.x;
	wy = PartyButtonPoint.y;

	if ( EachTradeButtonMode ) { AdjustX = -10; MaxCnt=4; }
	else { AdjustX = 0; MaxCnt=3; }

	SelNum = GetPartyTradeButtonPos( pCursorPos.x , pCursorPos.y );

	for(cnt=0;cnt<MaxCnt;cnt++) {
		if ( SelNum==cnt ) {
			if ( partyTradeButtonImages[cnt][1] ) {
				DrawSprite( PartyTradeButtonRect[cnt].left+AdjustX+wx , PartyTradeButtonRect[cnt].top+wy, 
				partyTradeButtonImages[cnt][1], 0, 0, PartyTradeButtonRect[cnt].right ,PartyTradeButtonRect[cnt].bottom );
			}
		}
		else {
			if ( partyTradeButtonImages[cnt][0] ) {
				DrawSprite( PartyTradeButtonRect[cnt].left+AdjustX+wx , PartyTradeButtonRect[cnt].top+wy, 
				partyTradeButtonImages[cnt][0], 0, 0, PartyTradeButtonRect[cnt].right ,PartyTradeButtonRect[cnt].bottom );
			}
		}
	}

	if ( SelNum>=0 ) {
		if ( partyTradeTooltipImages[SelNum] ) {
			DrawSprite( PartyTradeButtonRect[SelNum].left-60+AdjustX+wx , PartyTradeToolTipRect.top+wy, 
			partyTradeTooltipImages[SelNum], 0, 0, PartyTradeToolTipRect.right ,PartyTradeToolTipRect.bottom );
		}
	}

	return TRUE;
}


/////////////////// 확대한 캐릭터 //////////////
smCHAR	chrEachPlayer;
smCHAR *chrEachMaster = 0;
int		EachTradeButton = 0;
int		EachTradeButtonMode = 0;
RECT	RectTradeButton;

POINT3D EachCameraPos;
int	DispEachMode = 0;


//BIP의 위치 포인트 좌표를 구한다
int FindBipPoint( smCHAR *actor , char *szObjNodeName ,int frame, int *nX, int *nY, int *nZ );

//확대 캐릭터 오픈
int OpenEachPlayer( smCHAR *lpChar )
{
	if ( !lpChar || !lpChar->Flag || !lpChar->DisplayFlag ) return FALSE;
	if ( EachTradeButton ) return FALSE;

	chrEachPlayer = *lpChar;
	chrEachPlayer.lpAttackDamageList = nullptr;
	chrEachPlayer.lpAttackDamageList_BlessCastle = nullptr;
	// Inspection portraits represent the actor itself, not its temporary world
	// fade/vanish state. Keeping that state made creation and NPC portraits
	// unexpectedly translucent.
	chrEachPlayer.DisplayAlpha = 0;
	chrEachPlayer.RendAlpha = 0;
	chrEachPlayer.AttackAnger = 0;
	chrEachPlayer.AttackIce = 0;
	chrEachPlayer.DispPoison = 0;
	chrEachPlayer.PlayCurseQuest = 0;
	chrEachPlayer.PlayDistortion = 0;
	ZeroMemory( chrEachPlayer.sAddColorEffect, sizeof(chrEachPlayer.sAddColorEffect) );
	chrEachPlayer.SetMotionFromCode( CHRMOTION_STATE_STAND );
	chrEachPlayer.ActionPattern = 101;
	chrEachMaster = lpChar;

	chrEachPlayer.Flag = TRUE;

	if ( FindBipPoint( &chrEachPlayer , "Bip01 Head" , chrEachPlayer.frame ,
		&EachCameraPos.x , &EachCameraPos.y, &EachCameraPos.z )==NULL ) {

		EachCameraPos.y = chrEachPlayer.PatHeight-10*fONE;
		EachCameraPos.x = 0;
		EachCameraPos.z = 0;
	}

	//카메라 위치 보정
	if ( lpChar->smCharInfo.State==smCHAR_STATE_ENEMY || lpChar->smCharInfo.State==smCHAR_STATE_NPC ) {
		EachCameraPos.y += lpChar->smCharInfo.ArrowPosi[0]*fONE;
		EachCameraPos.z += lpChar->smCharInfo.ArrowPosi[1]*fONE;
		//EachCameraPos.y += -8000;//lpChar->smCharInfo.ArrowPosi[0]*fONE;
		//EachCameraPos.z += 8000;//lpChar->smCharInfo.ArrowPosi[1]*fONE;
	}

	return TRUE;
}

//확대 캐릭터 닫기
int CloseEachPlayer()
{
	chrEachPlayer.Close();
	chrEachMaster  = 0;
	EachTradeButton = 0;

	return TRUE;
}

//확대 캐릭터 메인
int EachPlayerMain()
{
	if ( !chrEachMaster || !chrEachMaster->Flag || chrEachMaster->dwObjectSerial!=chrEachPlayer.dwObjectSerial ||
		chrEachMaster->BodyModel!=chrEachPlayer.BodyModel ) {
		CloseEachPlayer();
		return TRUE;
	}

	if ( chrEachPlayer.Flag ) {

		//######################################################################################
		//작 성 자 : 오 영 석
		if( DispEachMode )
		{
			if( chrEachPlayer.TalkSoundSum && chrEachPlayer.TalkSoundSum != g_PlayTalkSoundSum )
			{
                PlayTalkSound();
				chrEachPlayer.AutoChangeTalkMotion( TALK_MOTION_FILE );
			}
			else if( chrEachPlayer.TalkPose && chrEachPlayer.TalkFrame == 0 )
			{
				if( IsPlayTalkSound() )
					chrEachPlayer.AutoChangeTalkMotion( TALK_MOTION_FILE );
				else
					chrEachPlayer.AutoChangeTalkMotion( FACIAL_MOTION_FILE );
			}
		}
		else
		{
			if( IsPlayTalkSound() )
				StopTalkSound();

			chrEachPlayer.TalkSoundSum = 0;
			g_PlayTalkSoundSum = 0;
		}
		//######################################################################################

		chrEachPlayer.Main();

		//이벤트 NPC 특별 처리
		if ( chrEachMaster && chrEachMaster->smCharInfo.State==smCHAR_STATE_NPC ) 
		{
			if ( chrEachMaster->MotionInfo->State==CHRMOTION_STATE_ATTACK && chrEachPlayer.MotionInfo->State==CHRMOTION_STATE_STAND )
				chrEachPlayer.SetMotionFromCode( CHRMOTION_STATE_ATTACK );
		}

		if (chrEachMaster->MotionInfo->State==CHRMOTION_STATE_DEAD && chrEachMaster->FrameCounter>0x50 )
			CloseEachPlayer();

	}

	return TRUE;
}

int DrawClanMark_EachBox( UiImageHandle clanMark , int x, int y)
{
	RECT ddRect;

	ddRect.left   = 0;
	ddRect.right  = 16;
	ddRect.top    = 0;
	ddRect.bottom = 16;

	if (clanMark)
	{
		renderDevice.DrawImageAt(x, y, clanMark, &ddRect, true);
	}

	return TRUE;
}

// image\cw.tga is 256 texels square: four transparent texels, then a two-texel
// border line. The portrait scissor starts inside that line.
int PortraitFrameInset( int size )
{
	return ( size*6 + 255 )/256;
}

int FitPortraitCameraZ( const smCHAR *actor, int baseCameraZ, int frameWidth, int layoutHeight )
{
	if ( !actor || baseCameraZ<=0 || frameWidth<=16 || WinSizeY<=0 )
		return baseCameraZ;

	// Portraits are projected through the full back buffer even when their UI is
	// drawn on a smaller logical canvas. Preserve the original 800x600 framing
	// when that canvas was reduced to fit a narrow or tall window.
	int fittedCameraZ = baseCameraZ;
	if ( layoutHeight>0 && layoutHeight<WinSizeY )
	{
		const std::int64_t scaled = static_cast<std::int64_t>(baseCameraZ) * WinSizeY;
		fittedCameraZ = static_cast<int>(scaled / layoutHeight);
	}

    const auto halfWidth = [](const std::shared_ptr<const Priston::Assets::CharacterModel> &model) {
        return model ? model->portraitHalfWidthFixed : 0;
    };
    const int halfModelWidth = std::max(halfWidth(actor->BodyModel), halfWidth(actor->HeadModel));
	if ( halfModelWidth<=0 )
		return fittedCameraZ;

	// The actor backend uses this vertical FOV for the full window. Fit the
	// main-body width into most of the frame. Cap the automatic pull-back because
	// this UI is authored as a close-up and its scissor safely clips accessories.
	constexpr float pi = 3.14159265358979323846f;
	const float focalPixels = (static_cast<float>(WinSizeY) * 0.5f) /
		std::tan((pi / 4.4f) * 0.5f);
	const float availableHalfWidth = static_cast<float>(frameWidth - 16) * 0.47f;
	const int widthCameraZ = static_cast<int>(std::ceil(
		static_cast<float>(halfModelWidth) * focalPixels / availableHalfWidth));
	const int maximumCameraZ = fittedCameraZ + (fittedCameraZ*45)/100;
	return std::max(fittedCameraZ, std::min(widthCameraZ, maximumCameraZ));
}

//Enlarge the character drawing
int DrawEachPlayer( float fx , float fy , int SizeMode )
{
	return DrawEachPlayer(fx, fy, SizeMode, 0);
}

int DrawEachPlayer( float fx , float fy , int SizeMode , int layoutHeight )
{
	int x,y,z,w,h;
	int mx,my,he;
	POINT3D angle;
//	RECT rect;
	int dist,len;
	HDC	hdc;
	DWORD	dwColor;
	int		ObjSizeBack;
	int		ModeFlag;
	int		ClanX,ClanY,ClanLen;

	if ( chrEachPlayer.Flag && chrEachMaster && chrEachMaster->Flag ) 
	{
		chrEachPlayer.pX = 0;
		chrEachPlayer.pY = 0;
		chrEachPlayer.pZ = 0;

		chrEachPlayer.Angle.x = 0;
		chrEachPlayer.Angle.y = 0;
		chrEachPlayer.Angle.z = 0;

		mx = MidX;
		my = MidY;

		MidX = (int)((float)WinSizeX * fx );
		MidY = (int)((float)WinSizeY * fy );

		int chrHeight;
		const int portraitHeight = layoutHeight > 0 ? layoutHeight : WinSizeY;
		
		if ( chrEachPlayer.smCharInfo.State<=TRUE )  
			chrHeight = chrEachPlayer.PatHeight - 8*fONE;
		else
			chrHeight = chrEachPlayer.PatHeight;

		if ( SizeMode )
		{
			//w = (int)((float)WinSizeX/4);
			h = (int)((float)portraitHeight/2);
			w = (int)((float)portraitHeight*1.34f/4);

			w += 20;
			h += 20;

			Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH*3;
			Priston::Render::projectedGeometry.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT*2;

			dist = 30*fONE;
			he = -1*fONE;
		}
		else 
		{
			//w = (int)((float)WinSizeX/8);
			h = (int)((float)portraitHeight/6);
			w = (int)((float)portraitHeight*1.34f/8);

			w += 10;
			h += 10;

			Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH*4;
			Priston::Render::projectedGeometry.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT*6;

			dist = 100*fONE;
			he = 3*fONE;
		}

		dist += EachCameraPos.y;
		const int cameraZ = SizeMode
			? FitPortraitCameraZ(&chrEachPlayer, dist+EachCameraPos.z, w, portraitHeight)
			: dist+EachCameraPos.z;

		//테두리 그림 출력
		if ( MatEachBox>=0 )
		{
			renderDevice.BeginScene();
			// cw.tga intentionally carries a translucent center. The inspection panel
			// must still occlude world actors and labels behind the portrait.
			dsDrawColorBox( RGBA_MAKE( 8, 10, 12, 255 ), MidX-(w>>1)+4,
				MidY-(h>>1)+4, w-8, h-8 );
			dsDrawTexImage( MatEachBox , MidX-(w>>1), MidY-(h>>1), w,h, 255, 0 );

			if ( !SizeMode )
			{
				if ( EachTradeButton )
				{
					/*
					ly = MidY+80;
					wsprintf( szBuff , "Level : %d", chrEachPlayer.smCharInfo.Level );
					dsTextLineOut( hdc , MidX-50 , ly , szBuff , lstrlen(szBuff) );
					*/
#ifdef	_NEW_PARTRADE
	/*
					int wx = (WinSizeX*256)/800;
					int wy = (120*wx/256)-120;
					wx = (720*wx/256)-720;
					if ( EachTradeButtonMode )
						dsDrawTexImage( MatEachMenuBox , 700+wx, 120+wy, 120,50, 255, 0 );
					else
						dsDrawTexImage( MatEachMenuBox , 700+wx, 120+wy, 120,50, 255, 0 );
	*/

					PartyButtonPoint.y = MidY+(h>>1);

					if ( EachTradeButtonMode )
					{
						dsDrawTexImage( MatEachMenuBox , MidX-60, MidY+(h>>1)-6, 120,50, 255, 0 );
						PartyButtonPoint.x = MidX-46;
					}
					else 
					{
						dsDrawTexImage( MatEachMenuBox , MidX-50, MidY+(h>>1)-6, 100,50, 255, 0 );
						PartyButtonPoint.x = MidX-36;
					}


					//파티 트레이드 신청 버트 클릭
					//DisplayPartyTradeButton();
#else

					dsDrawTexImage( MatEachMenuBox , MidX-50, MidY+56, 100,60, 255, 0 );

					RectTradeButton.left = MidX-32;
					RectTradeButton.right = MidX+32;
					RectTradeButton.top = MidY+62;
					RectTradeButton.bottom = MidY+62+32;

					if ( pCursorPos.x>RectTradeButton.left && pCursorPos.x<RectTradeButton.right &&
						pCursorPos.y>RectTradeButton.top && pCursorPos.y<RectTradeButton.bottom ) {
						dsDrawTexImage( MatEachTradeButton[1] , MidX-32, MidY+62, 64,32, 255, 0 );
						EachTradeButton = 2;
					}
					else {
						dsDrawTexImage( MatEachTradeButton[0] , MidX-32, MidY+62, 64,32, 255, 0 );
						EachTradeButton = 1;
					}
#endif
				}
				else 
				{
					/*
					if ( rsBlessCastle.CastleMode && 
						lpCurPlayer->OnStageField>=0 && 
						StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_CASTLE ) 
					{	//블래스 캐슬 킬링 포인트 표시
						chaSiege.ShowPickUserKillPoint(MidX-32, MidY+(h>>1)+6,chrEachMaster->sBlessCastle_Damage[1]);
					}
					*/
				}
			}


			/*
			//메뉴 버튼 테두리
			MatEachMenuBox = CreateTextureMaterial( "image\\cw-1.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
			MatEachTradeButton[0] = CreateTextureMaterial( "image\\CW-trade0.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
			MatEachTradeButton[1] = CreateTextureMaterial( "image\\CW-trade1.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
			*/
			renderDevice.EndScene();
		}

		// The portrait is an immediate 3D pass. Submit its background first.
		renderDevice.FlushUi();
		renderDevice.ClearViewport(Priston::Render::ClearTarget::Depth);
		renderDevice.SetSceneScissor(true, MidX-(w>>1)+PortraitFrameInset(w), MidY-(h>>1)+PortraitFrameInset(h),
			MidX+(w>>1)-PortraitFrameInset(w), MidY+(h>>1)-PortraitFrameInset(h));
		const int portraitColorR = Priston::Render::projectedGeometry.Color_R;
		const int portraitColorG = Priston::Render::projectedGeometry.Color_G;
		const int portraitColorB = Priston::Render::projectedGeometry.Color_B;
		const int portraitColorA = Priston::Render::projectedGeometry.Color_A;
		Priston::Render::projectedGeometry.Color_R = 0;
		Priston::Render::projectedGeometry.Color_G = 0;
		Priston::Render::projectedGeometry.Color_B = 0;
		Priston::Render::projectedGeometry.Color_A = 0;
		
		//Set the camera position used on character
		smCHAR_SetCameraPosi( EachCameraPos.x , EachCameraPos.y+he, cameraZ, 0, ANGLE_180,0 );

		if ( chrEachMaster->MotionInfo->State>=0x100 ) 
			ModeFlag=TRUE;
		else
			ModeFlag = FALSE;

		// NPC portraits use the isolated copy prepared by OpenEachPlayer. Drawing
		// the world actor here would carry spawn fades and selection effects into
		// the inspection viewport.
		if ( ModeFlag && chrEachMaster->smCharInfo.State==smCHAR_STATE_NPC )
			ModeFlag = FALSE;
			
		//if ( chrEachMaster->MotionInfo->State>=0x100 ) {
		if ( ModeFlag )
		{
			x = chrEachMaster->pX;
			y = chrEachMaster->pY;
			z = chrEachMaster->pZ;
			memcpy( &angle , &chrEachMaster->Angle ,sizeof( POINT3D ) );

			chrEachMaster->pX = 0;
			chrEachMaster->pY = 0;
			chrEachMaster->pZ = 0;
			ZeroMemory( &chrEachMaster->Angle , sizeof( POINT3D ) );


			ObjSizeBack = chrEachMaster->smCharInfo.wPlayClass[1];			//과장 크기 임시 저장
			chrEachMaster->smCharInfo.wPlayClass[1] = 0;

			chrEachMaster->Draw();

			chrEachMaster->smCharInfo.wPlayClass[1] = ObjSizeBack;			//과장 크기 복구

			if ( !SizeMode && chrEachMaster->smCharInfo.State && !EachTradeButton )
			{
				renderDevice.BeginScene();
				chrEachMaster->DrawStateBar( MidX-(w>>1)+5, MidY-(h>>1)+h+2, w-10 );
				renderDevice.EndScene();
			}

			chrEachMaster->pX = x;
			chrEachMaster->pY = y;
			chrEachMaster->pZ = z;

			memcpy( &chrEachMaster->Angle, &angle , sizeof( POINT3D ) );
		}
		else 
		{
			ObjSizeBack = chrEachPlayer.smCharInfo.wPlayClass[1];			//과장 크기 임시 저장
			chrEachPlayer.smCharInfo.wPlayClass[1] = 0;

			chrEachPlayer.Draw();

			chrEachPlayer.smCharInfo.wPlayClass[1] = ObjSizeBack;			//과장 크기 복구

			if ( !SizeMode && chrEachMaster->smCharInfo.State ) 
			{
				renderDevice.BeginScene();
				chrEachMaster->DrawStateBar( MidX-(w>>1)+5, MidY-(h>>1)+h+2, w-10 );
				renderDevice.EndScene();
			}
		}

		renderDevice.SetSceneScissor(false);
		Priston::Render::projectedGeometry.Color_R = portraitColorR;
		Priston::Render::projectedGeometry.Color_G = portraitColorG;
		Priston::Render::projectedGeometry.Color_B = portraitColorB;
		Priston::Render::projectedGeometry.Color_A = portraitColorA;

		if ( SizeMode ) 
		{

			if ( chrEachPlayer.szChatMessage[0] ) 
			{
				dist = lstrlen( chrEachPlayer.szChatMessage );
				if ( dist>34 ) dist=34;
				dist >>=1; 
				dist *=8;
				dist -=8;

				DrawMessage( MidX-dist, MidY-(h>>1)+h+8, chrEachPlayer.szChatMessage ,36, BOX_ONE );
			}
			else 
			{
				if ( chrEachMaster->szChatMessage[0] )
					Priston::Text::Copy( chrEachPlayer.szChatMessage , chrEachMaster->szChatMessage );
			}

			renderDevice.GetUiTextDC(&hdc);
			SelectObject( hdc , hFont );
		    SetBkMode( hdc, TRANSPARENT );

			len = lstrlen( chrEachPlayer.smCharInfo.szName );
			dist = len>>1;
			dist *=8;
			dist -=8;

			SIZE	sizecheck;
			sizecheck.cx=0;
			sizecheck.cy=0;
			GetTextExtentPoint32(hdc,chrEachPlayer.smCharInfo.szName,lstrlen(chrEachPlayer.smCharInfo.szName),&sizecheck);			
			dist = sizecheck.cx>>1;

			SetTextColor( hdc, RGB(0,0,0 ) );
			dsTextLineOut( hdc , MidX-dist+1 , MidY-(h>>1)+h-33 , chrEachPlayer.smCharInfo.szName , len );
			SetTextColor( hdc, RGB(255, 255, 180) );
			dsTextLineOut( hdc , MidX-dist , MidY-(h>>1)+h-32 , chrEachPlayer.smCharInfo.szName , len );

			renderDevice.ReleaseUiTextDC(hdc);

		}
		else
		{
			if ( !EachTradeButton )
			{
				if ( rsBlessCastle.CastleMode && lpCurPlayer->OnStageField>=0 && 
					StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_CASTLE ) 
				{	//블래스 캐슬 킬링 포인트 표시
					if ( chrEachMaster->smCharInfo.State==smCHAR_STATE_USER || chrEachMaster->PkMode_CharState==smCHAR_STATE_USER )
						chaSiege.ShowPickUserKillPoint(MidX-32, MidY+(h>>1)+10,chrEachMaster->sBlessCastle_Damage[1]);
				}
			}

			if ( chrEachPlayer.smCharInfo.ClassClan && chrEachPlayer.ClanInfoNum>=0 ) 
			{
				ClanLen = lstrlen( ClanInfo[chrEachPlayer.ClanInfoNum].ClanInfoHeader.ClanName );

				ClanX = MidX-26;
				ClanY = MidY-(h>>1)+8;

				renderDevice.BeginScene();
				DrawClanMark_EachBox( ClanInfo[chrEachPlayer.ClanInfoNum].hClanMark , ClanX-18, ClanY );
				renderDevice.EndScene();

				if ( ClanLen<12 )
					ClanX+=(12-ClanLen)<<1;

				ClanY+=2;

				if ( pCursorPos.x>(MidX-(w>>1)) && pCursorPos.y<(MidY+(h>>1)) && ClanInfo[chrEachPlayer.ClanInfoNum].ClanInfoHeader.ClanReport[0] )
					DrawClanMessage( (MidX-(w>>1)), 14, ClanInfo[chrEachPlayer.ClanInfoNum].ClanInfoHeader.ClanReport, 42 , RGB(255,255,255) );
			}
			else
				ClanLen = 0;

			if ( chrEachPlayer.smCharInfo.State==smCHAR_STATE_ENEMY && !chrEachPlayer.smCharInfo.ClassClan )
			{
				len = 0;
				switch ( chrEachPlayer.smCharInfo.Brood )
				{
					case smCHAR_MONSTER_MUTANT:
						len = 1;
						break;
					case smCHAR_MONSTER_UNDEAD:
						len = 2;
						break;
					case smCHAR_MONSTER_DEMON:
						len = 3;
						break;
					case smCHAR_MONSTER_MECHANIC:
						len = 4;
						break;

					case smCHAR_MONSTER_USER:
						len = -1;
						break;
				}
				if ( len>=0 )
					dsDrawTexImage( MatMonBroodImage[len] , MidX+(w/2)-24, MidY-(h/2)+8, 16,16, 255, 0 );
			}

			renderDevice.GetUiTextDC(&hdc);
			SelectObject( hdc , hFont );
		    SetBkMode( hdc, TRANSPARENT );

			len = lstrlen( chrEachPlayer.smCharInfo.szName );
			dist = len>>1;
			dist *=8;
			dist -=8;
		
			SIZE	sizecheck;
			sizecheck.cx=0;
			sizecheck.cy=0;
			GetTextExtentPoint32(hdc,chrEachPlayer.smCharInfo.szName,lstrlen(chrEachPlayer.smCharInfo.szName),&sizecheck);			
			dist = sizecheck.cx>>1;

			SetTextColor( hdc, RGB(0,0,0 ) );
			dsTextLineOut( hdc , MidX-dist+1 , MidY-(h>>1)+h-17 , chrEachPlayer.smCharInfo.szName , len );

			dwColor = RGB(255, 255, 255);			//다른 플레이어

			switch ( chrEachPlayer.smCharInfo.State )
			{
			case TRUE:
				dwColor = RGB(255, 160, 120);			//몬스터
				break;
			case FALSE:
				dwColor = RGB(255, 255, 180);			//NPC
				break;
			}

			SetTextColor( hdc, dwColor );

			dsTextLineOut( hdc , MidX-dist , MidY-(h>>1)+h-16 , chrEachPlayer.smCharInfo.szName , len );

			if ( ClanLen ) 
			{
				SetTextColor( hdc, RGB(0,0,0 ) );
				dsTextLineOut( hdc , ClanX+1 , ClanY+1 , ClanInfo[chrEachPlayer.ClanInfoNum].ClanInfoHeader.ClanName , ClanLen );
				SetTextColor( hdc, RGB(150, 255, 200) );
				dsTextLineOut( hdc , ClanX , ClanY , ClanInfo[chrEachPlayer.ClanInfoNum].ClanInfoHeader.ClanName , ClanLen );
			}

			if ( smConfig.DebugMode && cInterFace.sInterFlags.MapOnFlag )
			{
				dwColor = RGB(255, 255, 255);			//다른 플레이어
				SetTextColor( hdc, dwColor );

#ifdef _WINMODE_DEBUG
				char szBuff[256];
				int ly;

				const int stateTextX = MidX-(w>>1)+5;
				ly = MidY+(h>>1)+22;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Level   : %d", chrEachPlayer.smCharInfo.Level );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Attack  : %d %d", chrEachPlayer.smCharInfo.Attack_Damage[0],chrEachPlayer.smCharInfo.Attack_Damage[1] );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Defence : %d ", chrEachPlayer.smCharInfo.Defence );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Absorpt : %d ", chrEachPlayer.smCharInfo.Absorption );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Money   : %d ", chrEachPlayer.smCharInfo.Money );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "EXP     : %d ", chrEachPlayer.smCharInfo.Exp );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Rating  : %d ", sinGetAccuracy( chrEachPlayer.smCharInfo.Level , chrEachPlayer.smCharInfo.Defence ) );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Critical: %d ", sinGetCritical( chrEachPlayer.smCharInfo.Level ) );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Update  : %d", chrEachPlayer.smCharInfo.bUpdateInfo[0] );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;
				std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Clan : %d(%d)", chrEachPlayer.smCharInfo.ClassClan , chrEachMaster->ClanInfoNum );
				dsTextLineOut( hdc , stateTextX , ly , szBuff , lstrlen(szBuff) );
				ly+=16;

				//accuracy = sinGetAccuracy( lpChar->smCharInfo.Level , lpChar->smCharInfo.Defence );


				if ( DisplayDebug ) // && chrEachPlayer.smCharInfo.State==smCHAR_STATE_USER ) {
				{
					/*
					wsprintf( szBuff , "모델1:%s", chrEachPlayer.smCharInfo.szModelName );
					dsTextLineOut( hdc , MidX-160 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
					wsprintf( szBuff , "모델2:%s", chrEachPlayer.smCharInfo.szModelName2 );
					dsTextLineOut( hdc , MidX-160 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
					*/
					std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "Frame   :%d", chrEachMaster->frame);
					dsTextLineOut( hdc , MidX-100 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
					/*
					wsprintf( szBuff , "내 프레임:%d", lpCurPlayer->frame);
					dsTextLineOut( hdc , MidX-100 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
					*/
					std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "RcvMoton:%d,%d", (chrEachMaster->PlayBuffCnt&PLAYBUFF_MASK) ,(chrEachMaster->PlayBuffPosi_End&PLAYBUFF_MASK) );
					dsTextLineOut( hdc , MidX-100 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
					//스킨핵 방지
					std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "User Code :%d", chrEachMaster->dwObjectSerial );
					dsTextLineOut( hdc , MidX-100 , ly , szBuff , lstrlen(szBuff) );
					ly+=16;
				}
#endif
			}

			renderDevice.ReleaseUiTextDC(hdc);
		}

		MidX = mx;
		MidY = my;

		Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH;
		Priston::Render::projectedGeometry.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT;
	}

	if ( chrEachMaster && chrEachMaster->ActionPattern==99 )
	{
		if ( (chrEachMaster->dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime )
		{
			CloseEachPlayer();
			return TRUE;
		}
	}

	if ( lpCharMsTrace )
	{
		if ( chrEachMaster!=lpCharMsTrace )
		{
			EachTradeButton = 0;
			OpenEachPlayer( lpCharMsTrace );
			DispEachMode = 0;
		}
	}
	else
	{
		if ( lpCharSelPlayer && ( chrEachMaster!=lpCharSelPlayer ) && ( chrEachMaster!=&chrPartyPlayer ) && !DispEachMode ) 
		{
			OpenEachPlayer( lpCharSelPlayer );
			DispEachMode = 0;
		}
	}

	if ( EachTradeButton && chrEachMaster ) 
	{
		//교환 거래 거리 확인
		if ( GetTradeDistance( chrEachMaster )==FALSE ) 
			EachTradeButton = 0;
	}

	return FALSE;
}

//BIP의 위치 포인트 좌표를 구한다
int FindBipPoint(smCHAR *actor, char *name, int frame, int *x, int *y, int *z)
{
    smLib3d::Matrix world;
    if (!actor->GetNodeTransform(name, frame, POINT3D{0, ANGLE_180, 0}, world)) return FALSE;
    *x = int(world(0, 3) * fONE) - actor->pX;
    *y = int(world(1, 3) * fONE) - actor->pY;
    *z = int(world(2, 3) * fONE) - actor->pZ;
    return TRUE;
}

//클라이언트 로그 파일 기록
int Record_ClinetLogFile( char *szMessage )
{
	HANDLE	hFile;
	DWORD	dwAcess;
	DWORD	FileLength;
	SYSTEMTIME	st;
	int len;
	char	szFileName[128];
	char	szBuff[256];

	GetLocalTime( &st );
	Priston::Text::Copy( szFileName , "game.log" );

	hFile = CreateFile( "game.log" , GENERIC_WRITE , FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_ALWAYS , FILE_ATTRIBUTE_NORMAL , NULL );
	if ( hFile==INVALID_HANDLE_VALUE ) return FALSE;

	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "%d-%d (%d:%d:%d) - %s" , st.wMonth , st.wDay , st.wHour, st.wMinute , st.wSecond , szMessage );
	len = lstrlen(szBuff);
	if ( szBuff[len-1]!='\n' ) {
		szBuff[len]='\r';
		szBuff[len+1]='\n';
		len +=2;
	}

	FileLength = GetFileSize( hFile , NULL );
	SetFilePointer( hFile , FileLength , NULL , FILE_BEGIN );
	WriteFile( hFile , szBuff , len , &dwAcess , NULL );
	CloseHandle( hFile );

	return TRUE;
}

//////////////// 박철호 동영상 플레이어 /////////////
#include "presentation/media/ParkDXPlayer.h"

int ParkPlayInit = 0;		//초기화 플랙
int ParkPlayMode = 0;		//-플립금지 0-일반 +슬립시간(최대 1000)
int ParkPlaying = 0;		//동영상 플레이중
RECT ParkPlayRect;

//플레이어 초기화
int Init_ParkPlayer()
{
	//if ( !ParkPlayInit ) {
		ParkPlayInit = TRUE;
		ParkDXPlay.InitPlayer();
		ParkPlayMode = 0;
		ParkPlaying = 0;
		ParkPlayRect.left	= 0;
		ParkPlayRect.top	= 0;
		ParkPlayRect.right	= WinSizeX;
		ParkPlayRect.bottom	= WinSizeY;

		return TRUE;
	//}

	//return FALSE;
}

//플레이어 재생
int Play_ParkPlayer( char *szPath , int x, int y, int w, int h , int PlayMode )
{
	if ( ParkPlaying )
		Stop_ParkPlayer();

	Init_ParkPlayer();

	if ( ParkDXPlay.LoadPlayerFile(hwnd, szPath ) ) {
		ParkDXPlay.PlaySize(x,y,w,h);
		ParkDXPlay.PlayPlayer();
		ParkPlayMode = PlayMode;
		ParkPlaying = TRUE;

		ParkPlayRect.left	= x;
		ParkPlayRect.top	= y;
		ParkPlayRect.right	= x+w;
		ParkPlayRect.bottom	= y+h;

		return TRUE;
	}

	return FALSE;
}

//플레이어 중지
int Stop_ParkPlayer()
{
	ParkDXPlay.StopPlayer();
	ParkPlayMode = 0;
	ParkPlaying = FALSE;

	return TRUE;
}
