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

#include "game/actors/ActorInternalState.h"
#include "game/actors/ActorLoadingState.h"

int AddLoaderStage( smSTAGE3D *lpStage , char *szName )
{
	int cnt = smLoaderEnd & DATALOADER_MASK;

	smLoaderEnd++;

	smLoader[cnt].lpStage		= lpStage;
	smLoader[cnt].lpChar		= 0;
	smLoader[cnt].lpItem		= 0;
	smLoader[cnt].Cancel		= 0;
	smLoader[cnt].Result 		= 0;
	lstrcpy( smLoader[cnt].szLoadName , szName );

	//모델 로딩을 위한 쓰레드 생성
	CreateLoaderThread();

	return smLoaderEnd;
}

int	AddLoaderPattern( smCHAR *lpChar , char *szName , char *szName2 )
{
	int cnt = smLoaderEnd & DATALOADER_MASK;

	smLoaderEnd++;

	smLoader[cnt].lpStage		= 0;
	smLoader[cnt].lpChar		= lpChar;
	smLoader[cnt].lpItem		= 0;
	smLoader[cnt].Cancel		= 0;
	smLoader[cnt].Result 		= 0;
	lstrcpy( smLoader[cnt].szLoadName , szName );

	if ( szName2 ) 
		lstrcpy( smLoader[cnt].szLoadName2 , szName2 );
	else
		smLoader[cnt].szLoadName2[0] = 0;

	smLoader[cnt].lpChar->PatLoading = TRUE;

	//모델 로딩을 위한 쓰레드 생성
	CreateLoaderThread();

	return TRUE;
}

int	AddLoaderItem( scITEM *lpItem , char *szName )
{
	int cnt = smLoaderEnd & DATALOADER_MASK;

	smLoaderEnd++;

	smLoader[cnt].lpStage		= 0;
	smLoader[cnt].lpChar		= 0;
	smLoader[cnt].lpItem		= lpItem;
	smLoader[cnt].Cancel		= 0;
	smLoader[cnt].Result 		= 0;
	lstrcpy( smLoader[cnt].szLoadName , szName );

	smLoader[cnt].lpItem->PatLoading = TRUE;

	//모델 로딩을 위한 쓰레드 생성
	CreateLoaderThread();

	return TRUE;
}

DWORD WINAPI smLoaderThreadProc( void *pInfo )
{
//	HANDLE	hThread;

	int	cnt;
	smDPAT	*smDPat;
	smDPAT  *smDPat2;
//	int Result;

	smDPAT *lpPatOld;
	smDPAT *lpPatOld2;

//	char szDebugPrint[256];

	//크리티칼 섹션 선언
	EnterCriticalSection( &cLoadSection );

//	while( smLoaderCnt<smLoaderEnd ) {
	cnt = smLoaderCnt & DATALOADER_MASK;

	//배경 로드
	if ( smLoader[cnt].lpStage ) 
	{
		//로딩중 화면 표시
		OpenDispLoading();

		if ( smSTAGE3D_ReadASE( smLoader[cnt].szLoadName , smLoader[cnt].lpStage ) ) 
		{
			if (renderDevice.IsDevice())
			{
				//######################################################################################
				//작 성 자 : 오 영 석
				//텍스쳐 로딩
				smLoader[cnt].lpStage->smMaterialGroup->ReadTextures(1);
				//######################################################################################

				//스왑 텍스쳐 확인
				smLoader[cnt].lpStage->smMaterialGroup->CheckMatreialTextureSwap();	
			}
			smLoader[cnt].Result = TRUE;
			smLoader[cnt].lpStage->Head = TRUE;
		}
			//로딩 표시종료
		CloseDispLoading();
	}

	//아이템 로드
	if ( smLoader[cnt].lpItem )
	{
		smLoader[cnt].lpItem->PatLoading = TRUE;
		//AddChatBuff( smLoader[cnt].szLoadName );

		lpPatOld = smLoader[cnt].lpItem->lpDinaPattern;
		smDPat = smPattern.LoadCharactor( smLoader[cnt].szLoadName );

		if ( smDPat ) 
		{
			if (renderDevice.IsDevice() && smDPat->UseCount == 1)
			{
				//wsprintf( szDebugPrint , "TEX_READ:%s",smLoader[cnt].szLoadName );
				//AddChatBuff( szDebugPrint );

				//ReadTextures();
				//스왑 텍스쳐 확인
				if ( smDPat && smDPat->Pat ) 
				{
					smDPat->Pat->smMaterialGroup->ReadTextures();
					smDPat->Pat->smMaterialGroup->CheckMatreialTextureSwap();	
				}
			}

			//캐릭터 스킨 확인 초기화
			//smLoader[cnt].lpChar->Init();

			smLoader[cnt].lpItem->DisplayFlag = 0;

			smLoader[cnt].lpItem->SetPattern( smDPat->Pat );
			smLoader[cnt].lpItem->lpDinaPattern = smDPat;
			lstrcpy( smLoader[cnt].lpItem->szModelName , smDPat->szPatName );
			smLoader[cnt].lpItem->DisplayFlag = TRUE;
		}
		smLoader[cnt].Result = TRUE;

		if ( smDPat && lpPatOld )
			smDPAT_Delete( lpPatOld );

		smLoader[cnt].lpItem->PatLoading = FALSE;
	}

	//캐릭터 로드
	if ( smLoader[cnt].lpChar ) 
	{
		smDPat = 0;
		smDPat2 = 0;

		smLoader[cnt].lpChar->PatLoading = TRUE;
		//AddChatBuff( smLoader[cnt].szLoadName );

		lpPatOld = smLoader[cnt].lpChar->lpDinaPattern;
		lpPatOld2 = smLoader[cnt].lpChar->lpDinaPattern2;

		smDPat = smPattern.LoadCharactor( smLoader[cnt].szLoadName );

		if ( smDPat ) 
		{
			//캐릭터 스킨 확인 초기화
			//smLoader[cnt].lpChar->Init();

			smLoader[cnt].lpChar->DisplayFlag = 0;
			smLoader[cnt].lpChar->SetDinaPattern( smDPat );
			smLoader[cnt].lpChar->SetMotionFromCode( CHRMOTION_STATE_STAND );

			//smLoader[cnt].lpChar->SetTool( PatKnife ,  hvPOSI_RHAND );
			//smLoader[cnt].lpChar->ActionPattern = 99;
			smLoader[cnt].lpChar->Flag = 1;
			lstrcpy( smLoader[cnt].lpChar->smCharInfo.szModelName , smDPat->szPatName );

			smLoader[cnt].lpChar->smCharInfo.szModelName2[0] = 0;

			if ( smDPat->lpModelInfo->szSubModelFile[0] ) 
			{
				//보조 모델 가져오기 ( 메인모델에 보조 모델 파일이 존재할경우 )
				smDPat2 = smPattern.LoadCharactor( smDPat->lpModelInfo->szSubModelFile );
			}
			else 
			{
				//보조 모델 로딩이 설정되 있는 경우 
				if ( smLoader[cnt].szLoadName2[0] )
				{
					smDPat2 = smPattern.LoadCharactor( smLoader[cnt].szLoadName2 );
					lstrcpy( smLoader[cnt].lpChar->smCharInfo.szModelName2 , smDPat2->szPatName );
				}
			}

			smLoader[cnt].lpChar->SetDinaPattern2( smDPat2 );

			//테스쳐 로딩
			if (renderDevice.IsDevice() && (smDPat->UseCount == 1 || (smDPat2 && smDPat2->UseCount == 1))) 
			{
				//wsprintf( szDebugPrint , "TEX_READ:%s",smLoader[cnt].szLoadName );
				//AddChatBuff( szDebugPrint );

				//ReadTextures();

				//스왑 텍스쳐 확인
				if ( smDPat && smDPat->Pat )
				{
					smDPat->Pat->smMaterialGroup->ReadTextures();
					smDPat->Pat->smMaterialGroup->CheckMatreialTextureSwap();	
				}
				if ( smDPat2 && smDPat2->Pat )
				{
					smDPat2->Pat->smMaterialGroup->ReadTextures();	
					smDPat2->Pat->smMaterialGroup->CheckMatreialTextureSwap();	
				}
			}

			smLoader[cnt].lpChar->DisplayFlag = TRUE;
		}
		else 
		{
			/*
			//현재 하드에 없는 캐릭터 스킨
			smDPat = smPattern.LoadCharactor( szDefaultCharName );

			if ( lpD3DDevice && smDPat->UseCount==1 ) {
				//wsprintf( szDebugPrint , "TEX_READ:%s",szDefaultCharName );
				//AddChatBuff( szDebugPrint );
				ReadTextures();
				//스왑 텍스쳐 확인
				if ( smDPat && smDPat->Pat ) smDPat->Pat->smMaterialGroup->CheckMatreialTextureSwap();	
			}

			smLoader[cnt].lpChar->DisplayFlag = 0;

			//캐릭터 스킨 확인 초기화
			//smLoader[cnt].lpChar->Init();
			smLoader[cnt].lpChar->SetDinaPattern( smDPat );
			smLoader[cnt].lpChar->SetMotionFromCode( CHRMOTION_STATE_STAND );

			//smLoader[cnt].lpChar->SetTool( PatKnife ,  hvPOSI_RHAND );
			//smLoader[cnt].lpChar->ActionPattern = 99;
			smLoader[cnt].lpChar->Flag = 1;
			lstrcpy( smLoader[cnt].lpChar->smCharInfo.szModelName , smDPat->szPatName );
			smLoader[cnt].lpChar->DisplayFlag = TRUE;		
			*/
			Utils_Log(LOG_DEBUG, "SetDisconnectFlag: 7");
			DisconnectFlag = dwPlayTime;
		}
		smLoader[cnt].Result = TRUE;

		if ( lpPatOld ) 
			smDPAT_Delete( lpPatOld );

		if ( lpPatOld2 ) 
			smDPAT_Delete( lpPatOld2 );
		
		/*
		if ( smDPat && lpPatOld ) 
		{
			if ( smDPat2 && lpPatOld2 ) smDPAT_Delete( lpPatOld2 );
			smDPAT_Delete( lpPatOld );
		}
		*/
		smLoader[cnt].lpChar->PatLoading = FALSE;
	}

	smLoaderCnt++;

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cLoadSection );

	ThreadLoaderStats = FALSE;				//쓰레드 상태
	//ExitThread( TRUE );

	return TRUE;
}

int CreateLoaderThread()
{
//	DWORD dwMsgId;
//	HANDLE	handle;
/*
//	if ( ThreadLoaderStats==FALSE ) {
		handle = CreateThread( NULL , 0, smLoaderThreadProc , 0 , 0, &dwMsgId );
//	}

	SetThreadPriority( handle , THREAD_PRIORITY_HIGHEST );		//클래스를 높게
*/

	smLoaderThreadProc( 0 );

	return FALSE;
}

int InitLoader()
{
	smLoaderCnt = 0;
	smLoaderEnd = 0;

	return TRUE;
}

int InitPatterns()
{
	smBipPattern.Init();
	smPattern.Init();

	smPattern.BipPattern = &smBipPattern;

	//모델 로더 초기화
	InitLoader();

	//크리티컬 섹션 초기화
	InitializeCriticalSection( &cLoadSection );

	return TRUE;
}

int ClosePatterns()
{
	smBipPattern.Close();
	smPattern.Close();

	return TRUE;
}

int smDPAT_Delete( smDPAT *dPat )
{
	if ( dPat->UseCount>0 ) 
	{
		dPat->UseCount--;

		//######################################################################################
		//작 성 자 : 오 영 석
		if( dPat->lpTalkLink && dPat->UseCount == 0 )
			smDPAT_Delete( dPat->lpTalkLink );
		//######################################################################################

		if ( dPat->smDinaLink && dPat->UseCount==0 )
			smDPAT_Delete( dPat->smDinaLink );

		if ( dPat->UseCount<=0 ) {
			delete dPat->Pat;
			dPat->Pat = 0;
			if ( dPat->lpModelInfo ) {
				delete dPat->lpModelInfo;
				dPat->lpModelInfo = 0;
			}
		}
	}
	return NULL;
}

int SetLoadPattern( smCHAR *smChar , char *szName , char *szName2 , POINT3D *Posi , POINT3D *Angle )
{
	smDPAT	*smDPat;
	smDPAT	*smDPat2;

	smDPat = 0;
	smDPat2 = 0;

	smDPat = smPattern.LoadCharactor( szName );

	if ( smDPat )
	{
		smChar->Init();
		if ( Posi && Angle ) 
			smChar->SetPosi( Posi->x, Posi->y, Posi->z , Angle->x, Angle->y, Angle->z );

		smChar->SetDinaPattern( smDPat );
		smChar->ChangeMotion( 0 );
		smChar->DisplayFlag = TRUE;
		lstrcpy( smChar->smCharInfo.szModelName , smDPat->szPatName );

		smChar->smCharInfo.szModelName2[0] = 0;

		if ( smDPat->lpModelInfo->szSubModelFile[0] )
		{
			//Get the auxiliary model (if it exists in the main model is a secondary model file)
			smDPat2 = smPattern.LoadCharactor( smDPat->lpModelInfo->szSubModelFile );
		}
		else 
		{
			//If the auxiliary model is set to the loading
			if ( szName2 && szName2[0] ) 
			{ 
				smDPat2 = smPattern.LoadCharactor( szName2 );
				lstrcpy( smChar->smCharInfo.szModelName2 , smDPat2->szPatName );
			}
		}

		//if ( smDPat2 ) {
			smChar->SetDinaPattern2( smDPat2 );
		//}

		return TRUE;
	}

	return FALSE;
}

int SetLoadPattern( smCHAR *smChar , char *szName , POINT3D *Posi , POINT3D *Angle )
{
	return SetLoadPattern( smChar , szName , 0, Posi , Angle );
}

int smCHAR::SetLoadPattern( char *szName )
{
	Pattern = 0;
	Flag = 1;
	return AddLoaderPattern( (smCHAR *)&Head , szName );

}

