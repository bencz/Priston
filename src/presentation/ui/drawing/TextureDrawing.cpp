#include "platform/Types.h"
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


int psSetDefaultRenderState()
{
	// Turn on Z-buffering

	renderDevice.SetDepthTestEnabled(TRUE);
	renderDevice.SetDepthWriteEnabled(TRUE);
	//renderDevice.SetDepthTestEnabled(true);//TRUE );

	// null out the texture handle

	// turn on dithering

	renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Wrap);

	// Priston::Render::UiSamplingMode::Linear
 
	renderDevice.SetSpecularEnabled(TRUE);


	renderDevice.SetBlendEnabled(TRUE);
	renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
	renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);

	Priston::Render::projectedGeometry.AlphaTestDepth = 60;

	renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Linear);
	renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Linear);

//		renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
//     renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);

		
		return TRUE;
}

int psSetDefaultRenderState_PointFilter()
{
	// Turn on Z-buffering
	renderDevice.SetDepthTestEnabled(TRUE);
	renderDevice.SetDepthWriteEnabled(TRUE);
	//	renderDevice.SetDepthTestEnabled(true);//TRUE );


	// null out the texture handle

	// turn on dithering

	renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Wrap);

	// Priston::Render::UiSamplingMode::Linear
 
	renderDevice.SetSpecularEnabled(TRUE);


	renderDevice.SetBlendEnabled(TRUE);
	renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
	renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);

	Priston::Render::projectedGeometry.AlphaTestDepth = 60;

	renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
	renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);
		
	return TRUE;
}

//그림 출력
int psDrawTexImage( Priston::Render::TextureReference *hTexHandle , float x, float y, float w, float h ,
				   float fx, float fy, float fw, float fh, int Transp , int specular)
{
	
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= RGBA_MAKE( 255,255,255,Transp );
		tlVertex[cnt].specular  =  RGBA_MAKE( specular,specular,specular,0 );
		tlVertex[cnt].sz = 0;
	}

	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = fx;
	tlVertex[0].tv = fy;

	tlVertex[1].sx = x;
	tlVertex[1].sy = y+h;
	tlVertex[1].tu = fx;
	tlVertex[1].tv = fh;

	tlVertex[2].sx = x+w;
	tlVertex[2].sy = y;
	tlVertex[2].tu = fw;
	tlVertex[2].tv = fy;

	tlVertex[3].sx = x+w;
	tlVertex[3].sy = y+h;
	tlVertex[3].tu = fw;
	tlVertex[3].tv = fh;
	
	//뒤집힌면 그리기
	if (renderDevice.IsDevice() != NULL)
	{

		psSetDefaultRenderState();

		renderDevice.SetTexture(0, hTexHandle);

		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4);

	}
	return TRUE;
}

//그림 출력
int psDrawTexImage_Point( Priston::Render::TextureReference *hTexHandle , float x, float y, float w, float h ,
				   float fx, float fy, float fw, float fh, int Transp , int specular)
{
	
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= RGBA_MAKE( 255,255,255,Transp );
		tlVertex[cnt].specular  =  RGBA_MAKE( specular,specular,specular,0 );
		tlVertex[cnt].sz = 0;
	}

	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = fx;
	tlVertex[0].tv = fy;

	tlVertex[1].sx = x;
	tlVertex[1].sy = y+h;
	tlVertex[1].tu = fx;
	tlVertex[1].tv = fh;

	tlVertex[2].sx = x+w;
	tlVertex[2].sy = y;
	tlVertex[2].tu = fw;
	tlVertex[2].tv = fy;

	tlVertex[3].sx = x+w;
	tlVertex[3].sy = y+h;
	tlVertex[3].tu = fw;
	tlVertex[3].tv = fh;
	
	//뒤집힌면 그리기
	if (renderDevice.IsDevice() != NULL)
	{

		psSetDefaultRenderState_PointFilter();

		renderDevice.SetTexture(0, hTexHandle);

		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4);

	}
	return TRUE;
}

//그림 출력
int psDrawTexImage2( Priston::Render::TextureReference *hTexHandle , float *x, float *y, float fx, float fy, float fw, float fh, int Transp , int specular)
{
	
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= RGBA_MAKE( 255,255,255,Transp );
		tlVertex[cnt].specular  =  RGBA_MAKE( specular,specular,specular,0 );
		tlVertex[cnt].sz = 0;
	}

	tlVertex[0].sx = x[0];
	tlVertex[0].sy = y[0];
	tlVertex[0].tu = fx;
	tlVertex[0].tv = fy;

	tlVertex[1].sx = x[1];
	tlVertex[1].sy = y[1];
	tlVertex[1].tu = fx;
	tlVertex[1].tv = fh;

	tlVertex[2].sx = x[2];
	tlVertex[2].sy = y[2];
	tlVertex[2].tu = fw;
	tlVertex[2].tv = fy;

	tlVertex[3].sx = x[3];
	tlVertex[3].sy = y[3];
	tlVertex[3].tu = fw;
	tlVertex[3].tv = fh;




////////////////////////////

/*
	tlVertex[0].sx = x[0];
	tlVertex[0].sy = y[0];
	tlVertex[0].tu = fx;
	tlVertex[0].tv = fy;

	tlVertex[1].sx = x[0];
	tlVertex[1].sy = y[0]+16;
	tlVertex[1].tu = fx;
	tlVertex[1].tv = fh;

	tlVertex[2].sx = x[0]+16;
	tlVertex[2].sy = y[0];
	tlVertex[2].tu = fw;
	tlVertex[2].tv = fy;

	tlVertex[3].sx = x[0]+16;
	tlVertex[3].sy = y[0]+16;
	tlVertex[3].tu = fw;
	tlVertex[3].tv = fh;
*/
	
	if (renderDevice.IsDevice() != NULL)
	{

		psSetDefaultRenderState();

		renderDevice.SetTexture(0, hTexHandle);

		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4);
	}
	return TRUE;
}


