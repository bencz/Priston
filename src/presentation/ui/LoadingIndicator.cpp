#include "core/diagnostics/GameLog.h"
#include <climits>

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


UiImageHandle loadingLampSurface = nullptr;
int DispLoading = FALSE;
int loadingLampFrame = 0;

static int PresentLoadingLamp()
{
	if (!DispLoading || !loadingLampSurface || !renderDevice.IsDevice())
		return FALSE;

	const int screenWidth = renderDevice.GetScreenWidth();
	const int screenHeight = renderDevice.GetScreenHeight();
	if (screenWidth <= 0 || screenHeight <= 0)
		return FALSE;

	const float scaleX = static_cast<float>(screenWidth) / 800.0f;
	const float scaleY = static_cast<float>(screenHeight) / 600.0f;
	const float scale = scaleX < scaleY ? scaleX : scaleY;
	const int width = static_cast<int>(73.0f * scale + 0.5f);
	const int height = static_cast<int>(20.0f * scale + 0.5f);
	const int bottomMargin = static_cast<int>(60.0f * scale + 0.5f);

	RECT source = { 0, loadingLampFrame * 20, 73, loadingLampFrame * 20 + 20 };
	RECT destination = {
		(screenWidth - width) / 2,
		screenHeight - bottomMargin - height,
		(screenWidth + width) / 2,
		screenHeight - bottomMargin
	};

	EnterCriticalSection(&cDrawSection);
	const HRESULT drawResult = renderDevice.DrawImage(&destination, loadingLampSurface, &source, false);
	const int presentResult = SUCCEEDED(drawResult) ? renderDevice.Flip() : FALSE;
	LeaveCriticalSection(&cDrawSection);

	loadingLampFrame ^= 1;
	return presentResult;
}

int InitLoadingLamp(HWND)
{
	Utils_Log(LOG_DEBUG, "InitLoadingLamp");
	if (loadingLampSurface)
		loadingLampSurface->Release();
	loadingLampSurface = LoadUiImage("image\\loadimg.bmp");
	loadingLampFrame = 0;
	return loadingLampSurface ? TRUE : FALSE;
}

int CloseLoadingLamp()
{
	DispLoading = FALSE;
	if (loadingLampSurface)
	{
		loadingLampSurface->Release();
		loadingLampSurface = nullptr;
	}
	return TRUE;
}

int OpenDispLoading()
{
	if (!loadingLampSurface)
		return FALSE;
	DispLoading = TRUE;
	return PresentLoadingLamp();
}

int CloseDispLoading()
{
	DispLoading = FALSE;
	return TRUE;
}



