#include "common.h"

#include "smLib3d/smd3d.h"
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


smPATTERN::smPATTERN(void)
{
	Init();
}


smPATTERN::~smPATTERN(void)
{
	Close();
}
//######################################################################################

//초기화
void smPATTERN::Init()
{
	int cnt;

	for(cnt=0;cnt<DPAT_MAX;cnt++) 
		ZeroMemory( &DinaPat[cnt] , sizeof( smDPAT ) );

	BipPattern = 0;
}

//말기화
int smPATTERN::Close()
{
	int cnt;

	//smMODELINFO

	for(cnt=0;cnt<DPAT_MAX;cnt++) {
		if ( DinaPat[cnt].Pat ) {
			delete DinaPat[cnt].Pat;
			DinaPat[cnt].Pat = 0;
			if ( DinaPat[cnt].lpModelInfo ) {
				delete DinaPat[cnt].lpModelInfo;
				DinaPat[cnt].lpModelInfo = 0;
			}
		}
	}

	return TRUE;
}

//이릉으로 패턴번호를 찾음
int smPATTERN::FindFromName( char *szName )
{
	int cnt;

	for( cnt=0;cnt<DPAT_MAX;cnt++) {
		if ( DinaPat[cnt].Pat ) {
			if ( lstrcmpi( szName , DinaPat[cnt].szPatName )==0 ) {
				return cnt;
			}
		}
	}

	return -1;
}

//이릉으로 패턴번호를 찾음
int smPATTERN::FindFromCode( DWORD dwCode )
{
	int cnt;

	for( cnt=0;cnt<DPAT_MAX;cnt++) {
		if ( DinaPat[cnt].Pat && dwCode==DinaPat[cnt].dwSpeedFindSum ) 
			return cnt;
	}

	return -1;
}

//새로운 패턴 위치를 얻음
int smPATTERN::GetNew()
{
	int cnt;

	for( cnt=0;cnt<DPAT_MAX;cnt++) {
		if ( DinaPat[cnt].Pat==0 ) 
			return cnt;
	}

	return -1;
}

//뼉따귀 모션 데이타를 불러와 등록
smDPAT *smPATTERN::LoadBipPattern( char *szFileName ) 
{
	int Num;
	DWORD dwCode;


	//Num = FindFromName( szFileName );
	dwCode = GetSpeedSum(szFileName);
	Num = FindFromCode(dwCode);

	if ( Num<0 ) {
		//AddChatBuff( szFileName );

		Num = GetNew();
		if ( Num>=0 ) {
			DinaPat[Num].Pat =smASE_ReadBone( szFileName );		// 애니메이션 읽기
			if ( DinaPat[Num].Pat ) {
				DinaPat[Num].smDinaLink = 0;
				lstrcpy( DinaPat[Num].szPatName , szFileName );
				DinaPat[Num].dwSpeedFindSum = dwCode;
				DinaPat[Num].UseCount =1;
				return &DinaPat[Num];
			}
		}
		else
			return NULL;
	}

	DinaPat[Num].UseCount ++;

	return &DinaPat[Num];
}

//껍데기 데이타를 불러와 등록
smDPAT *smPATTERN::LoadCharactor( char *szFileName ) 
{
	int Num,sframe;
	DWORD cnt;
	smDPAT *dMotionPat;
	smPAT3D	*AnimPat;
	smMODELINFO	modelInfo;

	//Num = FindFromName( szFileName );
	DWORD dwCode = GetSpeedSum(szFileName);
	Num = FindFromCode( dwCode );//GetSpeedSum(szFileName) );

	if ( Num<0 )
	{
		if ( smModelDecode( szFileName , &modelInfo )==NULL ) 
			return NULL;

		//AddChatBuff( szFileName );

		smASE_SetPhysique( 0 );

		Num = GetNew();

		if ( Num<0 ) 
			return NULL;

		if ( BipPattern && modelInfo.szMotionFile[0] )
		{
			dMotionPat = BipPattern->LoadBipPattern(modelInfo.szMotionFile);
			if ( dMotionPat ) 
			{
				smASE_SetPhysique( dMotionPat->Pat );
				DinaPat[ Num ].smDinaLink = dMotionPat;
			}
			else 
				return NULL;
		}
		else
			DinaPat[ Num ].smDinaLink = 0;

		//######################################################################################
		//작 성 자 : 오 영 석
		if( BipPattern && modelInfo.szTalkMotionFile[0] )
		{
			smDPAT *lpTalkLink = BipPattern->LoadBipPattern( modelInfo.szTalkMotionFile );
			if( lpTalkLink )
				DinaPat[ Num ].lpTalkLink = lpTalkLink;
			else
				return NULL;
		}
		else
			DinaPat[ Num ].lpTalkLink = NULL;
		//######################################################################################

		DinaPat[Num].Pat = smASE_Read( modelInfo.szModelFile );// , modelInfo.szModelName );
		if ( !DinaPat[Num].Pat )
		{
			if ( smConfig.DebugMode ) 
			{
				//로딩 에러 메세지 출력
				char	szErrorMsg[128];
				wsprintf( szErrorMsg , "Loading Error , ( %s )" , modelInfo.szModelFile );
				AddChatBuff( szErrorMsg );
			}
			return NULL;
		}

		if ( DinaPat[ Num ].smDinaLink )
			AnimPat = DinaPat[ Num ].smDinaLink->Pat;
		else
			AnimPat = DinaPat[Num].Pat;

		//에니메이션 프레임 보정
		if ( AnimPat && AnimPat->TmFrameCnt>0 )
		{
			for(cnt=0;cnt<modelInfo.MotionCount;cnt++)
			{
				sframe = AnimPat->TmFrame[ modelInfo.MotionInfo[cnt].MotionFrame-1 ].StartFrame/160;
				modelInfo.MotionInfo[cnt].StartFrame += sframe;
				modelInfo.MotionInfo[cnt].EndFrame  += sframe;
			}
		}

		DinaPat[Num].lpModelInfo = new smMODELINFO;
		memcpy( DinaPat[Num].lpModelInfo , &modelInfo , sizeof(smMODELINFO) );
		lstrcpy( DinaPat[Num].szPatName , szFileName );
		DinaPat[Num].dwSpeedFindSum = dwCode;
		DinaPat[Num].UseCount =1;
		return &DinaPat[Num];
	}

	DinaPat[Num].UseCount ++;
	return &DinaPat[Num];
}


