#include "game/world/Stage.h"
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


struct	sCOMPACT_MAP {
	Priston::Render::TextureReference	*hTexHandle;
	Priston::Render::TextureReference	*hTexTitleHandle;
	RECT	StageRect;
	sFIELD	*lpField;
	int		rx,ry;

};

sCOMPACT_MAP sCompactMap[4];

int MatArrow;
int MatMapBox;
int	MatPartyPos;
int	MatNpcPos;

//필드 맵 초기화
int InitFieldMap()
{
	ZeroMemory( sCompactMap , sizeof(sCOMPACT_MAP) * 4 );
	MatArrow = CreateTextureMaterial( "Image\\ARROW.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatMapBox = CreateTextureMaterial( "Image\\MapBox.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatPartyPos = CreateTextureMaterial( "Image\\party.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );
	MatNpcPos = CreateTextureMaterial( "Image\\npc.tga" , 0, 0, 0,0, SMMAT_BLEND_ALPHA );

	return TRUE;
}

//필드맵 로딩
int LoadFieldMap( int PosNum , sFIELD *lpField , Priston::World::Stage *lpStage )
{
	int ReadTexFlag = 0;

	if ( !lpField || !lpStage || sCompactMap[PosNum].lpField==lpField ) 
		return TRUE;

	sCompactMap[PosNum].lpField = lpField;

	memcpy( &sCompactMap[PosNum].StageRect , &lpStage->MapRectangle() , sizeof( RECT ) );

	if (  sCompactMap[PosNum].hTexHandle ) {
		smTexture.Delete( sCompactMap[PosNum].hTexHandle );
		sCompactMap[PosNum].hTexHandle = 0;
	}
	if (  sCompactMap[PosNum].hTexTitleHandle ) {
		smTexture.Delete( sCompactMap[PosNum].hTexTitleHandle );
		sCompactMap[PosNum].hTexTitleHandle = 0;
	}


	if ( lpField->szNameMap[0] ) {
		sCompactMap[PosNum].hTexHandle = smTexture.Add( lpField->szNameMap, 0 );
		sCompactMap[PosNum].hTexHandle->TexSwapMode = FALSE;

		sCompactMap[PosNum].rx = (lpStage->MapRectangle().right - lpStage->MapRectangle().left)>>FLOATNS;
		sCompactMap[PosNum].ry = (lpStage->MapRectangle().bottom - lpStage->MapRectangle().top)>>FLOATNS;

		ReadTexFlag = TRUE;
	}
	else {
		sCompactMap[PosNum].hTexHandle = 0;
		return FALSE;
	}

	if ( lpField->szNameTitle[0] ) {
		sCompactMap[PosNum].hTexTitleHandle = smTexture.Add( lpField->szNameTitle, 0 );
		sCompactMap[PosNum].hTexTitleHandle->TexSwapMode = FALSE;

		ReadTexFlag = TRUE;
	}
	else {
		sCompactMap[PosNum].hTexTitleHandle = 0;
		return FALSE;
	}

	if ( ReadTexFlag )	ReadTextures();

	return TRUE;
}
//그림 출력
int psDrawTexImage( Priston::Render::TextureReference *hTexHandle , float x, float y, float w, float h ,
				   float fx, float fy, float fw, float fh, int Transp , int specular);//그림 출력

int psDrawTexImage_Point( Priston::Render::TextureReference *hTexHandle , float x, float y, float w, float h ,
				   float fx, float fy, float fw, float fh, int Transp , int specular);

int psDrawTexImage2( Priston::Render::TextureReference *hTexHandle , float *x, float *y,
					float fx, float fy, float fw, float fh, int Transp , int specular);

int DrawMapArrow( int x, int y, int Angle );
int psSetDefaultRenderState();

//필드 맵 그리기
int DrawFieldMap( sCOMPACT_MAP *lpCompactMap , int px, int py , int size );

int FieldMapDrawMode = 2;

int FieldMapDrawSize[3] = { 8 , 16 , 24 };
int FieldMapViewSize1 = 18*64*fONE;
int FieldMapViewSize2 = 8*64*fONE;

//필드 맵 그리기
int MainFieldMap()
{
	if ( FieldMapViewSize1>FieldMapViewSize2 ) {
		FieldMapViewSize2 += 2048;
		if ( FieldMapViewSize1<FieldMapViewSize2 )
			FieldMapViewSize2 = FieldMapViewSize1;
	}

	if ( FieldMapViewSize1<FieldMapViewSize2 ) {
		FieldMapViewSize2 -= 2048;
		if ( FieldMapViewSize1>FieldMapViewSize2 )
			FieldMapViewSize2 = FieldMapViewSize1;
	}


	return TRUE;
}

extern int MatEachBox;
//미니맵에 파티 유저 표시
int	DrawMapPartyPlayer( int px, int py );
//미니맵에 NPC 표시
int	DrawMapNPC( int px, int py );

//필드미니맵의 마우스 위치 확인
int	GetFieldMapCursor()
{
	int px=656+(WinSizeX-800);
	int py=426+(WinSizeY-600);

	if ( WinSizeX<=800 && cSkill.OpenFlag ) return FALSE;

	if ( pCursorPos.x>px && pCursorPos.x<px+128 && pCursorPos.y>py && pCursorPos.y<py+128 && lpCurPlayer->dwTradeMsgCode==0 ) {

		if ( lpCurPlayer->OnStageField>=0 && 
			(StageField[lpCurPlayer->OnStageField]->FieldCode==rsSOD_FIELD || StageField[lpCurPlayer->OnStageField]->FieldCode==QUEST_ARENA_FIELD ) )  {

				return FALSE;
			}

		return TRUE;
	}

	return FALSE;
}

//필드 맵 그리기
int DrawFieldMap()
{
	int px=656+(WinSizeX-800);
	int py=426+(WinSizeY-600);
	int sz;
	int flCode;
	int	dSpe;
/*
	if ( VRKeyBuff['1'] ) FieldMapDrawMode=0;
	if ( VRKeyBuff['2'] ) FieldMapDrawMode=1;
	if ( VRKeyBuff['3'] ) FieldMapDrawMode=2;
*/
	if ( lpCurPlayer->dwTradeMsgCode )		//개인상점 오픈중
		return FALSE;

	if ( lpCurPlayer->OnStageField>=0 && 
		( StageField[lpCurPlayer->OnStageField]->FieldCode==rsSOD_FIELD || 
		StageField[lpCurPlayer->OnStageField]->FieldCode==QUEST_ARENA_FIELD ||
		StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_ACTION ||
				//작성자 : 하 대 용
		//보스존 36번 필드는 미니맵을 활성화 시키지 않는다.
		StageField[lpCurPlayer->OnStageField]->FieldCode == 36 ) ) 
	{
		return FALSE;
	}


	if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_DUNGEON ) {
		FieldMapDrawMode = 1;//0;
	}
	else {

		FieldMapDrawMode = 2;
	}



	renderDevice.BeginScene();

	FieldMapViewSize1 = FieldMapDrawSize[FieldMapDrawMode]*64*fONE;
	sz = FieldMapViewSize2;

	psSetDefaultRenderState();

	//색깔있는 상자 그린다
	dsDrawColorBox( RGBA_MAKE(0,0,0,128) , px , py, 128,128 );

	//필드 맵 그리기
	DrawFieldMap( &sCompactMap[1], px+1, py+1 , sz );
	//필드 맵 그리기
	DrawFieldMap( &sCompactMap[0], px+1, py+1 , sz );

	//미니맵에 NPC 표시
	DrawMapNPC( px+64,py+64 );

	//파티원 위치 표시
	if ( InterfaceParty.PartyMemberCount )
		DrawMapPartyPlayer( px+64,py+64 );


	//화살표 그리기
	DrawMapArrow( px+64,py+64, lpCurPlayer->Angle.y );


	if ( GetFieldMapCursor()==TRUE )
		dSpe = 96;
	else
		dSpe = 0;

	if ( MatMapBox>=0 )	{
		dsDrawTexImage( MatMapBox , px,py,128,128 ,255, dSpe );
	}

	flCode = 0;
	if ( lpCurPlayer->OnStageField>=0 ) {
		if ( StageField[lpCurPlayer->OnStageField]==sCompactMap[0].lpField ) flCode = 0;
		if ( StageField[lpCurPlayer->OnStageField]==sCompactMap[1].lpField ) flCode = 1;
	}

	if ( sCompactMap[flCode].hTexTitleHandle ) {
		//dsDrawTexImage( sCompactMap[flCode].hTexTitleHandle  , px,py-16,128,16 ,255, 0 );
		psDrawTexImage_Point( sCompactMap[flCode].hTexTitleHandle , (float)px,(float)py-16,128,16 , 0,0,1.0f,1.0f,255, dSpe>>2 );
	}

	renderDevice.EndScene();

	return TRUE;
}


//미니맵에 파티 유저 표시
int	DrawMapPartyPlayer( int px, int py )
{
	int cnt;
	int	x,y;
	int	size;
	float sz;
	float sx,sy;
	float fx,fy;
	int dist;

	size = FieldMapViewSize2;
	sz = (float)(FieldMapViewSize2/64);
	fx = (float)px;
	fy = (float)py;

	for(cnt=0;cnt<InterfaceParty.PartyMemberCount;cnt++) {
		if ( InterfaceParty.PartyMember[cnt].ChrCode!=lpCurPlayer->dwObjectSerial ) {
			x = InterfaceParty.PartyMember[cnt].CharacterPos.x-lpCurPlayer->pX;
			y = InterfaceParty.PartyMember[cnt].CharacterPos.z-lpCurPlayer->pZ;
			if ( abs(x)<size && abs(y)<size ) {
				sx = fx+(((float)x)/sz);
				sy = fy-(((float)y)/sz);

				x>>=FLOATNS;
				y>>=FLOATNS;
				dist = x*x+y*y;
				if ( dist<PARTY_GETTING_DIST2 )
					dsDrawTexImageFloat( MatPartyPos , sx-3,sy-3,8,8 ,255, 0 );
				else
					dsDrawTexImageFloat( MatPartyPos , sx-3,sy-3,8,8 ,RGBA_MAKE(255,0,0,255), 0 );

			}
		}
	}

	return TRUE;
}


//미니맵에 NPC 표시
int	DrawMapNPC( int px, int py )
{
	int cnt;
	int	x,y;
	int	size;
	float sz;
	float sx,sy;
	float fx,fy;
	int TransNum;

	size = FieldMapViewSize2;
	sz = (float)(FieldMapViewSize2/64);
	fx = (float)px;
	fy = (float)py;

	TransNum = 127;
/*
	TransNum = dwPlayTime>>3;
	if ( (TransNum&0x80)==0 ) {
		TransNum &= 0x7F;
	}
	else {
		TransNum = 127-(TransNum&0x7F);
	}
*/

	for( cnt=Priston::Actors::ActorSlots::Next(0);cnt<OTHER_PLAYER_MAX;cnt=Priston::Actors::ActorSlots::Next(cnt+1)) {
		if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].smCharInfo.State==smCHAR_STATE_NPC ) {
			x = chrOtherPlayer[cnt].pX-lpCurPlayer->pX;
			y = chrOtherPlayer[cnt].pZ-lpCurPlayer->pZ;
			if ( abs(x)<size && abs(y)<size ) {
				//화살표 그리기
				sx = fx+(((float)x)/sz);
				sy = fy-(((float)y)/sz);
				dsDrawTexImageFloat( MatNpcPos , sx-3,sy-3,8,8 ,TransNum+128, 0 );
			}
		}
	}

	return TRUE;
}




int DrawMapArrow( int x, int y, int Angle )
{
	float fx[4],fy[4];
	int sinY,cosY;
	int dx[4],dy[4];
	int cnt;

	sinY = GetSin[ Angle&ANGCLIP ];
	cosY = GetCos[ (Angle+ANGLE_180)&ANGCLIP ];

	dx[0] = -8; dy[0] = -8;
	dx[1] = -8; dy[1] =  8;
	dx[2] =  8; dy[2] = -8;
	dx[3] =  8; dy[3] =  8;


	for( cnt=0;cnt<4;cnt++) {
		fx[cnt] = (float) (( dy[cnt]*sinY + dx[cnt]*cosY )>>8);
		fy[cnt] = (float) (( dy[cnt]*cosY - dx[cnt]*sinY )>>8);
		fx[cnt] /= 256;
		fy[cnt] /= 256;
		fx[cnt] += (float)x;
		fy[cnt] += (float)y;
	}


	psDrawTexImage2( smMaterial[MatArrow].smTexture[0] , fx , fy, 0,0,1,1,255,0 );
//	psDrawTexImage2( 0 , fx , fy, 0,0,1,1,255,0 );


	return TRUE;
}

//필드 맵 그리기
int DrawFieldMap( sCOMPACT_MAP *lpCompactMap , int px, int py , int size )
{

	int x,z;
	int w,h;
	int left,right,bottom,top;
	float fx,fy,fw,fh;

	float dx,dy,dw,dh;
	float sc;

	if ( !lpCompactMap->lpField || !lpCompactMap->hTexHandle ) return FALSE;

	w = lpCompactMap->rx;
	h = lpCompactMap->ry;
	x = (lpCurPlayer->pX-lpCompactMap->StageRect.left);
//	z = (lpCurPlayer->pZ-lpCompactMap->StageRect.top);
	z = (lpCompactMap->StageRect.bottom-lpCurPlayer->pZ);

	left = x-size;
	right = x+size;
	top = z-size;
	bottom = z+size;
/*
	fx = ((float)(left/w))/fONE;
	fw = ((float)(right/w))/fONE;
	fy = ((float)(top/h))/fONE;
	fh = ((float)(bottom/h))/fONE;
*/
	dx = (float)px;
	dy = (float)py;
	dw = 126;
	dh = 126;

	float fpx;
	float fpy;
	float fmx,fmy;

	fpx = ((float)((size>>FLOATNS))) / (float)w ;
	fpy = ((float)((size>>FLOATNS))) / (float)h ;

	fmx = ((float)(x>>FLOATNS))/(float)w;
	fmy = ((float)(z>>FLOATNS))/(float)h;

	fx = fmx-fpx;
	fw = fmx+fpx;

	fy = fmy-fpy;
	fh = fmy+fpy;

	if ( (fx<0 && fw<0) || (fx>1 && fw>1 ) ) return FALSE;
	if ( (fy<0 && fh<0) || (fy>1 && fh>1 ) ) return FALSE;

	if ( fx<0 ) {
		sc = (-fx*(64/fpx));
		dx = dx+sc;
		dw = dw-sc;
		fx = 0;
	}
	if ( fw>1 ) {
		sc = ((fw-1)*(64/fpx));
		dw = dw-sc;
		fw = 1;
	}

	if ( fy<0 ) {
		sc = (-fy*(64/fpy));
		dy = dy+sc;
		dh = dh-sc;
		fy = 0;
	}
	if ( fh>1 ) {
		sc = ((fh-1)*(64/fpy));
		dh = dh-sc;
		fh = 1;
	}

	psDrawTexImage( lpCompactMap->hTexHandle , dx,dy,dw,dh , fx,fy,fw,fh,255, 0 );

	return TRUE;
}

