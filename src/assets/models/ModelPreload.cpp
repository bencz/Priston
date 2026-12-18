#include "core/text/BoundedText.h"
#include <cstdio>
#include "assets/models/PatternCache.h"
#include <future>
#include <string>
#include <unordered_map>
#include "assets/models/ModelIndex.h"
#include "core/diagnostics/Log.h"
#include "platform/Types.h"
#include <climits>
#include <cstring>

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
#include "presentation/ui/resource.h"
#include "presentation/ui/drawing/drawsub.h"
#include "Language/language.h"

#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"

#include "Server/onserver.h"

#include "presentation/ui/events/BellatraFontEffect.h"
#include "presentation/ui/text/TextMessage.h"

//######################################################################################
//작 성 자 : 오 영 석
#include "WinInt/WinIntThread.h"
#include "presentation/ui/maps/FullZoomMap.h"
#include "presentation/ui/text/FontImage.h"
//######################################################################################


#include "game/actors/playmodel.h"

static char *szNpcDirectory = "char\\npc\\";

namespace
{
// The often-used models (armor, faces, items, NPCs) by name, built on background jobs in parallel.
std::unordered_map<std::string, std::shared_future<std::shared_ptr<const Priston::Assets::CharacterModel>>> preloadedModels;
}

void Priston::Assets::ClearPreloadedModels()
{
    for (auto &entry : preloadedModels)
        if (entry.second.valid())
            entry.second.wait();
    preloadedModels.clear();
}

int LoadOftenMeshPattern(char *name)
{
    try
    {
        if (name && name[0] && !preloadedModels.count(name))
            preloadedModels.emplace(name, Priston::Assets::PreloadCharacterModel(name));
        return TRUE;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Model preload failed: %s: %s", name, error.what());
        return FALSE;
    }
}

#ifdef _CHECK_MESH
//자주쓰는 메시 로드 ( 아이템메쉬 조작검사 기능 추가 )
static DWORD dwOftPatSum = 0;

int LoadOftenMeshPatternCheckSum(char *name)
{
    if (!LoadOftenMeshPattern(name)) return FALSE;
    const auto model = Priston::Assets::LoadCharacterModel(name);
    const DWORD pathSum = GetSpeedSum(name);
    const DWORD sizeSum = DWORD(model->heightFixed) << 4;
    dwOftPatSum += pathSum + pathSum * sizeSum + sizeSum;
    return TRUE;
}

//아이템메쉬 조작검사 결과값 전송
int Send_OftPatSumToDataServer()
{

	smTRANS_COMMAND	smTransCommand;
	smTransCommand.code = smTRANSCODE_CHECK_ITEMMESH;
	smTransCommand.size = sizeof(smTRANS_COMMAND);
	smTransCommand.WParam = dwOftPatSum;
	smTransCommand.SParam = 0;
	smTransCommand.LParam = 0;
	smTransCommand.EParam = 0;

	dwOftPatSum = 0;

	if ( smWsockDataServer ) 
		return smWsockDataServer->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );

	return FALSE;
}
#endif

int	LoadOftenFullPattern()
{
	int cnt,cnt2;
	int	ErrorCount;
	char	szBuff[128];

	ErrorCount = 0;

	for (cnt = 0; cnt<MAX_JOBNUM; cnt++)
	{
		for(cnt2=0;cnt2<ARMOR_FILE_MAX;cnt2++) 
		{
			Priston::Text::Copy( szBuff , szArmorDirectory );
			Priston::Text::Append( szBuff, szArmorNumFile[cnt][cnt2] );

			if ( LoadOftenMeshPattern( szBuff )==FALSE )
				ErrorCount++;
		}
	}

	for (cnt = 0; cnt<MAX_JOBNUM; cnt++)
	{
		for(cnt2=0;cnt2<ARMOR_FILE_MAX;cnt2++)
		{
			Priston::Text::Copy( szBuff , szArmorDirectory );
			Priston::Text::Append( szBuff, szArmorNumFile_Comic[cnt][cnt2] );

			if ( LoadOftenMeshPattern( szBuff )==FALSE ) 
				ErrorCount++;
		}
	}


	for(cnt=0;cnt<FACE_MODEL_MAX;cnt++) 
	{
		for(cnt2=0;cnt2<HEAREPOTION_MAX;cnt2++) 		//0,3 머리 미리 올림
		{
			for( int job=1; job<=MAX_JOBNUM; job++ )
			{
				char *head = (*GetJobFaceTable( job ))[cnt][cnt2];
				if ( head && LoadOftenMeshPattern( head )==FALSE )
					ErrorCount++;
			}
		}
	}




	//////////////////// NPC 폴더 ////////////////////
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;

	char	szFindPath[64];
	char	szFilePath[64];

	Priston::Text::Copy( szFindPath , szNpcDirectory );
	Priston::Text::Append( szFindPath , "*.ini" );

	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
		while(1) {
			Priston::Text::Copy( szFilePath , szNpcDirectory );
			Priston::Text::Append( szFilePath, fd.cFileName );

			LoadOftenMeshPattern(szFilePath);

			//다음 파일 찾음
			if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
		}
	}
	FindClose( hFindHandle );


	return ErrorCount;
}

//자주사용하는 모델들 로드
int LoadOftenModels()
{

	return TRUE;
}

char *szOftenNPC[] = {
/*
	"char\\npc\\npc-gard-sword.INI",
	"char\\npc\\npc-gard-spear.INI",
	"char\\npc\\npc-01.ini",
	"char\\npc\\npc-02.INI",
	"char\\npc\\npc-04.ini",
	"char\\npc\\npc-06.ini",
	"char\\npc\\npc-09.ini",
*/
	0
};

//폴더 내의 ini 파일 찿아 읽기
int LoadFolder_Ini( char *szPath , char *szWildCard , char *szChgExt , int OftSave );

int Make_CharAll_SMD()
{
	LoadOftenFullPattern();
	LoadFolder_Ini( "Char\\Npc" , "*.ini" , 0, 0 );
	LoadFolder_Ini( "Char\\Monster" , "*.ini" , 0, 0 );

	return TRUE;
}

//NPC 미리 로딩
int LoadOftenNpc()
{
#ifdef _W_SERVER
	LoadFolder_Ini( "Char\\Npc" , "*.inx" , "ini" , TRUE );
#else
	int cnt = 0;
	while(1) 
	{
		if ( !szOftenNPC[cnt] ) 
			break;
		LoadOftenMeshPattern(szOftenNPC[cnt]);
		cnt++;
	}
#endif

	return TRUE;
}

//얼굴파일 미리 로딩
void StartOftenModelPreloads()
{
    LoadOftenArmor();
    LoadOftenFace();
    LoadOftenItem();
    LoadOftenNpc();
}

int LoadOftenFace()
{
/*
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;

	char	szFindPath[64];
	char	szFilePath[64];

	lstrcpy( szFindPath , szArmorDirectory );
	lstrcat( szFindPath , "*.inf" );

	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
		while(1) {
			lstrcpy( szFilePath , szArmorDirectory );
			lstrcat( szFilePath, fd.cFileName );

			LoadOftenMeshPattern(szFilePath);

			//다음 파일 찾음
			if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
		}
	}
	FindClose( hFindHandle );
*/
	int cnt,cnt2;
	int ErrorCount = 0;

	for(cnt=0;cnt<6;cnt++) 
	{
		//for(cnt2=0;cnt2<3;cnt2++) {					//0,3 머리 미리 올림
		for(cnt2=0;cnt2<HEAREPOTION_MAX;cnt2++) {		//0,3 머리 미리 올림
 			if ( LoadOftenMeshPattern( szModel_FighterFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_MechFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_ArcherFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_PikeFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_KnightFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_AtalantaFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_PristessFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
			if ( LoadOftenMeshPattern( szModel_MagicanFaceName[cnt][cnt2] )==FALSE )
				ErrorCount++;
		}
	}

	if ( ErrorCount ) 
		return FALSE;

	return TRUE;

}

//자주쓰는 갑옷 미리 로딩
int LoadOftenArmor()
{
	int cntW,cntH;
	char szName[128];

	for( cntH=0;cntH<MAX_JOBNUM; cntH++ ) 
	{
		for( cntW=0;cntW<18; cntW++ ) 
		{
			if ( cntW==0 || cntW>=10 ) 
			{
				Priston::Text::Copy( szName , szArmorDirectory );
				Priston::Text::Append( szName , szArmorNumFile[cntH][cntW] );
				LoadOftenMeshPattern( szName  );
			}
		}
	}

	return TRUE;
}

/*----------------------------------------------------------------------------*
*					    자주쓰는 아이템 미리 로딩 
*-----------------------------------------------------------------------------*/
int  LoadOftenItem()
{
	int cnt;
	char szBuff[256];

	for( cnt=0 ; cnt< MAX_ITEM ; cnt++){
		if( sItem[cnt].DorpItem == NULL ) continue;
		std::snprintf(szBuff , Priston::Text::Capacity(szBuff),"Image\\sinImage\\Items\\DropItem\\it%s.ASE",sItem[cnt].DorpItem);

#ifdef _CHECK_MESH
		LoadOftenMeshPatternCheckSum( szBuff  );			//자주쓰는 메시 로드 ( 아이템메쉬 조작검사 기능 추가 )
/*
		FILE  *fp = NULL;
		fp=fopen("c:\\Itemlist.txt","a+t");

		if(fp)
		{
			fprintf(fp,"%s\n",szBuff);
		}
		fclose(fp);
*/
#else
		LoadOftenMeshPattern( szBuff  );
#endif
		if ( sItem[cnt].CODE==(sinGG1|sin01) ) break;		//돈 그림이 마지막
	}

#ifdef _CHECK_MESH
	Send_OftPatSumToDataServer();							//아이템메쉬 조작검사 결과값 전송
#endif

	return TRUE;	
}

//자주쓸 메시 텍스쳐 스왑첵크
int LoadFolder_Ini( char *szPath , char *szWildCard , char *szChgExt , int OftSave )
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;
	char	szFindPath[64];
	char	szFilePath[64];
	char	*lpPath;

	HANDLE hFindHandle2;
	WIN32_FIND_DATA	fd2;
	char	szFindPath2[64];


	Priston::Text::Copy( szFindPath , szPath );
	Priston::Text::Append( szFindPath , "\\*.*" );

	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle!=INVALID_HANDLE_VALUE ) 
	{
		while(1) 
		{
			if ( (fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0 ) 
			{
				std::snprintf( szFindPath2 , Priston::Text::Capacity(szFindPath2), "%s\\%s\\%s" , szPath , fd.cFileName , szWildCard );

				hFindHandle2 = FindFirstFile( szFindPath2 , &fd2 );
				if ( hFindHandle2!=INVALID_HANDLE_VALUE ) 
				{
					while(1) 
					{
						std::snprintf( szFilePath , Priston::Text::Capacity(szFilePath), "%s\\%s\\%s" , szPath , fd.cFileName , fd2.cFileName );

						if ( OftSave )
						{
							const bool talkModel = Priston::ModelIndex::IsTalkModelFile( szFilePath , fd2.nFileSizeLow );
							//자주 쓰기 기록

							if ( szChgExt )
								lpPath = ChangeFileExt( szFilePath , szChgExt );
							else
								lpPath = 0;
							
							if ( !lpPath ) 
								lpPath = szFilePath;

							Priston::Text::Copy( szFilePath , lpPath );

							if ( !talkModel )
								LoadOftenMeshPattern(szFilePath);
						}
						else 
						{
							//단순 테스트
                            try { Priston::Assets::LoadCharacterModel(szFilePath); }
                            catch (const std::exception &error)
                            {
                                Log::getInstance()->output(LOG_ERROR, "Model conversion failed: %s: %s", szFilePath, error.what());
                            }
						}

						if ( FindNextFile( hFindHandle2 , &fd2 )==FALSE ) 
							break;
					}
					FindClose( hFindHandle2 );
				}
			}

			//다음 파일 찾음
			if ( FindNextFile( hFindHandle , &fd )==FALSE ) 
				break;
		}
		FindClose( hFindHandle );
	}

	return TRUE;
}
