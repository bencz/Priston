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


int RainMaterial[4][8];


int InitWeatherSystem()
{
	if ( smConfig.TextureQuality>=2 ) return FALSE;

	RainMaterial[0][0] =  CreateTextureMaterial( "rain\\ll.bmp" , 0, TRUE ,FALSE , FALSE , SMMAT_BLEND_ADDCOLOR );

	RainMaterial[1][0] =  CreateTextureMaterial( "rain\\45rain01.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[1][1] =  CreateTextureMaterial( "rain\\45rain02.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[1][2] =  CreateTextureMaterial( "rain\\45rain03.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[1][3] =  CreateTextureMaterial( "rain\\45rain04.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[1][4] =  CreateTextureMaterial( "rain\\45rain05.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[1][5] =  CreateTextureMaterial( "rain\\45rain06.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	RainMaterial[2][0] =  CreateTextureMaterial( "rain\\80rain01.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[2][1] =  CreateTextureMaterial( "rain\\80rain02.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[2][2] =  CreateTextureMaterial( "rain\\80rain03.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[2][3] =  CreateTextureMaterial( "rain\\80rain04.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[2][4] =  CreateTextureMaterial( "rain\\80rain05.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[2][5] =  CreateTextureMaterial( "rain\\80rain06.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	RainMaterial[3][0] =  CreateTextureMaterial( "rain\\90rain01.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[3][1] =  CreateTextureMaterial( "rain\\90rain02.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[3][2] =  CreateTextureMaterial( "rain\\90rain03.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[3][3] =  CreateTextureMaterial( "rain\\90rain04.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[3][4] =  CreateTextureMaterial( "rain\\90rain05.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );
	RainMaterial[3][5] =  CreateTextureMaterial( "rain\\90rain06.tga" ,0 , TRUE ,FALSE , FALSE , SMMAT_BLEND_ALPHA );

	return TRUE;
}


extern int WeatherMode;

int DrawWeather( int ax )
{
/*
	if ( WeatherMode==2 ) {
		if ( Thunder==0 && (Draw2DCounter&0x1FF)==0x80 ) {
			Thunder = timeGetTime();
			if ( ((Thunder>>4)&1 )==0 ) {
				PlayWav2( 2 , 0 , 400 , 2205 );
			}
			else 
				Thunder=0;
		}
	}
*/

	if ( smConfig.TextureQuality>=2 ) return FALSE;

	smFACE2D face2d;

	int tm;
	float fx;
	int RainMode;

	if ( ax<ANGLE_45-256 ) RainMode = 0;
	else {
		if ( ax>ANGLE_45+256 ) RainMode = 3;
		else {
			if ( ax>ANGLE_45 ) RainMode = 2;
			else RainMode = 1;
		}
	}

	if ( WeatherMode==2 ) {

		if ( lpCurPlayer->OnStageField>=0 && 
			( StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_DUNGEON ||
			StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_ROOM ) )
			return TRUE;
//	if ( WeatherMode<0 ) {
//	if ( WeatherMode>=0 ) {
		//비오는 날씨 그림
/*
	if ( Thunder ) {
		tm = timeGetTime();
		if ( (Thunder+1000)<tm ) Thunder = 0;

		tm = ( tm>>1 )&0x7F;
		smRender.Color_R = tm;
		smRender.Color_G = tm;
		smRender.Color_B = tm;

	}
	else {
		smRender.Color_R = -32;
		smRender.Color_G = -32;
		smRender.Color_B = -32;
	}
*/


	Priston::Render::projectedGeometry.Init();

	switch( RainMode ) {
	case 0:
		tm = timeGetTime();
		tm = ( tm>>2 )&0x3FF;
		fx = ((float)tm)/256;
/*
		face2d.TexRect.left = fx;
		face2d.TexRect.right = fx+4;
		face2d.TexRect.top = fx;
		face2d.TexRect.bottom = fx+0.8;
		face2d.width  = WinSizeX;
		face2d.height = WinSizeY;
		face2d.Transparency = 255;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 64*6;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][0];
		smRender.AddFace2D_Direct ( &face2d );
*/
		tm = timeGetTime();
		tm = ( tm )&0x3FF;
		fx = ((float)tm)/256;

		face2d.TexRect.left = fx;
		face2d.TexRect.right = fx+3;
		face2d.TexRect.top = fx;
		face2d.TexRect.bottom = fx+0.5f;
		face2d.width  = WinSizeX;
		face2d.height = WinSizeY;
		face2d.Transparency = 255;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][0];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		break;

	case 1:
		tm = timeGetTime()>>6;

		face2d.TexRect.left = 1;
		face2d.TexRect.right = 0;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY;
		face2d.Transparency = 160;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][tm%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		face2d.TexRect.left = 0;
		face2d.TexRect.right = 1;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY;
		face2d.Transparency = 160;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = WinSizeX/2;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][(tm+3)%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );
		break;

	case 2:

		tm = timeGetTime()>>6;

		face2d.TexRect.left = 1;
		face2d.TexRect.right = 0;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][tm%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		face2d.TexRect.left = 0;
		face2d.TexRect.right = 1;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = WinSizeX/2;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][(tm+3)%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );
		break;

	case 3:
		tm = timeGetTime()>>6;

		face2d.TexRect.left = 0;
		face2d.TexRect.right = 1;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY/2;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][tm%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		face2d.TexRect.left = 1;
		face2d.TexRect.right = 0;
		face2d.TexRect.top = 0;
		face2d.TexRect.bottom = 1;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY/2;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = WinSizeX/2;
		face2d.z = 0;
		face2d.y = 0;
		face2d.MatNum = RainMaterial[RainMode][(tm+3)%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		/////////////////////////////////////////////////
		face2d.TexRect.left = 0;
		face2d.TexRect.right = 1;
		face2d.TexRect.top = 1;
		face2d.TexRect.bottom = 0;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY/2;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = 0;
		face2d.z = 0;
		face2d.y = WinSizeY>>1;
		face2d.MatNum = RainMaterial[RainMode][(tm+1)%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

		face2d.TexRect.left = 1;
		face2d.TexRect.right = 0;
		face2d.TexRect.top = 1;
		face2d.TexRect.bottom = 0;
		face2d.width  = WinSizeX/2;
		face2d.height = WinSizeY/2;
		face2d.Transparency = 128;
		face2d.r = 255; face2d.g = 255; face2d.b = 255;
		face2d.x = WinSizeX/2;
		face2d.z = 0;
		face2d.y = WinSizeY>>1;
		face2d.MatNum = RainMaterial[RainMode][(tm+4)%6];
		Priston::Render::projectedGeometry.AddFace2D_Direct ( &face2d );

	}

		Priston::Render::projectedGeometry.SetClipStates( 0 );
		Priston::Render::projectedGeometry.ClipRendFace();							// 전체 렌더링 페이스를 클리핑
		Priston::Render::projectedGeometry.RenderD3D();
	}

	return TRUE;
}



