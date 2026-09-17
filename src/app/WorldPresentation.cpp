#define _SINBARAM
#if defined(_WIN32)
#include <winsock2.h>
#include <oleauto.h>
#endif
#include <windows.h>
#include "common.h"
#include "smLib3d/smd3d.h"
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

void smPlayD3D( int x, int y, int z, int ax, int ay, int az )
{
	eCAMERA_TRACE	eTrace;
	int	ap;

	DispPolyCnt = 0;

	if (renderDevice.lpDDSBack->IsLost() == DDERR_SURFACELOST || renderDevice.lpDDSPrimary->IsLost() == DDERR_SURFACELOST)
	{
		//Lost connection termination surfaces
		DisconnectFlag = dwPlayTime;
		quit = TRUE;

		renderDevice.lpDDSPrimary->Restore();
		renderDevice.lpDDSBack->Restore();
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


	smRender.Color_R = BrCtrl;
	smRender.Color_G = BrCtrl;
	smRender.Color_B = BrCtrl;
	smRender.Color_A = BrCtrl;

	smRender.Color_R = -DarkLevel+BackColor_R;
	smRender.Color_G = -DarkLevel+BackColor_G;
	smRender.Color_B = -DarkLevel+BackColor_B;


	if( dwM_BlurTime && IsCreateNewRenderTarget() ) 
	{
		if ( dwM_BlurTime<dwPlayTime ) 
		{
			dwM_BlurTime = 0;
			SetFilterEffect( FILTER_EFFECT_SET_BRIGHT_CONTRAST, 160 );
			SetFilterEffect( FILTER_EFFECT_DEL_MOTION_BLUR, 0 );
		}
	}

	if( GetFilterEffect() )
		ChangeRenderTarget( NEW_TARGET_BACK );

	renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET);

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
		smRender.OpenCameraPosi( x,y,z, &eTrace.eRotMatrix );

		ActionGameMode = TRUE;
	}
	else if ( !DebugPlayer )
	{
		MakeTraceMatrix( &eTrace, x,y,z, lpCurPlayer->pX, ey, lpCurPlayer->pZ );

		ax = eTrace.AngX;
		ay = eTrace.AngY;
		smRender.OpenCameraPosi( x,y,z, &eTrace.eRotMatrix );
	}

	smRender.ClearLight();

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
			smRender.AddDynamicLight( lpCurPlayer->pX,lpCurPlayer->pY+32*fONE,lpCurPlayer->pZ, ap,ap,ap,0, DarkLightRange );
	}

	DynLightApply();	//Renderer applied to dynamic light

	DrawSky( x,  y,  z,  ax, ay, az );	

	// Publish the resolved outdoor-light state from the real game clock and field.
	// The renderer owns shadow resources only; playmain and HoSky keep ownership
	// of time, weather, texture switching and field rules.
	Priston::Render::DirectionalShadowFrame directionalShadow;
	POINT3D authoredLightDirection{};
	POINT3D resolvedLightDirection{};
	float resolvedSunDirection[3] = {};
	smGetAuthoredRendLightVect(&authoredLightDirection);
	resolvedLightDirection = authoredLightDirection;
	if(lpCurPlayer && lpCurPlayer->OnStageField >= 0 &&
		lpCurPlayer->OnStageField < 2 && StageField[lpCurPlayer->OnStageField])
	{
		const int fieldState = StageField[lpCurPlayer->OnStageField]->State;
		const bool outdoor = fieldState != FIELD_STATE_DUNGEON &&
			fieldState != FIELD_STATE_ROOM && fieldState != FIELD_STATE_ACTION;
		const bool daylight = dwGameHour >= GAME_HOUR_DAY &&
			dwGameHour < GAME_HOUR_DARKNESS;
		if(outdoor && daylight)
		{
			ResolveGameSunDirection(resolvedSunDirection);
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
		if(outdoor && daylight)
		{
			directionalShadow.lightDirection[0] = resolvedSunDirection[0];
			directionalShadow.lightDirection[1] = resolvedSunDirection[1];
			directionalShadow.lightDirection[2] = resolvedSunDirection[2];
			float daylightStrength = 1.0f - static_cast<float>(DarkLevel) / 220.0f;
			if(daylightStrength < 0.0f) daylightStrength = 0.0f;
			if(daylightStrength > 1.0f) daylightStrength = 1.0f;
			directionalShadow.strength = daylightStrength * 0.58f;
			directionalShadow.focus = {
				lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ};
			directionalShadow.enabled = directionalShadow.strength > 0.01f;
		}
	}
	// Actor normal lighting and the directional shadow pass consume the same
	// resolved direction during the world pass. Static stage colours remain the
	// authored baked values until their normal stream is migrated to the GPU.
	smSetRuntimeRendLightVect(resolvedLightDirection.x,
		resolvedLightDirection.y, resolvedLightDirection.z);
	renderDevice.SetDirectionalShadowFrame(&directionalShadow);
	// Opt-in presentation diagnostics; never changes the game clock or sunlight.
	static const bool traceSolarShadows = std::getenv("PRISTON_SHADOW_TRACE") != nullptr;
	if(traceSolarShadows)
	{
		using Clock = std::chrono::steady_clock;
		static Clock::time_point nextTrace{};
		const auto now = Clock::now();
		if(now >= nextTrace)
		{
			nextTrace = now + std::chrono::seconds(5);
			Log::getInstance()->output(LOG_DEBUG,
				"Shadow clock: minutes=%.3f worldMinute=%u enabled=%d sun=(%.6f,%.6f,%.6f) strength=%.3f",
				GetInterpolatedGameTimeOfDayMinutes(), static_cast<unsigned int>(dwGameWorldTime),
				directionalShadow.enabled ? 1 : 0,
				directionalShadow.lightDirection[0], directionalShadow.lightDirection[1],
				directionalShadow.lightDirection[2], directionalShadow.strength);
		}
	}


	smRender.DeviceRendMode = FALSE;
	renderDevice.BeginScene();

	if( smRender.m_FogIsRend && smRender.m_FogMode )
		renderDevice.SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);

	smRender.bApplyRendObjLight = TRUE;	
	DrawPat3D( x, y, z, ax, ay, az );

	smRender.bApplyRendObjLight = FALSE;
	NumPoly = DisplayStage( x ,  y,  z, ax, ay, az );

	smRender.bApplyRendObjLight = TRUE;
	DrawPat3D_Alpha();

	smRender.ClearObjLight();

	if( smRender.m_FogIsRend && smRender.m_FogMode )
		renderDevice.SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

	smRender.ClearLight();
	smRender.Color_A = 0;
	smRender.Color_R = 0;
	smRender.Color_G = 0;
	smRender.Color_B = 0;

	// DrawPatShadow also owns deferred weapon overlays, shields, expansion
	// effects and footprints. It suppresses only the projected blob while the
	// directional shadow mode owns the frame.
	DrawPatShadow( x, y, z, ax, ay, az );

	renderDevice.EndScene();
	// Finish caster collection before restoring presentation state for effects/UI.
	renderDevice.CompleteWorld();
	smSetRuntimeRendLightVect(authoredLightDirection.x,
		authoredLightDirection.y, authoredLightDirection.z);
	smRender.DeviceRendMode = TRUE;

	//Texture options to their default values
	RestoreInterfaceTexture();

	DrawEffect(x, y, z, ax,ay,az);					//Drawing No. effects
	cSin3D.Draw( x,y,z,ax,ay,az );
	DrawPat2D( x, y, z, ax, ay, az );


	if( GetFilterEffect() && GetRenderTarget() == NEW_TARGET_BACK )
	{
		SetNewTargetTextureState();
		renderDevice.BeginScene();
		RenderFilterEffect();
		renderDevice.EndScene();
		DefaultsNewTargetTextureState();
	}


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

	smRender.CloseCameraPosi();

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

