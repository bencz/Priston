#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "platform/settings/smreg.h"
#include "Language/language.h"

HoLogin		*lpLogin = 0;
HoOpening	*lpOpening = 0;

char CharacterName1[256];
char CharacterName2[256];

int GameStartField = -1;

int WorkMode = OPENING_MODE;

int CursorShowFlag = TRUE;
int LoginEndFlag = FALSE;

//int MatHoCursorDefault; 
void HoReLoad()
{
	if(lpLogin != NULL && WorkMode == LOGIN_MODE)
	{
		lpLogin->ReLoad();
	}
}

int InitOpening()
{
	memset(CharacterName1, 0, sizeof(CharacterName1));
	memset(CharacterName2, 0, sizeof(CharacterName2));
	
	InitCursor();

	lpLogin = new HoLogin();	

	lpOpening = new HoOpening();
	
	if(WorkMode == OPENING_MODE)
		lpOpening->Init();
	else if(WorkMode == LOGIN_MODE)
		lpLogin->Init();
	
	CursorShowFlag = TRUE;
	LoginEndFlag = FALSE;
	
	//MatHoCursorDefault =  CreateTextureMaterial( "Image\\SinImage\\Cursor\\DefaultCursor.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );

	return TRUE;
}

int DrawOpening()
{
	//int hoOldTime = GetCurrentTime();
	if(lpOpening == NULL || lpLogin == NULL)
		return FALSE;

	if(WorkMode == OPENING_MODE)
		lpOpening->Draw();
	else if(WorkMode == LOGIN_MODE)
		lpLogin->Draw();
	

	if (renderDevice.IsDevice() && LoginEndFlag == FALSE)
	{
		renderDevice.BeginScene();
		
			/*
			POINT mousePos;
			GetCursorPos(&mousePos);
			ScreenToClient(hwnd, &mousePos);
			dsDrawTexImage(MatHoCursorDefault , mousePos.x, mousePos.y ,32,32,255);
			*/

		DrawCursor();
		renderDevice.EndScene();
	}
	if(LoginEndFlag)
		CursorShowFlag = FALSE;
	return TRUE;
}

static int GameErrorTimeCount = 0;
int MainOpening()
{
	if(lpOpening == NULL || lpLogin == NULL)
		return FALSE;
	
	if(WorkMode == OPENING_MODE)
	{
		if(lpOpening->Main() == 2)
		{
			lpLogin->Init();
			WorkMode = LOGIN_MODE;
		}
	}
	else if(WorkMode = LOGIN_MODE)
	{
		int num;
		num = lpLogin->Main();
		if(num == 2)
		{
			lpOpening->Init();
			WorkMode = OPENING_MODE;
		}
		else if(num == 3)
			LoginEndFlag = TRUE;
		
		if(LoginEndFlag && CursorShowFlag == FALSE)
		{
			WorkMode = MODE_NONE;
			StopAllWav();
			StopBGM();
			
			if(hTextWnd)
			{
				SetWindowText(hTextWnd, 0);
			}

			return TRUE;
		}
		
	}
	return FALSE;
}

int CloseOpening()
{
	if(lpOpening != NULL)
	{
		delete lpOpening;
		lpOpening = NULL;
	}

	if(lpLogin != NULL)
	{
		delete lpLogin;
		lpLogin = NULL;
	}
	return TRUE;
}	

TRANS_USERCHAR_INFO		 *ServerUserCharacterInfo = NULL;
smTRANS_CHAR_COMMAND2	 *ServerReturn = NULL;
smTRANS_COMMAND			 *ServerLoginError = NULL;
TRANS_SERVER_LIST		 *DownServerListInfo = NULL;

//ServerList 정보.
hoServerListInfo		UserServerListInfo[MAX_DOWN_SERVER_LIST_INFO];
int						UserServerListInfoCount;

//UserList 정보.
HoUserCharacterInfo		DownUserCharacterInfo[MAX_DOWN_USER_LIST_INFO];	//유저의 정보..
int						DownUserCharacterCount;

int HoRecvMessage( DWORD dwCode , void *RecvBuff )
{
	if(dwCode == smTRANSCODE_ID_SETUSERINFO)//User List를 받는다.
	{
		ServerUserCharacterInfo = (TRANS_USERCHAR_INFO *)RecvBuff;
		if(strcmp(UserAccount, ServerUserCharacterInfo->szID) != 0)
			return FALSE;

		memset(DownUserCharacterInfo, 0, sizeof(DownUserCharacterInfo));
		DownUserCharacterCount = 0;
		
		//UserCharacter
		for(int index = 0; index < ServerUserCharacterInfo->PlayUserCount; index++)
		{
			wsprintf(DownUserCharacterInfo[index].Name, "%s", ServerUserCharacterInfo->CharInfo[index].szName); 
			DownUserCharacterInfo[index].Level = ServerUserCharacterInfo->CharInfo[index].Level;
			
			wsprintf(DownUserCharacterInfo[index].BodyName, "%s", ServerUserCharacterInfo->CharInfo[index].szModelName);
			wsprintf(DownUserCharacterInfo[index].FaceName, "%s", ServerUserCharacterInfo->CharInfo[index].szModelName2);
			
			DownUserCharacterInfo[index].Job = ServerUserCharacterInfo->CharInfo[index].JOB_CODE;
			DownUserCharacterInfo[index].StartField = ServerUserCharacterInfo->CharInfo[index].StartField;
			
			DownUserCharacterInfo[index].PosX = ServerUserCharacterInfo->CharInfo[index].PosX;
			DownUserCharacterInfo[index].PosZ = ServerUserCharacterInfo->CharInfo[index].PosZ;

			
		}
		DownUserCharacterCount = ServerUserCharacterInfo->PlayUserCount;
	}
	else if(dwCode == smTRANSCODE_SERVER_INFO) //ServerList를 받는다.
	{
		DownServerListInfo = (TRANS_SERVER_LIST *)RecvBuff;
		//서버 정보 관련.
		memset(UserServerListInfo, 0, sizeof(UserServerListInfo));
		UserServerListInfoCount = 0;

		lstrcpy( szConnServerName , DownServerListInfo->szServerName );

		//서버 리스트를 저장한다.
		for(int index = 0; index < DownServerListInfo->ServerCount; index++)
		{
			memcpy(UserServerListInfo[index].szServerName, DownServerListInfo->ServerInfo[index].szServerName, strlen(DownServerListInfo->ServerInfo[index].szServerName));
			memcpy(UserServerListInfo[index].szServerIp1, DownServerListInfo->ServerInfo[index].szServerIp1, strlen(DownServerListInfo->ServerInfo[index].szServerIp1));
			memcpy(UserServerListInfo[index].szServerIp2, DownServerListInfo->ServerInfo[index].szServerIp2, strlen(DownServerListInfo->ServerInfo[index].szServerIp2));
			memcpy(UserServerListInfo[index].szServerIp3, DownServerListInfo->ServerInfo[index].szServerIp3, strlen(DownServerListInfo->ServerInfo[index].szServerIp3));

			UserServerListInfo[index].dwServerPort1 = DownServerListInfo->ServerInfo[index].dwServerPort1;
			UserServerListInfo[index].dwServerPort2 = DownServerListInfo->ServerInfo[index].dwServerPort2;
			UserServerListInfo[index].dwServerPort3 = DownServerListInfo->ServerInfo[index].dwServerPort3;

			UserServerListInfoCount++;
		}
	}
	else if(dwCode == smTRANSCODE_FAILCONNECT)
		ServerLoginError        = (smTRANS_COMMAND *)RecvBuff;
	else		
		ServerReturn            = (smTRANS_CHAR_COMMAND2 *)RecvBuff;

	//smTRANSCODE_ISRECORDDATA:  //캐릭터가 존재하는지 확인..
	//smTRANSCODE_INSRECORDDATA: //ID에 새로운 캐릭터 삭제..
	return TRUE;
}

int GameErrorValue = -1;
int SetGameError(int num)
{
	GameErrorValue = num;
	return TRUE;
}

int DrawInterfaceParty()
{
	InterfaceParty.Draw();

	EffectHitBoard.Draw();
	
	/*
	if(MouseButton[0])
	{
		EffectHitBoard.Start("200", TRUE);
		MouseButton[0] = FALSE;
	}
	*/
	return TRUE;
}

int MainInterfaceParty()
{
	InterfaceParty.Main();
	EffectHitBoard.Main();
	return TRUE;
}

int CloseInterfaceParty()
{
	InterfaceParty.Close();
	return TRUE;
}

int	SetInterfaceParty(char *chrName, DWORD chrCode)
{
	InterfaceParty.SetParty(chrName, chrCode);
	return TRUE;
}

int MainInterfaceParty(int x, int y)
{
	InterfaceParty.MainPartyMessage(x, y);
	return TRUE;
}

int DrawInterfaceParty(int x, int y)
{
	InterfaceParty.DrawPartyMessage(x, y);
	return TRUE;
}

//ktj : 퀘스트 안움직이게 하기
extern int QuestnotCharMove;
extern int ClanCharMove;	//클랜용
extern int ClanCLCharMove;	//클랜 채팅리스트용 

BOOL HoStopCharMotion()
{
	//호동 인터페이스 나올때 캐릭터 움직이지 않게..
	if(InterfaceParty.MessageBoxOpenFlag)
	{
		if(pCursorPos.x >=653 && pCursorPos.x <= 653+23 && pCursorPos.y >= 14 && pCursorPos.y <= 14+23)
			return TRUE;

		if(pCursorPos.x >=653 && pCursorPos.x <= 653+23 && pCursorPos.y >= 41 && pCursorPos.y <= 41+23)
			return TRUE;
	}
	

	//ktj : 동료,친구 메뉴 새로고침
	if(InterfaceParty.PartyPosState == PARTY_PROCESS)
	{
		//if(pCursorPos.x >=638 && pCursorPos.x <= 800 && pCursorPos.y >= 125+33 && pCursorPos.y <= 371+33)
		if(600<=pCursorPos.x  && pCursorPos.x <= 800 && pCursorPos.y >= 125+33 && pCursorPos.y <= 371+33)
			return TRUE;
	}

	//ktj :  새로고침
	//퀘스트용
	if(QuestnotCharMove) {
		//if(pCursorPos.x >=(638-180) && pCursorPos.x <= 800 && pCursorPos.y >= 125+33 && pCursorPos.y <= 371+33)
		if(600<= pCursorPos.x && pCursorPos.x <= 800 && pCursorPos.y >= 125+33 && pCursorPos.y <= 371+33)
			return TRUE;
	}


	//클랜용
	if(ClanCharMove) {
		//클랜 배경그림위치
		extern POINT clanBoxPos;
		if( clanBoxPos.x <= pCursorPos.x && pCursorPos.x <= (clanBoxPos.x+64*5) && 
			clanBoxPos.y <= pCursorPos.y && pCursorPos.y <= (clanBoxPos.y+64*5) )
			return TRUE;
	}

	//클랜채팅리스트용
	if(ClanCLCharMove) {
		
		//클랜 배경그림위치
		extern POINT clanCLBoxPos;
		if( clanCLBoxPos.x <= pCursorPos.x && pCursorPos.x <= (clanCLBoxPos.x+256) && 
			clanCLBoxPos.y <= pCursorPos.y && pCursorPos.y <= (clanCLBoxPos.y+256) )
			return TRUE;
	}


	return FALSE;
}

int hoDrawTexImageFloat(int Mat, float putX, float putY, float putSizeX, float putSizeY, float getTexX, float getTexY, float getTexSizeX, float getTexSizeY, float texSizeX, float texSizeY, int alpha)
{
	DRZD3DTLVERTEX tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw		= 1;
		tlVertex[cnt].color		= RGBA_MAKE( 255,255,255,alpha );
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz		= 0;
	}
	
	float surWidth;
	float surHeight;
	
	surWidth  = (float)texSizeX;
	surHeight = (float)texSizeY;
	
	tlVertex[0].sx = putX;
	tlVertex[0].sy = putY;
	tlVertex[0].tu = (1.f/surWidth)*getTexX;
	tlVertex[0].tv = (1.f/surHeight)*getTexY;

	tlVertex[1].sx = putX;
	tlVertex[1].sy = putY+putSizeY;
	tlVertex[1].tu = (1.f/surWidth)*getTexX;
	tlVertex[1].tv = (1.f/surHeight)*(getTexY+getTexSizeY);

	tlVertex[2].sx = putX+putSizeX;
	tlVertex[2].sy = putY;
	tlVertex[2].tu = (1.f/surWidth)*(getTexX+getTexSizeX);
	tlVertex[2].tv = (1.f/surHeight)*getTexY;

	tlVertex[3].sx = putX+putSizeX;
	tlVertex[3].sy = putY+putSizeY;
	tlVertex[3].tu = (1.f/surWidth)*(getTexX+getTexSizeX);
	tlVertex[3].tv = (1.f/surHeight)*(getTexY+getTexSizeY);

	//뒤집힌면 그리기
	//lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	if (renderDevice.IsDevice() != NULL)
	{
		
		// Turn on Z-buffering

		renderDevice.SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE);
		renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
		renderDevice.SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL);
		


		// null out the texture handle
		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, 0);

		// turn on dithering
		renderDevice.SetRenderState(D3DRENDERSTATE_DITHERENABLE, TRUE);

		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREADDRESS, D3DTADDRESS_WRAP);
		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE);

		// D3DFILTER_LINEAR
		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_LINEAR);
		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_LINEAR);
 
		renderDevice.SetRenderState(D3DRENDERSTATE_SPECULARENABLE, TRUE);
		renderDevice.SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, FALSE);

		renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);

		renderDevice.SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
		renderDevice.SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
		renderDevice.SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
		
		smRender.AlphaTestDepth = 60;
		

		renderDevice.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_LINEAR);
		renderDevice.SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_LINEAR);

		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
		
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND , D3DBLEND_SRCALPHA );
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE );

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0] != NULL)
			{
				if (FAILED(renderDevice.SetTexture(0, smMaterial[Mat].smTexture[0])))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}
				
				if (FAILED(renderDevice.DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, tlVertex, 4, NULL)))
				{
					OutputDebugString("DrawPrimitive Error");
					return FALSE;
				}
			}
		}
		
		renderDevice.SetTextureStageState(cnt, D3DTSS_MINFILTER, D3DTFN_LINEAR);
		renderDevice.SetTextureStageState(cnt, D3DTSS_MAGFILTER, D3DTFG_LINEAR);
	}	
	
	return TRUE;
}

// 문자열 비교 짧은 문장의 길이만큼 비교하여 비교 종료 포인터 반환
static int CompString( char *src1 , char *src2 )
{
	int cnt;
	int len1,len2;
	int len;

	len1 = lstrlen( src1 );         //인자로 받은 문자의 길이를 구해 저장
	len2 = lstrlen( src2 );

	if ( len1<len2 ) len = len1;
	else len = len2;

	if ( !len ) return NULL;

	for( cnt=0; cnt<len; cnt++ ) {
		if ( src1[cnt]==0 || src2[cnt]==0 ) break;//문장의 길이가 0이면 종료
		if ( src1[cnt]!=src2[cnt] ) return NULL;  //두문장이 같지않으면 NULL값을 반환
	}

	return cnt;
}

// 공백의 문자열을 잘라낸다
int szSpaceSorting( char *lpString )
{
    int cnt,len;
    len = lstrlen( lpString );
    for(cnt=len-1;cnt>=0;cnt--) {
        if ( lpString[cnt]!=' ' ) {
            lpString[cnt+1]=0;
            break;
        }
    }
    if (cnt<0 ) lpString[0]=0;

    return cnt;
}

char *CpFindString( char *lpData , char *lpFindWord , char *lpSaveBuff , int buffSize )
{
    //버퍼에 저장된 문자를 인자에 맞게 검색해서 저장한다
    int cnt;
    int len;
    int ep;
    int cnt2;
    char *lpsp;

    len = lstrlen( lpData );

    for(cnt=0;cnt<len;cnt++ ) {
        ep = CompString( lpData+cnt , lpFindWord );
        if (ep) {
            lpsp = lpData+cnt+ep;
            for(cnt2=0;cnt2<buffSize-1;cnt2++) {
                if ( lpsp[cnt2]==0x0D || lpsp[cnt2]==0x0A || lpsp[cnt2]== 0  || lpsp[cnt2] == ' ') break;
            }
            if ( lpSaveBuff ) {
                memcpy( lpSaveBuff , lpsp , cnt2 );
                lpSaveBuff[cnt2]=0;
                szSpaceSorting( lpSaveBuff );
            }
            return lpsp;
        }
    }
    return NULL;
}


hoCommandInfo	HoCommandInfo;
BOOL			HoCommandLineFlag = FALSE;
int				HoCommunity = COMMUNITY_TRIGLOW;

BOOL		HoEffectResLoadingFlag = TRUE;

void		HoSetEffectResLoading(BOOL flag)
{
	HoEffectResLoadingFlag = flag;
}

extern POINT3D	WaveCameraPosi;									
extern int		WaveCameraFactor;
extern BOOL		WaveCameraFlag;
extern int		WaveCameraDelay;

extern void		EffectWaveCamera(int factor, int delay)
{
	WaveCameraFlag = TRUE;
	WaveCameraFactor = factor;
	WaveCameraDelay = delay;
}

