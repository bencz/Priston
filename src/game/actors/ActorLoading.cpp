#include "core/text/BoundedText.h"
#include <cstdio>
#include "game/world/Stage.h"
#include "assets/models/PatternCache.h"
#include "assets/models/FieldModels.h"
#include "core/diagnostics/Log.h"
#include <cstdio>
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

namespace
{
// An actor's models join the model list of the field the player stands in (FieldModels), for later visits.
void NoteActorModels(const char *body, const char *head)
{
#ifndef _W_SERVER
    if (ServerMode || !lpCurPlayer || lpCurPlayer->OnStageField < 0 || lpCurPlayer->OnStageField > 1 ||
        !StageField[lpCurPlayer->OnStageField])
        return;
    const char *field = StageField[lpCurPlayer->OnStageField]->szName;
    Priston::Assets::NoteFieldModel(field, body);
    if (head && head[0])
        Priston::Assets::NoteFieldModel(field, head);
#else
    (void)body;
    (void)head;
#endif
}
}
int AddLoaderStage( Priston::World::Stage *lpStage , char *szName )
{
	int cnt = smLoaderEnd & DATALOADER_MASK;

	smLoaderEnd++;

	smLoader[cnt].lpStage		= lpStage;
	smLoader[cnt].lpChar		= 0;
	smLoader[cnt].lpItem		= 0;
	smLoader[cnt].Cancel		= 0;
	smLoader[cnt].Result 		= 0;
	Priston::Text::Copy( smLoader[cnt].szLoadName , szName );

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
	Priston::Text::Copy( smLoader[cnt].szLoadName , szName );

	if ( szName2 ) 
		Priston::Text::Copy( smLoader[cnt].szLoadName2 , szName2 );
	else
		smLoader[cnt].szLoadName2[0] = 0;

	smLoader[cnt].lpChar->PatLoading = TRUE;

	//모델 로딩을 위한 쓰레드 생성
	CreateLoaderThread();

	// CreateLoaderThread currently completes the request synchronously.
	return smLoader[cnt].Result;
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
	Priston::Text::Copy( smLoader[cnt].szLoadName , szName );

	smLoader[cnt].lpItem->PatLoading = TRUE;

	//모델 로딩을 위한 쓰레드 생성
	CreateLoaderThread();

	return smLoader[cnt].Result;
}

DWORD WINAPI smLoaderThreadProc( void *pInfo )
{
//	HANDLE	hThread;

	int	cnt;
//	int Result;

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

        const auto lighting = smLib3d::AseStageLighting{{smConfig.MapLightVector.x, smConfig.MapLightVector.y, smConfig.MapLightVector.z}, smConfig.MapBright, smConfig.MapContrast};
        if (Priston::World::LoadStage(*smLoader[cnt].lpStage, smLoader[cnt].szLoadName, lighting))
        {
            if (renderDevice.IsDevice()) renderDevice.PreloadStage(*smLoader[cnt].lpStage);
            smLoader[cnt].Result = TRUE;
        }
			//로딩 표시종료
		CloseDispLoading();
	}

	//아이템 로드
    if (auto *item = smLoader[cnt].lpItem)
    {
        item->PatLoading = TRUE;
        try
        {
            auto model = Priston::Assets::LoadCharacterModel(smLoader[cnt].szLoadName);
            item->SetModel(std::move(model));
            std::snprintf(item->szModelName, sizeof(item->szModelName), "%s", smLoader[cnt].szLoadName);
            item->DisplayFlag = TRUE;
            smLoader[cnt].Result = TRUE;
        }
        catch (const std::exception &error)
        {
            Log::getInstance()->output(LOG_ERROR, "Item model load failed: %s: %s",
                smLoader[cnt].szLoadName, error.what());
            smLoader[cnt].Result = FALSE;
        }
        item->PatLoading = FALSE;
    }

    if (auto *actor = smLoader[cnt].lpChar)
    {
        actor->PatLoading = TRUE;
        try
        {
            auto body = Priston::Assets::LoadCharacterModel(smLoader[cnt].szLoadName);
            const bool embeddedHead = body->metadata.szSubModelFile[0] != 0;
            const char *headPath = embeddedHead ? body->metadata.szSubModelFile : smLoader[cnt].szLoadName2;
            std::shared_ptr<const Priston::Assets::CharacterModel> head;
            if (headPath[0])
            {
                try { head = Priston::Assets::LoadCharacterModel(headPath); }
                catch (const std::exception &error)
                {
                    Log::getInstance()->output(LOG_ERROR, "Secondary model load failed: %s: %s", headPath, error.what());
                }
            }
            const bool hasHead = bool(head);
            actor->SetModels(std::move(body), std::move(head));
            std::snprintf(actor->smCharInfo.szModelName, sizeof(actor->smCharInfo.szModelName), "%s", smLoader[cnt].szLoadName);
            std::snprintf(actor->smCharInfo.szModelName2, sizeof(actor->smCharInfo.szModelName2), "%s", embeddedHead || !hasHead ? "" : smLoader[cnt].szLoadName2);
            actor->Flag = actor->DisplayFlag = TRUE;
            NoteActorModels(smLoader[cnt].szLoadName, actor->smCharInfo.szModelName2);
            smLoader[cnt].Result = TRUE;
        }
        catch (const std::exception &error)
        {
            Log::getInstance()->output(LOG_ERROR, "Character model load failed: %s: %s",
                smLoader[cnt].szLoadName, error.what());
            if (!ServerMode) DisconnectFlag = dwPlayTime;
            smLoader[cnt].Result = FALSE;
        }
        actor->PatLoading = FALSE;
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
    InitLoader();
    InitializeCriticalSection(&cLoadSection);
    return TRUE;
}

int ClosePatterns()
{
    Priston::Assets::ClearFieldModels();
    Priston::Assets::ClearPreloadedModels();
    Priston::Assets::ClearModelCache();
    return TRUE;
}

int SetLoadPattern(smCHAR *actor, char *name, char *headName, POINT3D *position, POINT3D *angle)
{
    try
    {
        auto body = Priston::Assets::LoadCharacterModel(name);
        const bool embeddedHead = body->metadata.szSubModelFile[0] != 0;
        const char *headPath = embeddedHead ? body->metadata.szSubModelFile : headName;
        std::shared_ptr<const Priston::Assets::CharacterModel> head;
        if (headPath && headPath[0])
        {
            try { head = Priston::Assets::LoadCharacterModel(headPath); }
            catch (const std::exception &error)
            {
                Log::getInstance()->output(LOG_ERROR, "Secondary model load failed: %s: %s", headPath, error.what());
            }
        }
        const bool hasHead = bool(head);
        actor->Init();
        if (position && angle) actor->SetPosi(position->x, position->y, position->z, angle->x, angle->y, angle->z);
        actor->SetModels(std::move(body), std::move(head), smCHAR::ModelLoadMode::Initial);
        actor->DisplayFlag = TRUE;
        std::snprintf(actor->smCharInfo.szModelName, sizeof(actor->smCharInfo.szModelName), "%s", name);
        std::snprintf(actor->smCharInfo.szModelName2, sizeof(actor->smCharInfo.szModelName2), "%s", !embeddedHead && hasHead ? headName : "");
        return TRUE;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Character model load failed: %s: %s", name, error.what());
        return FALSE;
    }
}

int SetLoadPattern( smCHAR *smChar , char *szName , POINT3D *Posi , POINT3D *Angle )
{
	return SetLoadPattern( smChar , szName , 0, Posi , Angle );
}

int smCHAR::SetLoadPattern( char *szName )
{
	const int loaded = AddLoaderPattern(this, szName);
	if (!loaded && !BodyModel)
	{
		Flag = 0;
		DisplayFlag = FALSE;
	}
	return loaded;

}

