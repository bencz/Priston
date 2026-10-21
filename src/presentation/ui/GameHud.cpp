#include "game/items/ItemTable.h"
#define _SINBARAM
#if defined(_WIN32)
#include <winsock2.h>
#include <oleauto.h>
#endif
#include <windows.h>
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
#include "app/playmain.h"
#include "game/world/field.h"
#include "app/HoLinkHeader.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "app/ApplicationFrameState.h"

extern int DispPolyCnt;
#include "presentation/ui/GameHud.h"
#include "presentation/ui/RenderDebugOverlay.h"
#include "network/dispatch/netplay.h"
#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"
#include "game/skills/SkillSub.h"
#include "presentation/ui/text/TextMessage.h"
#include "Language/language.h"
#include "game/combat/damage.h"
#include "network/transport/AreaServer.h"
#include "presentation/ui/events/BellatraFontEffect.h"
#include "platform/input/Ime.h"

extern ImeClass IMETest;
extern BOOL DisplayIME;
extern int sinChatDisplayMode;
extern int Debug_RecvCount1;
extern int Debug_RecvCount2;
extern int Debug_SendCount;
extern smCHAR* lpCharMsgSort[OTHER_PLAYER_MAX];
extern int ChatMsgSortCnt;
extern char strBuff[240];
extern int Disp_rx, Disp_ry;
extern POINT pHoPartyMsgBox;
extern UiImageHandle menuImage;

//Texture options to their default values
int RestoreInterfaceTexture()
{
	renderDevice.SetProjectedOutline(false);
	int cnt;

	Priston::Render::projectedGeometry.Color_R  = 0;
	Priston::Render::projectedGeometry.Color_G  = 0;
	Priston::Render::projectedGeometry.Color_B  = 0;
	Priston::Render::projectedGeometry.Color_A  = 0;

	cnt = 0;

	renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate);


	renderDevice.SetTexture(cnt, 0);

	for( cnt=1; cnt < 8; cnt++ ) 
	{
		renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);
		renderDevice.SetTexture(cnt, 0);
	}

	return TRUE;
}

void VirtualDrawGameState(void)
{
	Priston::Render::projectedGeometry.ClearLight();

	int BackDarkLevel;

	BackDarkLevel = DarkLevel;
	DarkLevel = 0;

	///////////////////////////////////////////////////////////////////////
	//Texture options to their default values
	RestoreInterfaceTexture();
	///////////////////////////////////////////////////////////////////////

	if( DisconnectFlag )
	{
		//Connection to the server broken
		if ( DisconnectServerCode==0 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect ,36, BOX_ONE );
		
		if ( DisconnectServerCode==1 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect1 ,36, BOX_ONE );
		
		if ( DisconnectServerCode==2 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect2 ,36, BOX_ONE );
		
		if ( DisconnectServerCode==3 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect3 ,36, BOX_ONE );
		
		if ( DisconnectServerCode==4 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect4 ,36, BOX_ONE );
		

		#ifdef	_WINMODE_DEBUG
			if ( !smConfig.DebugMode && !quit && ((DWORD)DisconnectFlag+5000)<dwPlayTime ) 
				quit=TRUE;
		#else
			if ( !quit && ((DWORD)DisconnectFlag+5000)<dwPlayTime ) 
				quit=TRUE;
		#endif
	}
	else
	{
		if ( quit )
			DrawMessage( MidX-40 ,  MidY, mgCloseGame ,36, BOX_ONE );
		else 
		{
			if ( dwCloseBoxTime && dwCloseBoxTime>dwPlayTime ) 
			{
				DrawMessage( MidX-100 ,  MidY, mgCloseWindow ,36, BOX_ONE );
			}
			else
			{
				if ( dwBattleQuitTime )
				{
					if ( (dwBattleQuitTime+5000)>dwPlayTime )
						DrawMessage( MidX-40 ,  MidY, mgCloseBattle ,36, BOX_ONE );
					else
						dwBattleQuitTime = 0;
				}
			}
		}
	}

	if (renderDevice.IsDevice())
	{ 
		renderDevice.BeginScene();
		DrawCursor();
		renderDevice.EndScene();
	}

	DarkLevel = BackDarkLevel;
	if (renderDevice.Flip() == FALSE) 
	{
		DisconnectFlag = dwPlayTime;
		quit = 1;
	}
}

int DrawGameState()
{
	int i;
	HDC	hdc;
	int cnt,cnt2;
	int	y,DispBar,DispMaster;
	smCHAR	*lpChar;
	scITEM	*lpItem;
	RECT	ddRect;
	int BackDarkLevel;
	DWORD	dwColor;

	ddRect.left   = 0;
	ddRect.right  = 800;
	ddRect.top    = 0;
	ddRect.bottom = 150;

	if (menuImage)
	{
		i = renderDevice.DrawImageAt(0, WinSizeY - 150, menuImage, &ddRect, true);
	}

	Priston::Render::projectedGeometry.ClearLight();

	BackDarkLevel =DarkLevel;
	DarkLevel = 0;

	//Texture options to their default values
	RestoreInterfaceTexture();

	if ( lpCharMsTrace && lpCharMsTrace->RendSucess )
	{
		Disp_tx = lpCharMsTrace->RendPoint.x - 32;
		Disp_ty = lpCharMsTrace->RendPoint.y - 12;
	}

	if ( lpCharSelPlayer && lpCharMsTrace!=lpCharSelPlayer )
	{
		if ( lpCharSelPlayer->RendSucess ) 
		{
			Disp_rx = lpCharSelPlayer->RendPoint.x - 32;
			Disp_ry = lpCharSelPlayer->RendPoint.y - 12;
		}
	}

	lpChar = 0;
	lpItem =0;

	if ( lpMsTraceItem ) 
		lpItem = lpMsTraceItem;
	else
		lpItem = lpSelItem;

	if ( VRKeyBuff[ 'A' ] ) 
	{
		for(cnt=0;cnt<DISP_ITEM_MAX;cnt++) 
		{
			if ( scItems[cnt].Flag && scItems[cnt].ItemCode!=0 && lpSelItem!=&scItems[cnt] ) 
			{
				if ( scItems[cnt].RendPoint.z>=32*fONE && scItems[cnt].RendPoint.z<64*12*fONE ) 
				{
					DrawCharacterMessage( scItems[cnt].RendPoint.x, scItems[cnt].RendPoint.y,
						Priston::Items::ItemDisplayName(scItems[cnt].ItemCode, scItems[cnt].szName) , 0 , 0, 0 ,
						RGB(110, 110, 110)  );
				}
			}
		}
	}

	if ( lpSelItem && !lpCharSelPlayer && !lpCharMsTrace ) 
	{
		//Item Name Display
		Disp_tx = MsSelPos.x;
		Disp_ty = MsSelPos.y;

		DrawCharacterMessage( Disp_tx, Disp_ty,
			Priston::Items::ItemDisplayName(lpSelItem->ItemCode, lpSelItem->szName) , 0 , 0, 0 , RGB(180, 180, 180)  );

	}


	int	SelFlag;

	ChatMsgSortCnt = 0;

	for( cnt=0;cnt<OTHER_PLAYER_MAX;cnt++) 
	{
		// The enlarged conversation portrait owns the NPC name presentation.
		if ( DispEachMode && chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_NPC )
			continue;

		if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].RendSucess && chrOtherPlayer[cnt].smCharInfo.szName[0] ) 
		{
			SelFlag = 0;
			if ( chrOtherPlayer[cnt].RendPoint.z<12*64*fONE ) 
			{
				if ( chrOtherPlayer[cnt].szChatMessage[0] ) 
				{
					//Chat Window Inspection
					if ( chrOtherPlayer[cnt].dwChatMessageTimer<dwPlayTime ) 
						chrOtherPlayer[cnt].szChatMessage[0] = 0;
					else 
					{
						if ( chrOtherPlayer[cnt].smCharInfo.State ) 
						{
							lpCharMsgSort[ChatMsgSortCnt++] = &chrOtherPlayer[cnt];
							SelFlag++;
						}
					}
				}

				if ( chrOtherPlayer[cnt].dwTradeMsgCode && !SelFlag )	//Individual shops open
				{
					lpCharMsgSort[ChatMsgSortCnt++] = &chrOtherPlayer[cnt];
					SelFlag++;
				}
			}

			if ( !SelFlag )
			{
				if ( lpCharMsTrace==&chrOtherPlayer[cnt] || lpCharSelPlayer==&chrOtherPlayer[cnt] || 
					( chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_NPC && chrOtherPlayer[cnt].RendPoint.z<12*64*fONE ) || 
					( chrOtherPlayer[cnt].smCharInfo.Life[0]>0 && chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_ENEMY && chrOtherPlayer[cnt].smCharInfo.Brood==smCHAR_MONSTER_USER ) ||
					( chrOtherPlayer[cnt].smCharInfo.ClassClan && chrOtherPlayer[cnt].smCharInfo.ClassClan==lpCurPlayer->smCharInfo.ClassClan )  ||
					( HoMsgBoxMode && chrOtherPlayer[cnt].dwClanManageBit ) ||
					chrOtherPlayer[cnt].PartyFlag )
				{
					lpCharMsgSort[ChatMsgSortCnt++] = &chrOtherPlayer[cnt];
				}
			}
		}
	}

	if ( lpCurPlayer->szChatMessage[0] ) 
	{
		if ( lpCurPlayer->dwChatMessageTimer<dwPlayTime ) 
			lpCurPlayer->szChatMessage[0] = 0;
		else 
			lpCharMsgSort[ChatMsgSortCnt++] = lpCurPlayer ;
	}
	else
	{
		if ( lpCurPlayer->dwTradeMsgCode )
			lpCharMsgSort[ChatMsgSortCnt++] = lpCurPlayer ;
	}


	//Sorting the message box
	if ( ChatMsgSortCnt )
	{
		for( cnt=0;cnt<ChatMsgSortCnt;cnt++)
		{
			for( cnt2=cnt+1;cnt2<ChatMsgSortCnt;cnt2++) 
			{
				if ( lpCharMsgSort[cnt]->RendPoint.z<lpCharMsgSort[cnt2]->RendPoint.z || lpCharMsgSort[cnt]==lpCharMsTrace || lpCharMsgSort[cnt]==lpCharSelPlayer ) 
				{
					lpChar = lpCharMsgSort[cnt];
					lpCharMsgSort[cnt] = lpCharMsgSort[cnt2];
					lpCharMsgSort[cnt2] = lpChar;
				}
			}
		}
	}

	UiImageHandle clanMarkImage;
	char *szClanName;
	char *szBoxMsg;
	BOOL  selectedBox;

	y = 8+(ViewAnx>>6);

	//순차 정렬된 채팅 박스 그리기
	for( cnt=0;cnt<ChatMsgSortCnt;cnt++) 
	{
		dwColor = RGB(255, 255, 200);

		DispBar = FALSE;
		DispMaster = FALSE;
		selectedBox = FALSE;

		if ( lpCharMsgSort[cnt]->PartyFlag ) 
		{
			dwColor = RGB(220, 255, 160);
			DispBar = TRUE;
		}
		else if ( lpCharMsgSort[cnt]->smCharInfo.State==smCHAR_STATE_ENEMY ) 
		{
			if (  lpCharMsgSort[cnt]->smCharInfo.Brood==smCHAR_MONSTER_USER ) 
			{
				dwColor = RGB(220, 255, 160);

				if ( lpCharMsgSort[cnt]->smCharInfo.Next_Exp==lpCurPlayer->dwObjectSerial || lpCharMsgSort[cnt]->smCharInfo.ClassClan )
					DispBar = TRUE;
				else
					DispMaster = TRUE;
			}
			else
				dwColor = RGB(255, 210, 210);
		}
		else if ( lpCharMsgSort[cnt]->smCharInfo.State==smCHAR_STATE_NPC ) 
		{
			dwColor = RGB(180, 180, 255);
		}

		if ( lpCharMsgSort[cnt]==lpCharMsTrace )
		{
			if ( lpCharMsgSort[cnt]->smCharInfo.State==smCHAR_STATE_ENEMY && lpCharMsgSort[cnt]->smCharInfo.Brood!=smCHAR_MONSTER_USER )
				dwColor = RGB(255, 230, 200);
			else
				dwColor = RGB(255, 255, 255);

			selectedBox = TRUE;
		}
		else
		{
			if ( lpCharMsgSort[cnt]==lpCharSelPlayer && lpCharMsgSort[cnt]->szChatMessage[0] ) selectedBox = TRUE;
		}

		clanMarkImage = 0;
		szClanName = 0;
		DWORD	dwClanMgrBit;

		if ( lpCharMsgSort[cnt]->smCharInfo.ClassClan ) 
		{
			if ( lpCharMsgSort[cnt]==lpCurPlayer  )
			{
				clanMarkImage =  cldata.hClanMark16;
				szClanName	   =  cldata.name;
			}
			else if ( lpCharMsgSort[cnt]->ClanInfoNum>=0 )
			{
				clanMarkImage = ClanInfo[lpCharMsgSort[cnt]->ClanInfoNum].hClanMark;
				szClanName = ClanInfo[lpCharMsgSort[cnt]->ClanInfoNum].ClanInfoHeader.ClanName;
			}
		}


		if ( ( ( lpCharMsgSort[cnt]->szChatMessage[0] || lpCharMsgSort[cnt]->dwTradeMsgCode ) && lpCharMsgSort[cnt]->smCharInfo.State && lpCharMsgSort[cnt]->RendPoint.z<12*64*fONE ) || 
			lpCharMsgSort[cnt]==lpCurPlayer ) 
		{
			if ( szClanName && lpCharMsgSort[cnt]!=lpCharMsTrace && lpCharMsgSort[cnt]!=lpCharSelPlayer )
			{
				if ( !lpCurPlayer->smCharInfo.ClassClan || lpCharMsgSort[cnt]->smCharInfo.ClassClan!=lpCurPlayer->smCharInfo.ClassClan )
					szClanName = 0;
			}

			if ( lpCharMsgSort[cnt]->szChatMessage[0] )
			{
				DrawCharacterMessage( lpCharMsgSort[cnt]->RendPoint.x, lpCharMsgSort[cnt]->RendRect2D.top+y,
					lpCharMsgSort[cnt]->szChatMessage ,30 , clanMarkImage, szClanName ,dwColor , selectedBox );
			}
			else
			{
				if ( lpCharMsgSort[cnt]->szTradeMessage[0] ) 
				{
					DrawCharacterShopByeMessage( lpCharMsgSort[cnt]->RendPoint.x, lpCharMsgSort[cnt]->RendRect2D.top+y,
						lpCharMsgSort[cnt]->szTradeMessage ,30 , clanMarkImage, dwColor , selectedBox );
				}
			}
		}
		else 
		{
			if ( DispMaster && !lpCharMsgSort[cnt]->smCharInfo.ClassClan )
			{

				wsprintf( strBuff , "(%s)" , lpCharMsgSort[cnt]->smCharInfo.szModelName2+1 );
				DrawTwoLineMessage( lpCharMsgSort[cnt]->RendPoint.x, lpCharMsgSort[cnt]->RendRect2D.top+y,
					lpCharMsgSort[cnt]->smCharInfo.szName , strBuff , dwColor , RGB(255, 255, 200) ,0 , selectedBox );

			}
			else 
			{
				if ( HoMsgBoxMode )
					dwClanMgrBit = lpCharMsgSort[cnt]->dwClanManageBit;
				else
					dwClanMgrBit = 0;

				if ( szClanName )
				{
					if ( smConfig.DebugMode && VRKeyBuff[VK_CONTROL] )
						wsprintf( strBuff , "%d/%d" , lpCharMsgSort[cnt]->smCharInfo.ClassClan , lpCharMsgSort[cnt]->ClanInfoNum );
					else
						wsprintf( strBuff , "[%s]" , szClanName );

					DrawTwoLineMessage( lpCharMsgSort[cnt]->RendPoint.x, lpCharMsgSort[cnt]->RendRect2D.top+y,
						strBuff , lpCharMsgSort[cnt]->smCharInfo.szName , RGB(150, 255, 200) ,dwColor ,clanMarkImage , selectedBox , dwClanMgrBit );
				}
				else
				{
					szBoxMsg = lpCharMsgSort[cnt]->smCharInfo.szName;
					DrawCharacterMessage( lpCharMsgSort[cnt]->RendPoint.x, lpCharMsgSort[cnt]->RendRect2D.top+y,
						szBoxMsg ,30 , clanMarkImage, szClanName ,dwColor , selectedBox , dwClanMgrBit );
				}
			}
		}

		if ( DispBar )
		{
			renderDevice.EndScene();
			lpCharMsgSort[cnt]->DrawStateBar2( lpCharMsgSort[cnt]->RendPoint.x-30, lpCharMsgSort[cnt]->RendRect2D.top+y-14 );
			renderDevice.BeginScene();
		}
	}

	//Skill charging gauge
	if ( lpCurPlayer->AttackSkil ) 
	{
		DWORD checkFrame = 0;
		switch( lpCurPlayer->AttackSkil&0xFF )
		{
			case SKILL_PLAY_CHARGING_STRIKE:
				checkFrame = lpCurPlayer->frame - (lpCurPlayer->MotionInfo->StartFrame * 160);
				if ( lpCurPlayer->MotionInfo->EventFrame[0]<checkFrame && lpCurPlayer->MotionInfo->EventFrame[1]>checkFrame)
				{
					checkFrame -= (int)lpCurPlayer->MotionInfo->EventFrame[0];
					cnt2 = (int)(lpCurPlayer->MotionInfo->EventFrame[1]-lpCurPlayer->MotionInfo->EventFrame[0]);

					renderDevice.EndScene();
					lpCurPlayer->DrawChargingBar( lpCurPlayer->RendPoint.x-30,lpCurPlayer->RendRect2D.bottom, checkFrame,cnt2 );
					renderDevice.BeginScene();
				}
				break;
			case SKILL_PLAY_PHOENIX_SHOT:
				checkFrame = lpCurPlayer->frame - (lpCurPlayer->MotionInfo->StartFrame * 160);
				if ( lpCurPlayer->MotionInfo->EventFrame[0]<checkFrame && lpCurPlayer->MotionInfo->EventFrame[1]>checkFrame)
				{
					checkFrame -= (int)lpCurPlayer->MotionInfo->EventFrame[0];
					cnt2 = (int)(lpCurPlayer->MotionInfo->EventFrame[1]-lpCurPlayer->MotionInfo->EventFrame[0]);

					renderDevice.EndScene();
					lpCurPlayer->DrawChargingBar( lpCurPlayer->RendPoint.x-30,lpCurPlayer->RendRect2D.bottom, checkFrame,cnt2 );
					renderDevice.BeginScene();
				}
				break;
		}
	}

	if ( DispInterface )
	{
		if ( DispEachMode )
			DrawEachPlayer( 0.74f , 0.32f , 1 );				//Enlarge the character drawing
		
		else 
		{
			DrawEachPlayer( 0.92f , 0.1f , 0 );					//Enlarge the character drawing

			dsDrawOffset_X = WinSizeX-800;
			dsDrawOffset_Y = WinSizeY-600;
			dsDrawOffsetArray = dsARRAY_RIGHT|dsARRAY_BOTTOM;
			dsMenuCursorPos( &pCursorPos , 3 );				//Menu cursor Simulation
			
			DrawInterfaceParty();							//Drawing party menu
			dsMenuCursorPos( &pCursorPos , 0 );				//Menu cursor Simulation
			dsDrawOffsetArray = dsARRAY_TOP;
			dsDrawOffset_X = 0;
			dsDrawOffset_Y = 0;

			DrawInterfaceParty( pHoPartyMsgBox.x , pHoPartyMsgBox.y );		//Party invitation menu
		}

		if( smConfig.DebugMode )
		{
			extern int Debug_TalkZoomMode;
			if( Debug_TalkZoomMode && lpCurPlayer->TalkPose )
			{
				extern void DrawTalkZoom( smCHAR *lpChar, float fx, float fy );
				DrawTalkZoom( lpCurPlayer, 0.2f, 0.32f );
			}
		}
	}

	//////////////////////////////
	#ifdef	_NEW_PARTRADE
		if ( EachTradeButton && chrEachMaster ) 
		{
			//Click Butte trade party application
			DisplayPartyTradeButton();
		}
	#endif


	//Sod score display function
	DisplaySodScore();

	#ifdef _SINBARAM
		//Texture options to their default values
		RestoreInterfaceTexture();

		dsDrawOffset_X = WinSizeX-800;
		dsDrawOffset_Y = WinSizeY-600;

		if ( DispInterface ) sinDraw();

		dsDrawOffset_X = 0;
		dsDrawOffset_Y = 0;
	#endif

	if ( BellatraEffectInitFlag )		//Bellatra Effect
		DrawBellatraFontEffect();

	renderDevice.GetUiTextDC(&hdc);

	SelectObject( hdc , hFont );

	#ifdef	_IME_ACTIVE
		////////////////////////// IME 표시 //////////////////////////
		char *ImeStr;
		//int Num,ImeY;
		int ImeY;
		//if ( hFocusWnd ) {
		if ( DisplayIME ) {

			SetBkColor( hdc , RGB( 255,255,200 ) );
			SetTextColor( hdc, RGB(0, 0, 0) );

			if (sinChatDisplayMode==1) 
				ImeY = 442;
			else 
				ImeY = 340;

			//ImeStr = IMETest.m_szCOMPOSTR.GetBuffer( IMETest.m_szCOMPOSTR.GetLength() );
			//if ( ImeStr[0] ) 
			//	dsTextLineOut( hdc , 8,ImeY-12, ImeStr , lstrlen( ImeStr ) );
			IMETest.GetImeInfo();
			ImeStr = IMETest.m_szTitle.GetBuffer( IMETest.m_szTitle.GetLength() );
			if ( ImeStr[0] )
				//dsTextLineOut( hdc , 100,ImeY-12, ImeStr , lstrlen( ImeStr ) );
				dsTextLineOut( hdc , 8,ImeY-12, ImeStr , lstrlen( ImeStr ) );

			//wsprintf( strBuff , "%s %s", 
			//	IMETest.m_szConvMode.GetBuffer( IMETest.m_szConvMode.GetLength() ) ,
			//	IMETest.m_szHalfMode.GetBuffer( IMETest.m_szHalfMode.GetLength() ) );

			//dsTextLineOut( hdc , 300,ImeY-12, strBuff , lstrlen( strBuff ) );

			SetBkColor( hdc , RGB( 255,255,255 ) );
			/*
			for( cnt=0;cnt<IMETest.nCandListCount;cnt++ ) {
	
				ImeStr = IMETest.m_szCandList[cnt].GetBuffer( IMETest.m_szCandList[cnt].GetLength() );

				if ( cnt>=9 ) Num=0;
				else Num = cnt+1;

				wsprintf( strBuff , " %d: %s ", Num , ImeStr );

				dsTextLineOut( hdc , 344,ImeY+cnt*12, strBuff , lstrlen( strBuff ) );
			}
			*/
		}

	#endif

    SetBkMode( hdc, TRANSPARENT );

#ifdef _WINMODE_DEBUG

	int rcv1, rcv2, snd1, snd2, arcv1, brcv1, arcv2, brcv2;
	int LineY;

	if (DisplayDebug)
	{
		rcv1 = rcv2 = snd1 = snd2 = arcv1 = brcv1 = arcv2 = brcv2 = 0;
		if (smWsockServer)
		{
			rcv1 = smWsockServer->RecvPacketCount;
			snd1 = smWsockServer->SendPacketCount;
			arcv1 = smWsockServer->RecvPopCount;
			brcv1 = smWsockServer->RecvPopErrorCount;
		}
		if (smWsockUserServer)
		{
			rcv2 = smWsockUserServer->RecvPacketCount;
			snd2 = smWsockUserServer->SendPacketCount;
			arcv2 = smWsockUserServer->RecvPopCount;
			brcv2 = smWsockUserServer->RecvPopErrorCount;
		}

		const int debugX = 8;
		const int debugWidth = WinSizeX > 16 ? WinSizeX - 16 : 1;
		int debugY = 10;
		const Priston::Render::RenderDiagnostics diagnostics = renderDevice.GetRenderDiagnostics();
		debugY = Priston::Presentation::DrawRenderDebugOverlay(hdc, debugX, debugY,
			debugWidth, diagnostics);

		wsprintf(strBuff, "Legacy: render=%d/s updates=%d/s polys=%d x=%d z=%d y=%d VRAM=%d R1=%d(%d) R2=%d(%d) S1=%d S2=%d (%d/%d) (%d/%d) RcvTurb(%d)",
			DispRender, DispMainLoop, DispPolyCnt, lpCurPlayer->pX >> FLOATNS,
			lpCurPlayer->pZ >> FLOATNS, lpCurPlayer->pY >> FLOATNS,
			(VramTotal / (1024 * 1024)), rcv1, Debug_RecvCount1, rcv2,
			Debug_RecvCount2, snd1, snd2, brcv1, arcv1, brcv2, arcv2,
			smTransTurbRcvMode);
		debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
			debugWidth, strBuff);

		wsprintf(strBuff, "Stage: %s, %s", szGameStageName[0], szGameStageName[1]);
		debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
			debugWidth, strBuff);
		wsprintf(strBuff, "World Time: %02u:%02u", static_cast<unsigned int>(dwGameHour), static_cast<unsigned int>(dwGameMin));
		debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
			debugWidth, strBuff);

		if (lpCurPlayer->PatLoading == FALSE)
		{
			if (AdminCharMode)
				wsprintf(strBuff, "Model: %s", lpCurPlayer->smCharInfo.szName);
			else
				wsprintf(strBuff, "Model: %s", lpCurPlayer->BodyModel->name.c_str());
			debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
				debugWidth, strBuff);
		}

		if (lpCurPlayer->PatLoading == FALSE)
		{
			wsprintf(strBuff, "Damage: %d", LastAttackDamage);
			debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
				debugWidth, strBuff);
			wsprintf(strBuff, "RcvDamage: (%d) [%d] %d %d", Record_TotalRecvDamageCount,
				Record_RecvDamageCount, Record_DefenceCount, Record_BlockCount);
			debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
				debugWidth, strBuff);

			if (AreaServerMode)
			{
				if (lpWSockServer_Area[0])
				{
					wsprintf(strBuff, "Area Server[0]: (%s)", lpWSockServer_Area[0]->szIPAddr);
					debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
						debugWidth, strBuff);
				}
				if (lpWSockServer_Area[1])
				{
					wsprintf(strBuff, "Area Server[1]: (%s)", lpWSockServer_Area[1]->szIPAddr);
					debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
						debugWidth, strBuff);
				}
				if (lpWSockServer_DispArea[0])
				{
					wsprintf(strBuff, "Display Area[0]: (%s)", lpWSockServer_DispArea[0]->szIPAddr);
					debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
						debugWidth, strBuff);
				}
				if (lpWSockServer_DispArea[1])
				{
					wsprintf(strBuff, "Display Area[1]: (%s)", lpWSockServer_DispArea[1]->szIPAddr);
					debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
						debugWidth, strBuff);
				}
				wsprintf(strBuff, "AreaCount(%d) AreaConn(%d) AreaIP([%d] %d %d) Step(%d)",
					dwDebugAreaCount, dwDebugAreaConnCount, dwDebugAreaIP[0],
					dwDebugAreaIP[1], dwDebugAreaIP[2], dwDebugAreaStep);
				debugY = Priston::Presentation::DrawRenderDebugText(hdc, debugX, debugY,
					debugWidth, strBuff);
			}
		}

		SetTextColor(hdc, RGB(255, 255, 255));
		const int debugBottom = WinSizeY > 16 ? WinSizeY - 16 : WinSizeY;
		LineY = debugY + 2;
		const int playerX = WinSizeX > 221 ? WinSizeX - 221 : debugX;
		for (i = 0; i < OTHER_PLAYER_MAX; i++)
		{
			if (chrOtherPlayer[i].Flag && chrOtherPlayer[i].BodyModel &&
				chrOtherPlayer[i].smCharInfo.State == smCHAR_STATE_USER)
			{
				if (LineY >= debugBottom)
					break;
				wsprintf(strBuff, "%s", chrOtherPlayer[i].smCharInfo.szName);
				SetTextColor(hdc, RGB(0, 0, 0));
				dsTextLineOut(hdc, playerX + 1, LineY + 1, strBuff, lstrlen(strBuff));
				SetTextColor(hdc, RGB(255, 255, 255));
				dsTextLineOut(hdc, playerX, LineY, strBuff, lstrlen(strBuff));
				LineY += 16;
			}
		}

		int MonCharBuff[OTHER_PLAYER_MAX];
		int MonCharCnt = 0;
		int MonCnt;
		for (i = 0; i < OTHER_PLAYER_MAX; i++)
		{
			if (chrOtherPlayer[i].Flag && chrOtherPlayer[i].BodyModel &&
				chrOtherPlayer[i].smCharInfo.State != smCHAR_STATE_USER)
				MonCharBuff[MonCharCnt++] = i;
		}

		LineY = debugY + 2;
		const int monsterX = debugX;
		for (i = 0; i < MonCharCnt; i++)
		{
			if (MonCharBuff[i] < 0 || LineY >= debugBottom)
				continue;
			MonCnt = 1;
			for (cnt = i + 1; cnt < MonCharCnt; cnt++)
			{
				if (MonCharBuff[cnt] >= 0 && lstrcmp(chrOtherPlayer[MonCharBuff[cnt]].smCharInfo.szName,
					chrOtherPlayer[MonCharBuff[i]].smCharInfo.szName) == 0)
				{
					MonCharBuff[cnt] = -1;
					MonCnt++;
				}
			}
			wsprintf(strBuff, "%s x %d", chrOtherPlayer[MonCharBuff[i]].smCharInfo.szName, MonCnt);
			const int monsterWidth = playerX > monsterX + 16 ? playerX - monsterX - 16 : debugWidth;
			LineY = Priston::Presentation::DrawRenderDebugText(hdc, monsterX, LineY, monsterWidth,
				strBuff, chrOtherPlayer[MonCharBuff[i]].smCharInfo.State == smCHAR_STATE_NPC
					? RGB(192, 192, 255) : RGB(255, 192, 192));
		}
	}
#endif

	renderDevice.ReleaseUiTextDC(hdc);

	if ( DisconnectFlag )
	{
		//서버와의 연결 끊어짐
		if ( DisconnectServerCode==0 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect ,36, BOX_ONE );

		if ( DisconnectServerCode==1 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect1 ,36, BOX_ONE );

		if ( DisconnectServerCode==2 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect2 ,36, BOX_ONE );

		if ( DisconnectServerCode==3 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect3 ,36, BOX_ONE );

		if ( DisconnectServerCode==4 )
			DrawMessage( MidX-64 ,  MidY, mgDiconnect4 ,36, BOX_ONE );


		#ifdef	_WINMODE_DEBUG
			if ( !smConfig.DebugMode && !quit && ((DWORD)DisconnectFlag+5000)<dwPlayTime ) 
				quit=TRUE;
		#else
			if ( !quit && ((DWORD)DisconnectFlag+5000)<dwPlayTime ) 
				quit=TRUE;
		#endif
	}
	else 
	{
		if ( quit )
			DrawMessage( MidX-40 ,  MidY, mgCloseGame ,36, BOX_ONE );
		else 
		{
			if ( dwCloseBoxTime && dwCloseBoxTime>dwPlayTime ) 
			{
				DrawMessage( MidX-100 ,  MidY, mgCloseWindow ,36, BOX_ONE );
			}
			else 
			{
				if ( dwBattleQuitTime )
				{
					if ( (dwBattleQuitTime+5000)>dwPlayTime )
						DrawMessage( MidX-40 ,  MidY, mgCloseBattle ,36, BOX_ONE );
					else
						dwBattleQuitTime = 0;
				}
			}
		}
	}

	DarkLevel = BackDarkLevel;

	if (renderDevice.Flip() == FALSE)
	{
		DisconnectFlag = dwPlayTime;
		quit = 1;
	}

	return TRUE;
}

