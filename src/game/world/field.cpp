#include "core/text/BoundedText.h"
#include <cstdio>
#include "game/world/Stage.h"
#include "assets/models/PatternCache.h"
#include "core/diagnostics/Log.h"
#include "game/world/fields/Forest3.h"
#include "game/world/fields/Forest2.h"
#include "game/world/fields/Forest1.h"
#include "game/world/fields/Ricarten.h"
#include "game/world/fields/Ruin4.h"
#include "game/world/fields/Ruin3.h"
#include "game/world/fields/Ruin2.h"
#include "game/world/fields/Ruin1.h"
#include "game/world/fields/Desert1.h"
#include "game/world/fields/ForestVillage.h"
#include "game/world/fields/Desert2.h"
#include "game/world/fields/Desert3.h"
#include "game/world/fields/Desert4.h"
#include "game/world/fields/Dungeon1.h"
#include "game/world/fields/Dungeon2.h"
#include "game/world/fields/Dungeon3.h"
#include "game/world/fields/Office.h"
#include "game/world/fields/ForeverFall4.h"
#include "game/world/fields/ForeverFall3.h"
#include "game/world/fields/ForeverFall2.h"
#include "game/world/fields/ForeverFall1.h"
#include "game/world/fields/Pilai.h"
#include "game/world/fields/Dungeon4.h"
#include "game/world/fields/Dungeon5.h"
#include "game/world/fields/TempskronCave.h"
#include "game/world/fields/MorionCave.h"
#include "game/world/fields/Dcave.h"
#include "game/world/fields/Iron1.h"
#include "game/world/fields/Iron2.h"
#include "game/world/fields/IceUra.h"
#include "game/world/fields/Sod1.h"
#include "game/world/fields/Ice1.h"
#include "game/world/fields/QuestIV.h"
#include "game/world/fields/Castle.h"
#include "game/world/fields/Greedy.h"
#include "game/world/fields/Ice2.h"
#include "game/world/fields/Boss.h"
#include "game/world/fields/LostIsland.h"
#include "game/world/fields/LostTemple.h"
#include "game/world/fields/Dungeon7.h"
#include "game/world/fields/Dungeon8.h"
#include "game/world/fields/Dungeon6.h"
#include "game/world/fields/Dungeon9.h"
#include "game/world/fields/Mine1.h"
#include "game/world/fields/Sod2.h"
#include "game/world/fields/FallGame.h"
#include "game/world/fields/Slab.h"
#include "game/world/fields/Swamp.h"
#include "game/world/fields/AncientW.h"
#include "game/world/fields/SeaA.h"
#include "game/world/fields/Stemple.h"
#include "game/world/fields/HeartOfFire.h"
#include "game/world/fields/CrystalNest.h"
#include "game/world/fields/LandOfNurwn.h"

#include "core/diagnostics/GameLog.h"

#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <algorithm>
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
#include "app/playmain.h"
#include "app/config/fileread.h"

#include "presentation/effects/particle.h"
#include "network/dispatch/netplay.h"

#include "app/sinLinkHeader.h"

#include "game/world/field.h"
#include "presentation/audio/effectsnd.h"
#include "Language/language.h"

char szFieldDirectory[64];				//필드 파일 디렉토리
char szMapDirectory[64];				//필드 파일 디렉토리
char szTitleDirectory[64];				//필드 파일 디렉토리
DWORD	dwWarpDelayTime = 0;
DWORD	dwNextWarpDelay = 0;
int		WingWarpField = -1;			//윙을 사용한 워프 게이트 필드
sFIELD	*lpLastWarpField = 0;

//#define	WORLDCUP_FIELD

int FieldLimitLevel_Table[FIELD_MAX] = {
#include "game/world/FieldLevelTable.h"
};


int sFIELD::SetName( const char *lpName , const char *lpNameMap )
{
	Priston::Text::Copy( szName , szFieldDirectory );
	Priston::Text::Append( szName , lpName );

	if ( lpNameMap ) 
	{
		std::snprintf( szNameMap , Priston::Text::Capacity(szNameMap),"%s%s.tga" , szMapDirectory , lpNameMap );
		std::snprintf( szNameTitle , Priston::Text::Capacity(szNameTitle),"%s%st.tga" , szTitleDirectory , lpNameMap );
	}
	else 
	{
		szNameMap[0] = 0;
		szNameTitle[0] = 0;
	}

	return TRUE;
}

//필드 중앙 좌표 입력
int sFIELD::SetCenterPos( int x, int z )
{
	cX = x;
	cZ = z;
	return TRUE;
}

//배경 보조 오브젝트 추가
int	sFIELD::AddStageObject( const char *szStgObjName , int BipAnimation )
{
	if ( StgObjCount>=FIELD_STAGE_OBJ_MAX ) return FALSE;

	lpStageObjectName[StgObjCount] = szStgObjName;
	StgObjBip[StgObjCount] = BipAnimation;

	StgObjCount++;

	return StgObjCount;
}

//배경 보조 오브젝트 이름 얻기
int	sFIELD::GetStageObjectName( int num , char *szNameBuff )
{
	if ( StgObjCount<=num ) {
		szNameBuff[0] = 0;
		return FALSE;
	}

	lstrcpy( szNameBuff , szFieldDirectory );
	lstrcat( szNameBuff , lpStageObjectName[num] );

	return StgObjBip[num];
}

bool Priston::World::LoadStage(Stage &stage, const std::filesystem::path &path,
    const smLib3d::AseStageLighting &lighting, Stage::Content content)
{
    try
    {
        std::filesystem::path directory;
        auto model = Assets::LoadModel(path, directory, {}, smLib3d::ImportRole::Stage, lighting);
        stage.Reset(std::move(model), std::move(directory), content);
        return true;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Stage load failed: %s: %s", path.u8string().c_str(), error.what());
        return false;
    }
}

bool Priston::World::LoadStageObject(StageObjects &objects, const char *path, const char *skeleton)
{
    if (objects.Full() || !path || !path[0]) return false;
    try
    {
        std::filesystem::path directory;
        auto model = Assets::LoadModel(Platform::NormalizeAssetPath(path), directory,
            skeleton ? Platform::NormalizeAssetPath(skeleton) : std::string{});
        return objects.Add(std::move(model), directory, static_cast<std::uint32_t>(GetCurrentTime()));
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Stage prop load failed: %s: %s", path, error.what());
        return false;
    }
}

int sFIELD::AddGate( sFIELD *lpsField , int x, int z, int y )
{
	if ( GateCount>=FILED_GATE_MAX ) return FALSE;

	FieldGate[ GateCount ].x = x;
	FieldGate[ GateCount ].y = y;
	FieldGate[ GateCount ].z = z;
	FieldGate[ GateCount ].lpsField = lpsField;

	GateCount++;

	//상대방 필드게이트 에도 좌표 자동 설정
	lpsField->AddGate2( (sFIELD *)&head , x , z, y );

	return TRUE;
}

int sFIELD::AddGate2( sFIELD *lpsField , int x, int z, int y )
{
	if ( GateCount>=FILED_GATE_MAX ) return FALSE;

	FieldGate[ GateCount ].x = x;
	FieldGate[ GateCount ].y = y;
	FieldGate[ GateCount ].z = z;
	FieldGate[ GateCount ].lpsField = lpsField;

	GateCount++;

	return TRUE;
}

/*
	int		WarpGateCount;					//워프 게이트의 수
	sWARPGATE	WarpGate[FILED_GATE_MAX];	//워프 게이트
	int	AddWarpGate( int x, int y, int z, int size , int height );	//워프게이트 추가
	int	AddWarpOutGate( sFIELD *lpsField , int x, int z, int y );	//워프게이트 출구 추가

//필드의 게이트
struct sWARPGATE	{
	int	x,z,y;								//필드 게이트 위치
	int	height,size;						//범위
	sFGATE	OutGate[FILED_GATE_MAX];		//출구 위치
	int		OutGateCount;					//출구 카운터
};
//필드의 게이트
struct sFGATE	{
	int	x,z,y;				//필드 게이트 위치
	sFIELD	*lpsField;		//필드 포인터
};

*/
//워프게이트 추가
int sFIELD::AddWarpGate( int x, int z, int y, int size, int height )
{
	if ( WarpGateCount>=FILED_GATE_MAX ) 
		return FALSE;

	WarpGateActiveNum = WarpGateCount;

	WarpGate[WarpGateCount].x = x<<FLOATNS;
	WarpGate[WarpGateCount].y = y<<FLOATNS;
	WarpGate[WarpGateCount].z = z<<FLOATNS;
	WarpGate[WarpGateCount].height = height<<FLOATNS;
	WarpGate[WarpGateCount].size = size<<FLOATNS;

	WarpGate[WarpGateCount].OutGateCount = 0;

	WarpGateCount++;

	return WarpGateCount;
}

//워프게이트 출구 추가
int	sFIELD::AddWarpOutGate( sFIELD *lpsField , int x, int z, int y )
{

	sWARPGATE	*lpWarpGate;
	int		cnt;

	lpWarpGate = &WarpGate[WarpGateActiveNum];
	cnt = lpWarpGate->OutGateCount;

	if ( cnt>=FILED_GATE_MAX ) return FALSE;

	lpWarpGate->OutGate[cnt].lpsField = lpsField;
	lpWarpGate->OutGate[cnt].x = x<<FLOATNS;
	lpWarpGate->OutGate[cnt].z = z<<FLOATNS;
	lpWarpGate->OutGate[cnt].y = y<<FLOATNS;

	lpWarpGate->OutGateCount++;

	if ( lpsField==this ) {
		PosWarpOut.x = x<<FLOATNS;
		PosWarpOut.y = y<<FLOATNS;
		PosWarpOut.z = z<<FLOATNS;
	}

	return lpWarpGate->OutGateCount;
}

//워프게이트 출구 추가
int	sFIELD::CheckWarpGate( int x, int y, int z )
{
	int cnt,rnd;
	int dx,dy,dz,dist;
	int	ddist;
	sWARPGATE	*lpWarpGate;

	if ( dwWarpDelayTime ) {
		if ( (dwWarpDelayTime+3000)>dwPlayTime ) return FALSE;
	}


	for( cnt=0;cnt<WarpGateCount;cnt++ ) {
		lpWarpGate = &WarpGate[cnt];
		dx = (lpWarpGate->x-x)>>FLOATNS;
		dz = (lpWarpGate->z-z)>>FLOATNS;
		if ( !lpWarpGate->y ) 
			dy = 0;
		else
			dy = abs( y-lpWarpGate->y );
		ddist = lpWarpGate->size>>FLOATNS;
		ddist *= ddist;

		dist = dx*dx+dz*dz;
		if ( lpWarpGate->LimitLevel<=lpCurPlayer->smCharInfo.Level && 
			lpWarpGate->OutGateCount && abs(dx)<1024 && abs(dz)<1024 && 
			dist<ddist && dy<lpWarpGate->height ) {

			lpLastWarpField = this;

			if ( lpWarpGate->SpecialEffect && !dwNextWarpDelay ) {

				dwNextWarpDelay = TRUE;

				lpCurPlayer->pX = lpWarpGate->x;
				lpCurPlayer->pY = lpWarpGate->y;
				lpCurPlayer->pZ = lpWarpGate->z;

				lpCurPlayer->MoveFlag = 0;
				CancelAttack();
				MouseButton[0] = 0;
				MouseButton[1] = 0;
				MouseButton[2] = 0;

				if ( lpWarpGate->SpecialEffect==2 ) {
					cSinWarpGate.SerchUseWarpGate();
					dwNextWarpDelay = TRUE;
					dwWarpDelayTime = 0xFFFF0000;
					return TRUE;
				}

				StartEffect( lpCurPlayer->pX,lpCurPlayer->pY+48*fONE,lpCurPlayer->pZ, EFFECT_RETURN1 );
				SkillPlaySound( SKILL_SOUND_LEARN , lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ );			//스킬 효과음
				dwNextWarpDelay = TRUE;
				dwWarpDelayTime = dwPlayTime-1000;
				return TRUE;
			}

			if ( WingWarpField>=0 ) {
				//윙사용 워프
		//		LoadStageFromField( &sField[WingWarpField] , this );

				int x,z;
				int cnt = 0;
		
				// 장별 - 윙 워프 수정
				if ( WarpField( WingWarpField , &x,&z ) ) 
				{

				lpCurPlayer->SetPosi( sField[WingWarpField].PosWarpOut.x, 
					sField[WingWarpField].PosWarpOut.y , sField[WingWarpField].PosWarpOut.z , 
					lpCurPlayer->Angle.x,lpCurPlayer->Angle.y,lpCurPlayer->Angle.z );
				}

			}
			else {
				rnd = rand()%lpWarpGate->OutGateCount;

				LoadStageFromField( lpWarpGate->OutGate[rnd].lpsField , this );
				lpCurPlayer->SetPosi( lpWarpGate->OutGate[rnd].x, 
					lpWarpGate->OutGate[rnd].y , lpWarpGate->OutGate[rnd].z , 
					lpCurPlayer->Angle.x,lpCurPlayer->Angle.y,lpCurPlayer->Angle.z );

				if ( !lpWarpGate->SpecialEffect )	
					RestartPlayCount = 700;		//몇초동안 무적
			}

			TraceCameraPosi.x = lpCurPlayer->pX;
			TraceCameraPosi.y = lpCurPlayer->pY;
			TraceCameraPosi.z = lpCurPlayer->pZ;
			TraceTargetPosi.x = lpCurPlayer->pX;
			TraceTargetPosi.y = lpCurPlayer->pY;
			TraceTargetPosi.z = lpCurPlayer->pZ;

			dwWarpDelayTime = dwPlayTime;
			lpCurPlayer->MoveFlag = 0;
			CancelAttack();
			MouseButton[0] = 0;
			MouseButton[1] = 0;
			MouseButton[2] = 0;

			lpCurPlayer->OnStageField = -1;
			if ( smGameStage[0] ) {
				rnd = smGameStage[0]->GetFloorHeight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ , lpCurPlayer->BodyModel->heightFixed );
				lpCurPlayer->OnStageField = 0;
				if ( rnd==CLIP_OUT && smGameStage[1] ) {
					lpCurPlayer->OnStageField = 1;
				}
			}

			dwNextWarpDelay = 0;
			WingWarpField = -1;			//윙을 사용한 워프 게이트 필드

			lpCurPlayer->SetMotionFromCode(CHRMOTION_STATE_STAND);

			return TRUE;
		}
	}

	return FALSE;
}

//시작 좌표를 설정 추가
int sFIELD::AddStartPoint( int x, int z )
{
	if ( StartPointCnt>=FIELD_START_POINT_MAX ) return FALSE;

	StartPoint[StartPointCnt].x = x;
	StartPoint[StartPointCnt].y = z;
	StartPointCnt++;

	return TRUE;
}

//제일 근접한 시작 좌표를 얻는다 
int sFIELD::GetStartPoint( int x, int z , int *mx , int *mz )
{
	int cnt;
	int dist;
	int NearDist;
	int	NearCnt;
	int dx,dz;

	if ( StartPointCnt==0 ) {
		*mx = cX*fONE;
		*mz = cZ*fONE;
		return TRUE;
	}

	x>>=FLOATNS;
	z>>=FLOATNS;

	dx = (x-StartPoint[0].x);
	dz = (z-StartPoint[0].y);

	NearDist = dx*dx+dz*dz;
	NearCnt = 0;

	for( cnt=1; cnt<StartPointCnt ; cnt++ ) {
		dx = (x-StartPoint[cnt].x);
		dz = (z-StartPoint[cnt].y);
		dist = dx*dx+dz*dz;
		if ( dist<NearDist ) {
			NearDist=dist; NearCnt=cnt;
		}
	}

	*mx = StartPoint[NearCnt].x<<FLOATNS;
	*mz = StartPoint[NearCnt].y<<FLOATNS;

	return TRUE;
}

//시작 좌표상에 캐릭터가 있는지 확인 
int sFIELD::CheckStartPoint( int x, int z )
{
	int cnt;
	int dx,dz;

	for( cnt=0; cnt<StartPointCnt ; cnt++ ) {
		dx = StartPoint[cnt].x<<FLOATNS;
		dz = StartPoint[cnt].y<<FLOATNS;

		if ( abs(dx-x)<24*fONE && abs(dz-z)<24*fONE ) return TRUE;
	}

	return FALSE;
}

//배경 효과음 추가
int sFIELD::AddAmbientPos( int x, int y, int z , int round , int AmbCode )
{

	if ( AmbentCount>=FIELD_AMBENT_MAX ) return FALSE;

	AmbientPos[AmbentCount].x = x*fONE;
	AmbientPos[AmbentCount].y = y*fONE;
	AmbientPos[AmbentCount].z = z*fONE;
	AmbientPos[AmbentCount].round = round;
	AmbientPos[AmbentCount].AmbentNum = AmbCode;

	AmbentCount++;

	return AmbentCount;
}

//배경 효과음 연주 ( 주기적 호출 )
int	sFIELD::PlayAmbient()
{
	int cnt;

	for( cnt=0;cnt<AmbentCount;cnt++ ) {
		//물체 거리에 따른 사운드
		esPlayObjectSound2( AmbientPos[cnt].AmbentNum , AmbientPos[cnt].round ,	AmbientPos[cnt].x,AmbientPos[cnt].y,AmbientPos[cnt].z );
	}
	if ( ResetLastVolumeDist()>800 ) {
		esPlayObjectSound2( -1 , 0,0,0,0 );
	}
	return TRUE;
}


sFIELD	sField[ FIELD_MAX ];
int FieldCount = 0;
int CustomField = 0;

static int SelCount = 0;

// Every field opens at its FieldLimitLevel_Table level, and a warp gate at the highest level among its exits'
// fields, so the walking check, the gates and the partner teleport read one table.
sFIELD_POSITION StartTownPosition( int jobCode )
{
	if ( IsMorionJob( jobCode ) ) return { START_FIELD_MORYON , 505344 , 18948864 };
	return { START_FIELD_NUM , 746752 , -4464384 };
}

bool FieldEntryRefused( int field , int level )
{
	return field>=0 && field<FIELD_MAX && FieldLimitLevel_Table[field]>level && FieldLimitLevel_Table[field]!=1000;
}

static void ApplyFieldEntryLevels()
{
	for( int field=0; field<FieldCount; field++ ) {
		sFIELD &area = sField[field];
		area.LimitLevel = FieldLimitLevel_Table[field];
		for( int gate=0; gate<area.WarpGateCount; gate++ ) {
			sWARPGATE &warp = area.WarpGate[gate];
			warp.LimitLevel = 0;
			for( int out=0; out<warp.OutGateCount; out++ ) {
				if ( warp.OutGate[out].lpsField )
					warp.LimitLevel = std::max( warp.LimitLevel , FieldLimitLevel_Table[warp.OutGate[out].lpsField->FieldCode] );
			}
		}
	}
}

//필드 초기화
int InitField()
{
	int cnt;

	Priston::Text::Copy( szFieldDirectory , "field\\" );
	Priston::Text::Copy( szMapDirectory , "field\\map\\" );
	Priston::Text::Copy( szTitleDirectory , "field\\title\\" );

	ZeroMemory( sField , sizeof(sFIELD) * FIELD_MAX );

	for (cnt = 0; cnt<FIELD_MAX; cnt++)
	{
		sField[cnt].FieldCode = cnt;
	}

	Priston::Game::World::Fields::ConfigureForest3(cnt);
	Priston::Game::World::Fields::ConfigureForest2(cnt);
	Priston::Game::World::Fields::ConfigureForest1(cnt);
	Priston::Game::World::Fields::ConfigureRicarten(cnt);
	Priston::Game::World::Fields::ConfigureRuin4(cnt);
	Priston::Game::World::Fields::ConfigureRuin3(cnt);
	Priston::Game::World::Fields::ConfigureRuin2(cnt);
	Priston::Game::World::Fields::ConfigureRuin1(cnt);
	Priston::Game::World::Fields::ConfigureDesert1(cnt);
	Priston::Game::World::Fields::ConfigureForestVillage(cnt);
	Priston::Game::World::Fields::ConfigureDesert2(cnt);
	Priston::Game::World::Fields::ConfigureDesert3(cnt);
	Priston::Game::World::Fields::ConfigureDesert4(cnt);
	Priston::Game::World::Fields::ConfigureDungeon1(cnt);
	Priston::Game::World::Fields::ConfigureDungeon2(cnt);
	Priston::Game::World::Fields::ConfigureDungeon3(cnt);
	Priston::Game::World::Fields::ConfigureOffice(cnt);
	Priston::Game::World::Fields::ConfigureForeverFall4(cnt);
	Priston::Game::World::Fields::ConfigureForeverFall3(cnt);
	Priston::Game::World::Fields::ConfigureForeverFall2(cnt);
	Priston::Game::World::Fields::ConfigureForeverFall1(cnt);
	Priston::Game::World::Fields::ConfigurePilai(cnt);
	Priston::Game::World::Fields::ConfigureDungeon4(cnt);
	Priston::Game::World::Fields::ConfigureDungeon5(cnt);
	Priston::Game::World::Fields::ConfigureTempskronCave(cnt);
	Priston::Game::World::Fields::ConfigureMorionCave(cnt);
	Priston::Game::World::Fields::ConfigureDcave(cnt);
	Priston::Game::World::Fields::ConfigureIron1(cnt);
	Priston::Game::World::Fields::ConfigureIron2(cnt);
	Priston::Game::World::Fields::ConfigureIceUra(cnt);
	Priston::Game::World::Fields::ConfigureSod1(cnt);
	Priston::Game::World::Fields::ConfigureIce1(cnt);
	Priston::Game::World::Fields::ConfigureQuestIV(cnt);
	Priston::Game::World::Fields::ConfigureCastle(cnt);
	Priston::Game::World::Fields::ConfigureGreedy(cnt);
	Priston::Game::World::Fields::ConfigureIce2(cnt);
	Priston::Game::World::Fields::ConfigureBoss(cnt);
	Priston::Game::World::Fields::ConfigureLostIsland(cnt);
	Priston::Game::World::Fields::ConfigureLostTemple(cnt);
	Priston::Game::World::Fields::ConfigureFallGame(cnt);
	Priston::Game::World::Fields::ConfigureDungeon7(cnt);
	Priston::Game::World::Fields::ConfigureDungeon8(cnt);
	Priston::Game::World::Fields::ConfigureDungeon6(cnt);
	Priston::Game::World::Fields::ConfigureDungeon9(cnt);
	Priston::Game::World::Fields::ConfigureMine1(cnt);
	Priston::Game::World::Fields::ConfigureSod2(cnt);
	Priston::Game::World::Fields::ConfigureSlab(cnt);
	Priston::Game::World::Fields::ConfigureSwamp(cnt);
	Priston::Game::World::Fields::ConfigureAncientW(cnt);
	Priston::Game::World::Fields::ConfigureSeaA(cnt);
	Priston::Game::World::Fields::ConfigureStemple(cnt);
	Priston::Game::World::Fields::ConfigureHeartOfFire(cnt);
	Priston::Game::World::Fields::ConfigureCrystalNest(cnt);
	Priston::Game::World::Fields::ConfigureLandOfNurwn(cnt);

	++cnt;



	//////////////////////// 확장 테스트용 ////////////////////
	if ( smConfig.szFile_Stage[0] )
	{
		CustomField = cnt;
		sField[cnt].SetName( smConfig.szFile_Stage );
	
		//######################################################################################
		//작 성 자 : 오 영 석
		for( int cnt2=0; cnt2 < smConfig.StageObjCnt; cnt2++ )
		{
			if( smConfig.szFile_StageObject[cnt2][0] )
			{
				if( smConfig.IsStageAniObject[cnt2] )
                    sField[cnt].AddStageObject( smConfig.szFile_StageObject[cnt2], 1 );
				else
					sField[cnt].AddStageObject( smConfig.szFile_StageObject[cnt2] );
			}
		}
		//######################################################################################

		//######################################################################################
		//작 성 자 : 오 영 석
		//if ( strstr( smConfig.szFile_Stage , "dun" )!=0 )
		//	sField[cnt].State			= FIELD_STATE_DUNGEON;
		//else
		//	sField[cnt].State			= FIELD_STATE_FOREST;
		if( strstr( smConfig.szFile_Stage, "dun" ) != 0 )
			sField[cnt].State			= FIELD_STATE_DUNGEON;
		else if( strstr( smConfig.szFile_Stage, "ice" ) != 0 )
			sField[cnt].State			= FIELD_STATE_ICE;
		else
			sField[cnt].State			= FIELD_STATE_FOREST;
		//######################################################################################

		sField[cnt].BackImageCode[0]= FIELD_BACKIMAGE_DAY;
		sField[cnt].BackImageCode[1]= FIELD_BACKIMAGE_GLOWDAY;
		sField[cnt].BackImageCode[2]= FIELD_BACKIMAGE_NIGHTDESERT;
		sField[cnt].BackMusicCode	= BGM_CODE_TOWN1;
		sField[cnt].ServerCode		= PLAY_SERVER_CODE_USER;
		sField[cnt].SetCenterPos( smConfig.Posi_Stage.x>>FLOATNS , smConfig.Posi_Stage.y>>FLOATNS );

		cnt++;
	}

	FieldCount = cnt;
	ApplyFieldEntryLevels();

	//확장서버일경우 확장서버 유무 확인하여 보정
	if ( smWsockServer && smWsockServer==smWsockExtendServer )
	{
		for( cnt=0;cnt<FieldCount;cnt++ ) 
		{
			if ( sField[cnt].ServerCode==PLAY_SERVER_CODE_EXTEND )
			{
				sField[cnt].ServerCode = PLAY_SERVER_CODE_USER;
			}
		}
	}

	return TRUE;
}

//DIST_TRANSLEVEL_CONNECT
sFIELD	*PlayNearGateField( sFIELD *lpsField , sFIELD *lpsField2 , int x, int y, int z )
{
	int cnt;
	int dist,ndist;
	int dx,dz;
	sFIELD *NearField;
	sFIELD *NearFields[2];
	int dists[2];

	sFIELD *lpfFirst , *lpfSecond;

	ndist = DIST_TRANSLEVEL_CONNECT;
	
	NearFields[0] = 0;
	NearFields[1] = 0;
	dists[0] = ndist;
	dists[1] = ndist;


	lpfFirst = lpsField;
	lpfSecond = lpsField2;

	if ( lpsField ) {

		NearField = 0;
	
		//첫번째 필드의 게이트를 찾음
		for( cnt=0;cnt<lpfFirst->GateCount;cnt++ ) {
			if ( lpfFirst->FieldGate[cnt].lpsField!=lpfSecond ) {
				dx = (x>>FLOATNS)-lpfFirst->FieldGate[cnt].x;
				dz = (z>>FLOATNS)-lpfFirst->FieldGate[cnt].z;
				dist = dx*dx+dz*dz;
				if ( dist<ndist && abs(dx)<16384 && abs(dz)<16384 ) {
					NearField = lpfFirst->FieldGate[cnt].lpsField;
					ndist = dist;
				}
			}
		}

		if ( NearField ) {
			NearFields[0] = NearField;
			dists[0] = ndist;
		}
	}

	lpfFirst = lpsField2;
	lpfSecond = lpsField;

	if ( lpsField2 ) {

		NearField = 0;

		//두번째 필드의 게이트를 찾음
		for( cnt=0;cnt<lpfFirst->GateCount;cnt++ ) {
			if ( lpfFirst->FieldGate[cnt].lpsField!=lpfSecond ) {
				dx = (x>>FLOATNS)-lpfFirst->FieldGate[cnt].x;
				dz = (z>>FLOATNS)-lpfFirst->FieldGate[cnt].z;
				dist = dx*dx+dz*dz;
				if ( dist<ndist && abs(dx)<16384 && abs(dz)<16384 ) {
					NearField = lpfFirst->FieldGate[cnt].lpsField;
					ndist = dist;
				}
			}
		}
		if ( NearField ) {
			NearFields[1] = NearField;
			dists[1] = ndist;
		}
	}


	//각 필드의 게이트가 겹칠 경우 판단불가 종료
	if ( (NearFields[0] && NearFields[1]) || (!NearFields[0] && !NearFields[1] ) )
		return NULL;

	//해당 게이트의 필드를 읽어 온다
	if ( NearFields[0] ) {
		RequestStageFromField( NearFields[0] , lpsField );
	}
	else {
		RequestStageFromField( NearFields[1] , lpsField2 );
	}

	return NearField;

}

//필드 시작
int StartField()
{
	//필드 시작
	int StartNum;
	int	JobCode;

	JobCode = lpCurPlayer->smCharInfo.JOB_CODE;
	if ( JobCode==0 ) 
		JobCode = NewCharInfo.JobCode;

	if (IsMorionJob(JobCode) && sField[START_FIELD_MORYON].szName[0])
		StartNum = START_FIELD_MORYON;				//직업이 모라이온 이다!
	else
		StartNum = START_FIELD_NUM;

	return WarpFieldNearPos( StartNum ,0,0,(int *)&smConfig.Posi_Player.x, (int *)&smConfig.Posi_Player.y );
}

//필드 시작
int WarpNextField( int *mx, int *mz )
{
	if ( SelCount>=FieldCount ) SelCount = 0;

	LoadStageFromField( &sField[SelCount] , 0 );

	*mx = sField[SelCount].cX * fONE;
	*mz = sField[SelCount].cZ * fONE;

	SelCount++;

	return TRUE;
}

//커스텀 필드로 이동
int WarpCustomField( int *mx, int *mz )
{
	if ( smGameStage[0] ) delete smGameStage[0];
	if ( smGameStage[1] ) delete smGameStage[1];
	StageField[0] = 0;
	StageField[1] = 0;
	smGameStage[0] = 0;
	smGameStage[1] = 0;

	LoadStageFromField( &sField[CustomField] , 0 );

	*mx = sField[CustomField].cX * fONE;
	*mz = sField[CustomField].cZ * fONE;

	return TRUE;
}

//필드 워프
int WarpField( int FieldNum , int *mx, int *mz )
{
	#ifdef _DEBUG
	Utils_Log(LOG_DEBUG, "WARP_FIELD: %d", FieldNum);
	#endif

	if ( FieldNum>=FIELD_MAX || !sField[FieldNum].szName[0] ) 
		return FALSE;

	Utils_Log(LOG_DEBUG, "TEST FIELD WARP");
	LoadStageFromField( &sField[FieldNum] , 0 );

	if ( sField[FieldNum].FieldGate[0].lpsField )
		LoadStageFromField( sField[FieldNum].FieldGate[0].lpsField  , &sField[FieldNum] );

	*mx = sField[FieldNum].cX * fONE;
	*mz = sField[FieldNum].cZ * fONE;

//	sField[FieldNum].GetStartPoint( int x, int z , int *mx , int *mz )
	return TRUE;
}

//필드 워프
int WarpFieldNearPos( int FieldNum , int x, int z , int *mx, int *mz )
{
	LoadStageFromField( &sField[FieldNum] , 0 );

	if ( sField[FieldNum].FieldGate[0].lpsField )
		LoadStageFromField( sField[FieldNum].FieldGate[0].lpsField  , &sField[FieldNum] );

	sField[FieldNum].GetStartPoint( x, z , mx , mz );

	if ( lpCurPlayer && lpCurPlayer->BodyModel )
	{
		if ( StageField[0]==&sField[FieldNum] )
			lpCurPlayer->OnStageField = 0;

		if ( StageField[1]==&sField[FieldNum] )
			lpCurPlayer->OnStageField = 1;
	}

	return TRUE;
}

POINT RestartFieldPosi[2] = {
	{ 1797 , -16553 },
	{ 298 , -16727 }
};
int RestartFieldNum = 3;

//필드 시작
int WarpStartField( int *mx, int *mz )
{
	int cnt;
	int	StartNum = START_FIELD_NUM;

	if (IsMorionJob(lpCurPlayer->smCharInfo.JOB_CODE) && sField[START_FIELD_MORYON].szName[0]) 
	{
		StartNum = START_FIELD_MORYON;				//직업이 모라이온 이다!
	}

	if ( sField[StartNum].StartPointCnt==0 ) 
	{
		//필드 워프
		return WarpField( StartNum , mx, mz );
	}

	cnt = rand()%sField[StartNum].StartPointCnt;

	return WarpFieldNearPos( StartNum , 
		sField[StartNum].StartPoint[cnt].x<<FLOATNS,
		sField[StartNum].StartPoint[cnt].y<<FLOATNS,
		mx, mz );

}
//1138 -18168   ( 217)
int	PrisonX = 1746*fONE; 
int	PrisonZ = -19756*fONE; 

//감옥 지역
//RECT	PrisonRect = { 1008*fONE , -18292*fONE , 1244*fONE , -18047*fONE };
RECT	PrisonRect = { 1601*fONE , -19896*fONE , 1928*fONE , -19571*fONE };

//감옥에서 시작
int WarpPrisonField( int *mx, int *mz )
{

	LoadStageFromField( &sField[START_FIELD_NUM] , 0 );

	if ( sField[START_FIELD_NUM].FieldGate[0].lpsField )
		LoadStageFromField( sField[START_FIELD_NUM].FieldGate[0].lpsField  , &sField[START_FIELD_NUM] );

	*mx = PrisonX;
	*mz = PrisonZ;

	return TRUE;
}

//필드 시작 ( 귀환용 )
int WarpStartField( int FieldNum , int *mx, int *mz )
{
	int cnt;

	cnt = rand()%sField[FieldNum].StartPointCnt;

	return WarpFieldNearPos( FieldNum , 
		sField[FieldNum].StartPoint[cnt].x<<FLOATNS,
		sField[FieldNum].StartPoint[cnt].y<<FLOATNS,
		mx, mz );
}

int FieldCheckCount = 0;

int FieldMain( int x, int y, int z )
{
	FieldCheckCount++;
	MainPendingStage( false );

	//return	TRUE;
	if ( (FieldCheckCount&0x3F)==0 )
		PlayNearGateField( StageField[0] , StageField[1] , x, y, z );


	return	TRUE;
}


//윙을 사용한 워프
int	WingWarpGate_Field( int dwFieldCode )
{
	int dist,x,y,z;

	dwNextWarpDelay = 1;
	dwWarpDelayTime = 5000;
	WingWarpField = -1;

	if ( !lpLastWarpField ) return FALSE;
	if ( dwFieldCode<0 ) return FALSE;
	if ( FieldLimitLevel_Table[dwFieldCode]>lpCurPlayer->smCharInfo.Level ) return FALSE;

	x = ( lpCurPlayer->pX-lpLastWarpField->PosWarpOut.x )>>FLOATNS;
	y = ( lpCurPlayer->pY-lpLastWarpField->PosWarpOut.y )>>FLOATNS;
	z = ( lpCurPlayer->pZ-lpLastWarpField->PosWarpOut.z )>>FLOATNS;
	dist = x*x+y*y+z*z;

	if ( dist>DIST_TRANSLEVEL_LOW ) return FALSE;

	StartEffect( lpCurPlayer->pX,lpCurPlayer->pY+48*fONE,lpCurPlayer->pZ, EFFECT_RETURN1 );
	SkillPlaySound( SKILL_SOUND_LEARN , lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ );			//스킬 효과음
	dwNextWarpDelay = TRUE;
	dwWarpDelayTime = dwPlayTime-1000;
	WingWarpField = dwFieldCode;

	return TRUE;
}

//워프 필드
int WarpField2( int Num )
{
	int x,z;
	int cnt;

	//필드 워프
	if ( WarpField( Num , &x,&z ) )
	{
		if ( sField[Num].State==FIELD_STATE_CASTLE && sField[Num].StartPointCnt ) 
		{
			//블래스 캐슬
			cnt = rand()%sField[Num].StartPointCnt;
			x = sField[Num].StartPoint[cnt].x * fONE;
			z = sField[Num].StartPoint[cnt].y * fONE;
		}

		lpCurPlayer->SetPosi( x,0,z  ,0,0,0 );
		TraceCameraPosi.x = lpCurPlayer->pX;
		TraceCameraPosi.y = lpCurPlayer->pY;
		TraceCameraPosi.z = lpCurPlayer->pZ;
		TraceTargetPosi.x = lpCurPlayer->pX;
		TraceTargetPosi.y = lpCurPlayer->pY;
		TraceTargetPosi.z = lpCurPlayer->pZ;

		//바닥 확인
		lpCurPlayer->OnStageField = -1;
		if ( smGameStage[0] ) 
		{
			cnt = smGameStage[0]->GetFloorHeight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ ,lpCurPlayer->BodyModel->heightFixed );
			lpCurPlayer->OnStageField = 0;
			if ( cnt==CLIP_OUT && smGameStage[1] )
			{
				lpCurPlayer->OnStageField = 1;
			}
		}

		return TRUE;
	}


	return FALSE;
}


#define CASTLE_MASTER_POS_MAX	11
POINT	CastleMasterPos[CASTLE_MASTER_POS_MAX] = {
	{ 33931,  -31110 },
	{ 33931,  -31553 },
	{ 33931,  -31996 },
	{ 33973,  -32440 },
	{ 33863,  -32685 },
	{ 34561,  -32342 },
	{ 35242,  -32685 },
	{ 35203,  -32440 },
	{ 35167,  -31993 },
	{ 35169,  -31553 },
	{ 35175,  -31106 }
};


//워프 블레스 캐슬 필드
int WarpCastleField( int MasterClan , int *dx, int *dz )
{
	int x,z;
	int cnt;
	int Num = START_FIELD_CASTLE;

	//필드 워프
	if ( WarpField( Num , &x,&z ) ) {

		if ( MasterClan ) {
			cnt = rand()%CASTLE_MASTER_POS_MAX;
			x = CastleMasterPos[cnt].x * fONE;
			z = CastleMasterPos[cnt].y * fONE;
		}
		else if ( sField[Num].State==FIELD_STATE_CASTLE && sField[Num].StartPointCnt ) 
		{
			//블래스 캐슬
			cnt = rand()%sField[Num].StartPointCnt;
			x = sField[Num].StartPoint[cnt].x * fONE;
			z = sField[Num].StartPoint[cnt].y * fONE;
		}

		if ( dx && dz ) {
			*dx = x;
			*dz = z;
		}

		lpCurPlayer->SetPosi( x,0,z  ,0,0,0 );
		TraceCameraPosi.x = lpCurPlayer->pX;
		TraceCameraPosi.y = lpCurPlayer->pY;
		TraceCameraPosi.z = lpCurPlayer->pZ;
		TraceTargetPosi.x = lpCurPlayer->pX;
		TraceTargetPosi.y = lpCurPlayer->pY;
		TraceTargetPosi.z = lpCurPlayer->pZ;

		//바닥 확인
		lpCurPlayer->OnStageField = -1;
		if ( smGameStage[0] ) {
			cnt = smGameStage[0]->GetFloorHeight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ ,lpCurPlayer->BodyModel->heightFixed );
			lpCurPlayer->OnStageField = 0;
			if ( cnt==CLIP_OUT && smGameStage[1] ) {
				lpCurPlayer->OnStageField = 1;
			}
		}

		return TRUE;
	}


	return FALSE;
}
