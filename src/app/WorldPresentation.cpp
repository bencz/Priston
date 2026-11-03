#define _SINBARAM
#if defined(_WIN32)
#include <winsock2.h>
#include <oleauto.h>
#endif
#include <windows.h>
#include "platform/Types.h"
#include "render/settings/GraphicsSettings.h"
#include <algorithm>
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
#include "game/world/field.h"
#include "app/HoLinkHeader.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "app/ApplicationFrameState.h"

extern int DispPolyCnt;
#include "presentation/ui/GameHud.h"
#include <chrono>
#include <cstdlib>
#include "app/WorldPresentation.h"
#include "core/diagnostics/Log.h"
#include "render/scene/RenderMesh.h"
#include "presentation/ui/maps/FullZoomMap.h"
#include "game/world/action/ActionGame.h"
#include "presentation/effects/particle.h"
#include "presentation/environment/EnvironmentLighting.h"
#include "presentation/environment/WeatherPresentation.h"
#include "presentation/environment/RainPresentation.h"
#include "render/shared/Photometry.h"
#include "game/world/WeatherSchedule.h"
#include "Sound/Dxwav.h"
#include "presentation/environment/PhotometricExposure.h"

namespace
{
Priston::Presentation::WeatherPresentation ShownWeather;

// The field's weather: playmain's WeatherMode (0 clear, 1 overcast, 2 rain, by the original's window and the field's
// rules) with the cycle's kind, density and wind; clear where the weather never comes, which WeatherMode, kept across
// a warp, does not tell.
Priston::Game::World::WeatherState FieldWeather()
{
	using namespace Priston::Game::World;
	WeatherState scheduled = WeatherAt( dwGameWorldTime );
	if ( WeatherMode==0 || !lpCurPlayer || !FieldTakesWeather( lpCurPlayer->OnStageField ) )
		return {};
	if ( WeatherMode==1 || !scheduled.Raining() )
		return { WeatherKind::Overcast , 0 , scheduled.windHeading , scheduled.wind };
	return scheduled;
}

// A raindrop's light: the sky's plus kRainSunShare of the sun on a white surface, and at least the light of a white
// surface at kRainLeastLight of the metered level (a night's rain still catches the town's light).
constexpr float kRainSunShare = 0.25f;
constexpr float kRainLeastLight = 0.07f;

// The frame's rain over the open fields, through the world camera at (x, y, z) turned by (ax, ay, az); its splashes
// land on the field's highest surfaces (the roofs too). The occlusion map and the camera follow every frame, dry or
// not, so a rain that begins finds them current.
void DrawFieldRain( int x, int y, int z, int ax, int ay, int az, const Priston::Render::EnvironmentLightingFrame &light,
	const Priston::Presentation::WeatherPresentation &weather, float seconds )
{
	static Priston::Presentation::RainPresentation rain;
	static unsigned int stages = 0;
	static bool open = false;
	if ( !light.enabled || !lpCurPlayer || !FieldTakesWeather( lpCurPlayer->OnStageField ) )
	{
		if ( open )
			rain.ResetField();
		open = false;
		return;
	}
	if ( !open || stages!=StageCollisionGeneration )
	{
		rain.ResetField();
		stages = StageCollisionGeneration;
		open = true;
	}
	using namespace Priston::Render::Photometry;
	const float metered = Luminance( light.ambient ) + Luminance( light.sunlight )*std::max( light.toSun[1] , 0.0f );
	float radiance[3];
	for ( int channel=0; channel<3; channel++ )
		radiance[channel] = std::max( light.ambient[channel] + kRainSunShare*light.sunlight[channel] ,
			kRainLeastLight*metered );
	const auto surface = []( float worldX , float worldZ ) {
		int highest = -200*fONE;
		for ( int index=0; index<2; index++ )
			if ( smGameStage[index] )
				highest = std::max( highest , smGameStage[index]->GetHeight( static_cast<int>( worldX*fONE ) ,
					static_cast<int>( worldZ*fONE ) ) );
		return highest>-200*fONE ? static_cast<float>( highest )/fONE : Priston::Render::kRainNoSurface;
	};
	const POINT3D across = RotateLocation( fONE , 0 , 0 , 0 , ay , 0 );
	const float acrossLength = std::max( std::hypot( static_cast<float>( across.x ) , static_cast<float>( across.z ) ) , 1.0f );
	const float right[3] = { static_cast<float>( across.x )/acrossLength , 0.0f , static_cast<float>( across.z )/acrossLength };
	const float eye[3] = { static_cast<float>( x )/fONE , static_cast<float>( y )/fONE , static_cast<float>( z )/fONE };
	const float player[3] = { static_cast<float>( lpCurPlayer->pX )/fONE , static_cast<float>( lpCurPlayer->pY )/fONE ,
		static_cast<float>( lpCurPlayer->pZ )/fONE };
	const auto &frame = rain.Update( eye , player , right , seconds , weather.Rain() , weather.Wind() , radiance , surface );
	renderDevice.DrawRain( frame , POINT3D{ x , y , z } , POINT3D{ ax , ay , az } );
}
}

float ShownRain()
{
	return ShownWeather.Rain();
}

void smPlayD3D( int x, int y, int z, int ax, int ay, int az )
{
	eCAMERA_TRACE	eTrace;
	int	ap;

	DispPolyCnt = 0;

	if (!renderDevice.IsDevice())
	{
		//Lost connection termination surfaces
		DisconnectFlag = dwPlayTime;
		quit = TRUE;

		RestoreFlag = TRUE;
		return;
	}
	else
	{
		if ( RestoreFlag )
		{
			RestoreAll();
			RestoreFlag = FALSE;
		}
	}

	SetRendSight();		//Rendering vision set

	if ( (dwDebugBack^dwDebugXor)==0 )
	{
		if ( smConfig.DebugMode ) 
		{
			//Hacking attempt automatic user notification
			SendSetHackUser( TRUE );
			smConfig.DebugMode = 0;
		}
	}

	int Mapfl;
	int cy;
	int mapY;

	Mapfl = 0;
	cy = y+16*fONE;

	if ( !DebugPlayer )
	{
		if ( smGameStage[0] )
		{
			mapY = (smGameStage[0]->GetHeight( x , z ));
			if ( y<mapY )
			{
				y = mapY;
				y +=8<<FLOATNS;
			}
			if ( mapY>CLIP_OUT ) Mapfl++;
		}
		if ( smGameStage[1] )
		{
			mapY = (smGameStage[1]->GetHeight( x , z ));
			if ( y<mapY )
			{
				y = mapY;
				y +=8<<FLOATNS;
			}
			if ( mapY>CLIP_OUT ) 
				Mapfl++;
		}
	}


	Priston::Render::projectedGeometry.Color_R = BrCtrl;
	Priston::Render::projectedGeometry.Color_G = BrCtrl;
	Priston::Render::projectedGeometry.Color_B = BrCtrl;
	Priston::Render::projectedGeometry.Color_A = BrCtrl;

	Priston::Render::projectedGeometry.Color_R = -DarkLevel+BackColor_R;
	Priston::Render::projectedGeometry.Color_G = -DarkLevel+BackColor_G;
	Priston::Render::projectedGeometry.Color_B = -DarkLevel+BackColor_B;


	if( dwM_BlurTime && PostEffectsEnabled() )
	{
		if ( dwM_BlurTime<dwPlayTime ) 
		{
			dwM_BlurTime = 0;
			SetFilterEffect( FILTER_EFFECT_SET_BRIGHT_CONTRAST, 160 );
			SetFilterEffect( FILTER_EFFECT_DEL_MOTION_BLUR, 0 );
		}
	}


	renderDevice.ClearViewport(Priston::Render::ClearTarget::ColorAndDepth);

	y += (32<<FLOATNS);

	if( anx <= 40 && dist <= 100 )
		y -= ((110-dist) << FLOATNS);

	TraceTargetPosi.x = x;
	TraceTargetPosi.y = y;
	TraceTargetPosi.z = z;

	if ( AutoCameraFlag )
	{

		TraceCameraMain();

		x = TraceCameraPosi.x;
		y = TraceCameraPosi.y;
		z = TraceCameraPosi.z;
	}


	int ey = lpCurPlayer->pY + (32*fONE);
	if( anx <= 40 && dist <= 100 ) 
		ey += ((100-dist) * fONE);

	ActionGameMode = FALSE;


	if ( lpCurPlayer && lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_ACTION ) 
	{
		//Side-scrolling action mode
		x = lpCurPlayer->pX;
		y = StageField[ lpCurPlayer->OnStageField ]->ActionCamera.FixPos.y+80*fONE;
		z = StageField[ lpCurPlayer->OnStageField ]->ActionCamera.FixPos.z*fONE;

		if ( x<StageField[ lpCurPlayer->OnStageField ]->ActionCamera.LeftX*fONE ) x= StageField[ lpCurPlayer->OnStageField ]->ActionCamera.LeftX*fONE;
		else if ( x>StageField[ lpCurPlayer->OnStageField ]->ActionCamera.RightX*fONE ) x=StageField[ lpCurPlayer->OnStageField ]->ActionCamera.RightX*fONE;

		MakeTraceMatrix( &eTrace, x,y,z, x, lpCurPlayer->pY , 326711*fONE );

		ax = eTrace.AngX;
		ay = eTrace.AngY;
		Priston::Render::projectedGeometry.OpenCameraPosi( x,y,z, &eTrace.eRotMatrix );

		ActionGameMode = TRUE;
	}
	else if ( !DebugPlayer )
	{
		MakeTraceMatrix( &eTrace, x,y,z, lpCurPlayer->pX, ey, lpCurPlayer->pZ );

		ax = eTrace.AngX;
		ay = eTrace.AngY;
		Priston::Render::projectedGeometry.OpenCameraPosi( x,y,z, &eTrace.eRotMatrix );
	}

	Priston::Render::projectedGeometry.ClearLight();

	if ( DarkLevel>0 )
	{
		ap = DarkLevel+(DarkLevel>>2);

		if ( StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_DUNGEON ) 
		{
			DarkLightRange = 400*fONE;		//320
			ap = DarkLevel;
		}
		else
			DarkLightRange = 260*fONE;		//220


		if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_VILLAGE ) 
		{
			//ap = (ap*190)>>8;
			//smRender.AddDynamicLight( lpCurPlayer->pX,lpCurPlayer->pY+32*fONE,lpCurPlayer->pZ, ap,ap,ap,0, DarkLightRange );
		}
		else
			Priston::Render::projectedGeometry.AddDynamicLight( lpCurPlayer->pX,lpCurPlayer->pY+32*fONE,lpCurPlayer->pZ, ap,ap,ap,0, DarkLightRange );
	}

	DynLightApply();	//Renderer applied to dynamic light

	DrawSky( x,  y,  z,  ax, ay, az );	

	// Publish the resolved outdoor-light state from the real game clock and field.
	// The renderer owns shadow resources only; playmain and HoSky keep ownership
	// of time, weather, texture switching and field rules.
	Priston::Render::DirectionalShadowFrame directionalShadow;
	Priston::Render::EnvironmentLightingFrame environmentLight;
	auto &weather = ShownWeather;
	static bool weatherShown = false;
	static auto environmentTimestamp = std::chrono::steady_clock::now();
	const auto environmentNow = std::chrono::steady_clock::now();
	const float environmentSeconds = std::chrono::duration<float>(environmentNow - environmentTimestamp).count();
	if ( weatherShown )
		weather.Update( FieldWeather() , smConfig.WeatherSwitch!=0 , environmentSeconds );
	else
		weather.Snap( FieldWeather() , smConfig.WeatherSwitch!=0 );
	weatherShown = true;
	environmentTimestamp = environmentNow;
	for ( const float volume : weather.Thunders() )
		PlayWav2( 2 , 0 , static_cast<DWORD>( 400.0f*volume ) );
	POINT3D authoredLightDirection{};
	POINT3D resolvedLightDirection{};
	float resolvedSunDirection[3] = {};
	smGetAuthoredRendLightVect(&authoredLightDirection);
	resolvedLightDirection = authoredLightDirection;
	// One synchronized sample drives color, sun direction and shadow eligibility.
	const float environmentMinute = GetInterpolatedGameTimeOfDayMinutes();
	// Outdoors the photometric daylight sets the exposure; interiors keep the
	// classic day and night levels.
	float sceneExposure = Priston::Presentation::PhotometricExposure(
		Priston::Presentation::PhotometricExposureEv100(DarkLevel, Priston::Presentation::kDaylightEv100));
	if(lpCurPlayer && lpCurPlayer->OnStageField >= 0 &&
		lpCurPlayer->OnStageField < 2 && StageField[lpCurPlayer->OnStageField])
	{
		const int fieldState = StageField[lpCurPlayer->OnStageField]->State;
		const bool outdoor = fieldState != FIELD_STATE_DUNGEON &&
			fieldState != FIELD_STATE_ROOM && fieldState != FIELD_STATE_ACTION;
		if(outdoor)
		{
			environmentLight = Priston::Presentation::ResolveEnvironmentLighting(
				environmentMinute, weather.Cloud(), weather.Rain(), weather.SunBreak(), weather.Flash());
			environmentLight.skyFlash = weather.Flash();
			environmentLight.skyFlashAzimuth = weather.FlashAzimuth();
			const int colorBase[3] = {-DarkLevel + BackColor_R, -DarkLevel + BackColor_G, -DarkLevel + BackColor_B};
			for(int channel = 0; channel < 3; ++channel)
				environmentLight.colorBase[channel] = static_cast<float>(colorBase[channel]);
			environmentLight.haze = 1.0f - std::clamp(StageField[lpCurPlayer->OnStageField]->HazeReduction, 0.0f, 1.0f);
			environmentLight.mist = Priston::Render::MorningMist(
				MorningMistStrength(*StageField[lpCurPlayer->OnStageField]), environmentMinute);
			environmentLight.sky = environmentLight.sky && PhysicalSkyShown();
			environmentLight.skyCloudCover = PhysicalSkyCloudCover();
			const int nightSky = StageField[lpCurPlayer->OnStageField]->BackImageCode[2];
			environmentLight.skyAurora = nightSky == FIELD_BACKIMAGE_NIGHTIRON1 || nightSky == FIELD_BACKIMAGE_NIGHTIRON2;
			sceneExposure = environmentLight.exposure;
		}
		if(outdoor)
		{
			for(int axis = 0; axis < 3; ++axis)
				resolvedSunDirection[axis] = environmentLight.toSun[axis];
			const float authoredX = static_cast<float>(authoredLightDirection.x);
			const float authoredY = static_cast<float>(authoredLightDirection.y);
			const float authoredZ = static_cast<float>(authoredLightDirection.z);
			float authoredLength = sqrtf(authoredX * authoredX + authoredY * authoredY +
				authoredZ * authoredZ);
			if(authoredLength < 0.001f)
				authoredLength = static_cast<float>(fONE);
			resolvedLightDirection.x = static_cast<int>(
				lroundf(resolvedSunDirection[0] * authoredLength));
			resolvedLightDirection.y = static_cast<int>(
				lroundf(resolvedSunDirection[1] * authoredLength));
			resolvedLightDirection.z = static_cast<int>(
				lroundf(resolvedSunDirection[2] * authoredLength));
		}
		if(outdoor)
		{
			directionalShadow.lightDirection[0] = resolvedSunDirection[0];
			directionalShadow.lightDirection[1] = resolvedSunDirection[1];
			directionalShadow.lightDirection[2] = resolvedSunDirection[2];
			directionalShadow.strength = Priston::Presentation::DirectionalShadowOpacity(environmentLight);
			directionalShadow.focus = {
				lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ};
			directionalShadow.enabled = directionalShadow.strength > 0.001f;
		}
	}
	// Normal lighting and shadows share the resolved sun/moon direction. The GPU
	// applies sky/sun multipliers to authored base lighting before local lights.
	smSetRuntimeRendLightVect(resolvedLightDirection.x,
		resolvedLightDirection.y, resolvedLightDirection.z);
	Priston::Presentation::CurrentSceneExposure() = sceneExposure;
	environmentLight.sceneExposure = sceneExposure;
	renderDevice.SetDirectionalShadowFrame(&directionalShadow);
	renderDevice.SetEnvironmentLightingFrame(&environmentLight);
	// Local lights have their own shadow budget, independent of the sun/night
	// switch. The resolved darkness also drives the authored lamp fade curve.
	const POINT3D pointShadowFocus{lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ};
	renderDevice.SetPointShadowFocus(&pointShadowFocus);
	renderDevice.SetViewFocus(&pointShadowFocus);
	// Opt-in presentation diagnostics; never changes the game clock or sunlight.
	if(Priston::Render::CurrentDeveloperSettings().shadowTrace)
	{
		using Clock = std::chrono::steady_clock;
		static Clock::time_point nextTrace{};
		const auto now = Clock::now();
		if(now >= nextTrace)
		{
			nextTrace = now + std::chrono::seconds(5);
			Log::getInstance()->output(LOG_DEBUG,
				"Shadow clock: minutes=%.3f worldMinute=%u enabled=%d sun=(%.6f,%.6f,%.6f) strength=%.3f",
				environmentMinute, static_cast<unsigned int>(dwGameWorldTime),
				directionalShadow.enabled ? 1 : 0,
				directionalShadow.lightDirection[0], directionalShadow.lightDirection[1],
				directionalShadow.lightDirection[2], directionalShadow.strength);
		}
	}


	Priston::Render::projectedGeometry.DeviceRendMode = FALSE;
	renderDevice.BeginScene();

	if( Priston::Render::projectedGeometry.m_FogIsRend && Priston::Render::projectedGeometry.m_FogMode )
		renderDevice.SetFogEnabled(TRUE);

    Priston::Render::projectedGeometry.bApplyRendObjLight = TRUE;
	DrawPat3D( x, y, z, ax, ay, az );

	Priston::Render::projectedGeometry.bApplyRendObjLight = FALSE;
	NumPoly = DisplayStage( x ,  y,  z, ax, ay, az );

	Priston::Render::projectedGeometry.bApplyRendObjLight = TRUE;
	DrawPat3D_Alpha();

	Priston::Render::projectedGeometry.ClearObjLight();

	if( Priston::Render::projectedGeometry.m_FogIsRend && Priston::Render::projectedGeometry.m_FogMode )
		renderDevice.SetFogEnabled(FALSE);

	Priston::Render::projectedGeometry.ClearLight();
	Priston::Render::projectedGeometry.Color_A = 0;
	Priston::Render::projectedGeometry.Color_R = 0;
	Priston::Render::projectedGeometry.Color_G = 0;
	Priston::Render::projectedGeometry.Color_B = 0;

	// DrawPatShadow also owns deferred weapon overlays, shields, expansion
	// effects and footprints. It suppresses only the projected blob while the
	// directional shadow mode owns the frame.
	DrawPatShadow( x, y, z, ax, ay, az );

	renderDevice.EndScene();
	// Finish caster collection before restoring presentation state for effects/UI.
	renderDevice.CompleteWorld();
	DrawFieldRain( x , y , z , ax , ay , az , environmentLight , weather , environmentSeconds );
	smSetRuntimeRendLightVect(authoredLightDirection.x,
		authoredLightDirection.y, authoredLightDirection.z);
	Priston::Render::projectedGeometry.DeviceRendMode = TRUE;

	//Texture options to their default values
	RestoreInterfaceTexture();

	DrawEffect(x, y, z, ax,ay,az);					//Drawing No. effects
	cSin3D.Draw( x,y,z,ax,ay,az );
	DrawPat2D( x, y, z, ax, ay, az );




	if( g_IsDxProjectZoomIn )
	{
		DrawFullZoomMap();
	}
	else
	{
		if ( cInterFace.sInterFlags.MapOnFlag )
		{
			//Field Map Draw
			if ( DispInterface ) 
				DrawFieldMap();
		}
	}

	if ( (!MsTraceMode && MouseButton[0]==0) || lpCurPlayer->smCharInfo.Stamina[0]>(lpCurPlayer->smCharInfo.Stamina[1]>>2) )
	{
		//Walk Run mode
		lpCurPlayer->MoveMode = cInterFace.sInterFlags.RunFlag;

		if ( ActionGameMode )
			lpCurPlayer->MoveMode = ActionDashMode;
	}
	else 
	{
		if ( lpCurPlayer->smCharInfo.Stamina[0]==0 )
			lpCurPlayer->MoveMode = FALSE;
	}

	Priston::Render::projectedGeometry.CloseCameraPosi();

	Disp_tx = MsSelPos.x-32;
	Disp_ty = MsSelPos.y;

	// Compose labels, portraits and the HUD from the visibility results produced
	// above, then present this same frame. Keeping presentation at the end gives
	// post-processing and multisampling one complete 3D scene to consume.
	if( g_IsDxProjectZoomIn <= 0 )
		DrawGameState();
	else
		VirtualDrawGameState();

	//Increased texture frame
	IncTextureFrame();
}
