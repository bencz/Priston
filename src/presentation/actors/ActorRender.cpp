#include "common.h"

#include "smLib3d/smd3d.h"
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
#include "presentation/actors/ActorRenderSupport.h"

#define VIEW_HIGH_DIST	36864			//(64*3)		
#define VIEW_MID_DIST	102400			//(64*5)		

void DrawTalkZoom( smCHAR *lpChar, smPAT3D *lpPattern, float fx, float fy )
{
	if( lpChar == NULL )
		return;

	POINT3D TalkCameraPos;

	smOBJ3D	*lpObj = lpPattern->GetObjectFromName("Head");
	if( lpObj == NULL )
	{
		TalkCameraPos.y = lpChar->PatHeight - 10*fONE;
		TalkCameraPos.x = 0;
		TalkCameraPos.z = 0;
	}
	else
	{
		smMATRIX *mWorld;
		POINT3D angle;

		ZeroMemory( &angle, sizeof( POINT3D ) );
		angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

		mWorld = &lpObj->mWorld;

		AnimObjectTree( lpObj, lpChar->frame, angle.x, angle.y, angle.z );

		TalkCameraPos.x = mWorld->_41;
		TalkCameraPos.z = mWorld->_42;
		TalkCameraPos.y = mWorld->_43;
	}

	if( lpChar->smCharInfo.State == smCHAR_STATE_ENEMY )
	{
		TalkCameraPos.y += lpChar->smCharInfo.ArrowPosi[0]*fONE;
		TalkCameraPos.z += lpChar->smCharInfo.ArrowPosi[1]*fONE;
	}

	//
	int x,y,z,w,h;
	int mx,my,he;
	POINT3D angle;
	int dist;
	int	ObjSizeBack;

	mx = MidX;
	my = MidY;

	MidX = (int)((float)WinSizeX * fx );
	MidY = (int)((float)WinSizeY * fy );

	int chrHeight;	
	if ( lpChar->smCharInfo.State <= TRUE )  
		chrHeight = lpChar->PatHeight - 8*fONE;
	else
		chrHeight = lpChar->PatHeight;

	w = (int)((float)WinSizeX/4);
	h = (int)((float)WinSizeY/2);

	w += 20;
	h += 20;

	smRender.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH*3;
	smRender.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT*2;

	dist = 30*fONE;
	he = -1*fONE;

	dist += TalkCameraPos.y;
	const int cameraZ = FitPortraitCameraZ(lpChar, dist+TalkCameraPos.z, w, WinSizeY);

	extern int	MatEachBox;
	if( MatEachBox >= 0 )
	{
		renderDevice.BeginScene();
		dsDrawColorBox( RGBA_MAKE( 8, 10, 12, 255 ), MidX-(w>>1)+4,
			MidY-(h>>1)+4, w-8, h-8 );
		dsDrawTexImage( MatEachBox , MidX-(w>>1), MidY-(h>>1), w,h, 255, 0 );
		renderDevice.EndScene();
	}

	// The portrait is an immediate 3D pass. Submit its background first.
	renderDevice.FlushUi();
	renderDevice.ClearViewport(D3DCLEAR_ZBUFFER);
	renderDevice.SetSceneScissor(true, MidX-(w>>1)+4, MidY-(h>>1)+4,
		MidX+(w>>1)-4, MidY+(h>>1)-4);

	smCHAR_SetCameraPosi( TalkCameraPos.x , TalkCameraPos.y+he, cameraZ, 0, ANGLE_180,0 );

	x = lpChar->pX;
	y = lpChar->pY;
	z = lpChar->pZ;
	memcpy( &angle, &lpChar->Angle, sizeof( POINT3D ) );

	lpChar->pX = 0;
	lpChar->pY = 0;
	lpChar->pZ = 0;
	ZeroMemory( &lpChar->Angle, sizeof( POINT3D ) );

	ObjSizeBack = lpChar->smCharInfo.wPlayClass[1];
	lpChar->smCharInfo.wPlayClass[1] = 0;
	
	lpChar->Draw();
	renderDevice.SetSceneScissor(false);

	lpChar->smCharInfo.wPlayClass[1] = ObjSizeBack;

	lpChar->pX = x;
	lpChar->pY = y;
	lpChar->pZ = z;
	memcpy( &lpChar->Angle, &angle, sizeof( POINT3D ) );
	
	MidX = mx;
	MidY = my;

	smRender.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH;
	smRender.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT;
}

int smCHAR_SetCameraPosi( int x,int y,int z, int angX,int angY,int angZ )
{
	smCHAR_CameraX = x;
	smCHAR_CameraY = y;
	smCHAR_CameraZ = z;

	smCHAR_CameraAngX = angX;
	smCHAR_CameraAngY = angY;
	smCHAR_CameraAngZ = angZ;

	return TRUE;
}

int SetRenderBlinkColor(smCHARTOOL *smCharTool)
{
	int BlinkMsk;
	int BlinkTime;
	int bTime;
	int Blink, r, g, b, a;

	bb_r = smRender.Color_R;
	bb_g = smRender.Color_G;
	bb_b = smRender.Color_B;
	bb_a = smRender.Color_A;

	if (smCharTool->ColorBlink == 0) return NULL;

	Blink = smCharTool->ColorBlink;
	r = smCharTool->sColors[SMC_R];
	g = smCharTool->sColors[SMC_G];
	b = smCharTool->sColors[SMC_B];
	a = smCharTool->sColors[SMC_A];

	if (Blink<0) {
		smRender.Color_R += r;
		smRender.Color_G += g;
		smRender.Color_B += b;
		smRender.Color_A += a;

		return NULL;
	}

	BlinkTime = (1 << Blink);
	BlinkMsk = BlinkTime - 1;

	bTime = dwPlayTime&BlinkMsk;

	if (dwPlayTime&BlinkTime) {
		smRender.Color_R += (bTime*r) >> Blink;
		smRender.Color_G += (bTime*g) >> Blink;
		smRender.Color_B += (bTime*b) >> Blink;
		if (a<0) smRender.Color_A += (bTime*a) >> Blink;
	}
	else {
		bTime = BlinkMsk - bTime;
		smRender.Color_R += (bTime*r) >> Blink;
		smRender.Color_G += (bTime*g) >> Blink;
		smRender.Color_B += (bTime*b) >> Blink;
		if (a<0) smRender.Color_A += (bTime*a) >> Blink;
	}

	if (a>0)
		smRender.Color_A -= a;

	bTime = (bTime*fONE) >> Blink;
	if (!bTime) bTime = 1;

	if (smCharTool->TexMixCode >= 0) {
		SetItem2PassTexture(smCharTool->TexMixCode, smCharTool->TexScroll);
	}

	return  bTime;
}

int RestoreRenderBlinkColor()
{
	smRender.Color_R = bb_r;
	smRender.Color_G = bb_g;
	smRender.Color_B = bb_b;
	smRender.Color_A = bb_a;

	SetItem2PassTexture(-1);

	return TRUE;
}

int smCHAR::VirtualDraw()
{

	POINT	sPos;
	POINT3D CameraPosi , CameraAngle;
	int		He;

	//패턴 유무 체크 ( 통신시 파일 모델수신이 안된경우 )
	if ( !DisplayFlag || !MotionInfo ) return FALSE;

	//수신시간 확인하여 3초 초과 캐릭터 화면 비표시
	if 	( ActionPattern==99 ) {
		if ( LastPlayDataType ) {
			//원거리 교신 ( 데이타의 정확도가 떨어짐 )
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER_FAR)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
		else {
			//근거리 교신
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
	}
	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	He = PatHeight;
	if ( He<44*fONE ) He=44*fONE;

	smRender.SetCameraPosi( CameraPosi.x,CameraPosi.y,CameraPosi.z,CameraAngle.x,CameraAngle.y,CameraAngle.z );
	RendPoint.z = smRender.GetRect2D( pX , pY+(He>>1), pZ , 44*fONE , He , &RendRect2D , &sPos );
	RendPoint.x = sPos.x;
	RendPoint.y = sPos.y;

	if ( RendPoint.z>0 && sPos.x>0 && sPos.x<WinSizeX && sPos.y>0 && sPos.y<WinSizeY ) {
		RendSucess = TRUE;
		return TRUE;
	}

	return FALSE;
}

int smCHAR::Draw()
{

	POINT3D CameraPosi , CameraAngle;
	POINT3D angle;
	smPAT3D *pat;
	POINT	sPos;
	POINT3D	sPos3;
	int		He;

	int dx,dy,dz , dDist;
	_MODELGROUP	*lpModelGroup;

	int	BlinkFlag = 0;
	smMATRIX	Mat;
	int		BlinkLevel;
	int		BlinkScale;


	RendSucess = 0;
	FlagShow = 0;

	//패턴 유무 체크 ( 통신시 파일 모델수신이 안된경우 )
	if ( !DisplayFlag || !MotionInfo ) return FALSE;

	//모델데이타 삭제된 오류
	if ( lpDinaPattern->UseCount<=0 ) {
		Close();
		if ( smConfig.DebugMode ) AddChatBuff( "Remove the model error" );
		return FALSE;
	}


	//Character display aspect ratio greater than 3 seconds to acknowledge time
	if 	( ActionPattern==99 )
	{
		if ( LastPlayDataType )
		{
			//원거리 교신 ( 데이타의 정확도가 떨어짐 )
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER_FAR)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
		else {
			//근거리 교신
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
	}

	FlagShow = TRUE;

	dx = (smCHAR_CameraX - pX)>>FLOATNS;
	dy = (smCHAR_CameraY - pY)>>FLOATNS;
	dz = (smCHAR_CameraZ - pZ)>>FLOATNS;

	dDist = dx*dx+dy*dy+dz*dz;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	/*
		if ( GetProjPosi( x,y,z , &CameraPosi , &CameraAngle )==TRUE ) {
			smSayBox.DrawText( 0 , x , y , z );
		}
	*/

	memcpy( &angle, &Angle , sizeof( POINT3D ) );
	angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

	if ( ActionGameMode ) 
	{
		if ( angle.y>ANGLE_180 )
			angle.y = ANGLE_270;
		else
			angle.y = ANGLE_90;
	}

	Posi.x = pX;
	Posi.y = pY;
	Posi.z = pZ;


	Pattern->SetPosi( &Posi , &angle );

	//프레임 확인 ( 없는 캐릭터의 프레임 오류 처리를 위해 )
	if ( Pattern->TmParent && Pattern->TmParent->MaxFrame>(int)frame ) 
		Pattern->Frame = frame;
	else
		Pattern->Frame = 80;			//프레임 오류

	char *ModelNameList[4];

	int	cr,cg,cb,ca,cnt,sR,sG,sB,sA;
	int nl=0;

	cr = smRender.Color_R;
	cg = smRender.Color_G;
	cb = smRender.Color_B;
	ca = smRender.Color_A;
/*
		if ( smCharInfo.wPlayClass[0] ) {
			//보스 몬스터
			if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
				sAddColorEffect[SMC_R] = 100;
				sAddColorEffect[SMC_G] = 50;
				sAddColorEffect[SMC_B] = 70;
			}
		}
*/

	//일반 몬스터
	sR = sAddColorEffect[SMC_R];
	sG = sAddColorEffect[SMC_G];
	sB = sAddColorEffect[SMC_B];
	sA = sAddColorEffect[SMC_A];

	if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS ) 
	{
		//보스 몬스터
		cnt = Counter&0x1F;
		if ( (Counter&0x20)==0 ) {
			cnt = 0x1F-cnt;
		}
		sR = (sR*cnt)>>5;
		sG = (sG*cnt)>>5;
		sB = (sB*cnt)>>5;
	}


	smRender.Color_R = cr+AttackAnger+sR;
	smRender.Color_G = cg-(AttackAnger>>1)+sG+abs(DispPoison);
	smRender.Color_B = cb+abs(AttackIce)+sB;
	smRender.Color_A = ca+DisplayAlpha-(abs(AttackIce)>>1)+sA;

	if ( PlayCurseQuest ) {
		//퀘스트 저주
		smRender.Color_R += 100;
		smRender.Color_B += 100;
	}
	if ( PlayDistortion && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
		//디스토션 걸리면 색깔 점멸
		//cnt = dwPlayTime>>7;
		smRender.DistortionMesh = TRUE;
		smRender.Color_R += 80;
		smRender.Color_G += 80;
	}


	if ( smCharInfo.wPlayClass[1] ) {
		//크기 키우기
		smRender.ObjectVertexScale = smCharInfo.wPlayClass[1];
	}

	if ( DarkLevel>0 && OnStageField>=0 && StageField[OnStageField]->State==FIELD_STATE_VILLAGE ) {
		//마을에서는 동적조명 적용 안되도록 강제 설정
		nl = DarkLevel>>1;
		smRender.Color_R += nl;
		smRender.Color_G += nl;
		smRender.Color_B += nl;

		if ( smRender.nRendLight>0 && smRender.smRendLight[0].Range==DarkLightRange ) {
			smRender.smRendLight[0].Range = 0;
			smRender.MarkLightStateDirty();
			nl = 1;
		}
		else
			nl = 0;
	}


	if ( MotionInfo->State==CHRMOTION_STATE_DEAD )
	{
		if ( FrameCounter>400 ) 
		{
			cnt = 100;
			smRender.Color_R -= cnt;
			smRender.Color_G -= cnt;
			smRender.Color_B -= cnt;
		}
		else {
			if ( FrameCounter>200 ) {
				cnt = (FrameCounter-200)>>1;
				smRender.Color_R -= cnt;
				smRender.Color_G -= cnt;
				smRender.Color_B -= cnt;

			}
		}

		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_FIGON || smCharInfo.dwCharSoundCode==snCHAR_SOUND_STYGIANLORD || 
			smCharInfo.dwCharSoundCode==snCHAR_SOUND_GUARDIAN_SAINT || smCharInfo.dwCharSoundCode==snCHAR_SOUND_S_F_ELEMENTAL ||
			smCharInfo.dwCharSoundCode==snCHAR_SOUND_CHAOSCARA )
		{
			//파이곤 죽을때 서서히 사라짐
			smRender.Color_A = ca-(FrameCounter<<1);
			if ( smRender.Color_A<-400 ) goto rendSkip;
			DisplayAlpha = 100;
		}
	}


	//거리별 메쉬 정밀도 변경해 가며 렌더링
	lpModelGroup = &smMotionInfo->DefaultModel;

	if ( dDist<VIEW_HIGH_DIST && smMotionInfo->HighModel.ModelNameCnt  ) 
		lpModelGroup = &smMotionInfo->HighModel;

	if ( dDist>VIEW_MID_DIST && smMotionInfo->LowModel.ModelNameCnt  ) 
		lpModelGroup = &smMotionInfo->LowModel;
/*
	//프레임 범위 벗어나는지 확인하기 ( 디버그용 )
	if ( frame<(MotionInfo->StartFrame*160) || frame>(MotionInfo->EndFrame*160) ) {
		cnt = cnt;
	}
*/
	//######################################################################################
	//작 성 자 : 오 영 석
	if( TalkFrame ) // && (PatDispMode & DISP_MODE_PATTALK) )
	{
		if( TalkPattern->MaxFrame > (int)TalkFrame )
			TalkPattern->Frame = TalkFrame;
		else
			TalkFrame = 0;	// 프레임 오류
	}
	//######################################################################################

	if ( PatDispMode&DISP_MODE_PATMAIN )
	{
		//프레임 캐시 초기화 ( 안그러면 캐릭터 죽을때 찌그러짐 )
		if ( Pattern->TmParent ) Pattern->TmParent->TmLastFrame = -1;
		else Pattern->TmLastFrame = -1;

		if ( lpModelGroup->ModelNameCnt ) 
		{
			ModelNameList[0] = lpModelGroup->szModelName[0];
			ModelNameList[1] = lpModelGroup->szModelName[1];
			ModelNameList[2] = lpModelGroup->szModelName[2];
			ModelNameList[3] = lpModelGroup->szModelName[3];
			//######################################################################################
			//작 성 자 : 오 영 석
			if( TalkFrame && lpTalkMotionInfo->State )
				RendSucess += Pattern->ChoiseRenderD3D( &CameraPosi, &CameraAngle, ModelNameList, lpModelGroup->ModelNameCnt, TalkPattern, &FrameInfo );
			else
                RendSucess += Pattern->ChoiseRenderD3D( &CameraPosi, &CameraAngle, ModelNameList, lpModelGroup->ModelNameCnt, &FrameInfo );
			//######################################################################################			
		}
		//######################################################################################
		//작 성 자 : 오 영 석
		else
		{
            if( TalkFrame && lpTalkMotionInfo->State )
				RendSucess += Pattern->RenderD3D( &CameraPosi, &CameraAngle, TalkPattern, &FrameInfo );
			else
				RendSucess += Pattern->RenderD3D( &CameraPosi, &CameraAngle, &FrameInfo );
		}
		//######################################################################################
	}

	//머리및 보조 패턴 출력
	if ( lpDinaPattern2 && Pattern2 && PatDispMode&DISP_MODE_PATSUB )
	{
		lpModelGroup = &lpDinaPattern2->lpModelInfo->DefaultModel;

		if ( dDist<VIEW_HIGH_DIST && lpDinaPattern2->lpModelInfo->HighModel.ModelNameCnt  ) 
			lpModelGroup = &lpDinaPattern2->lpModelInfo->HighModel;

		if ( dDist>VIEW_MID_DIST && lpDinaPattern2->lpModelInfo->LowModel.ModelNameCnt  ) 
			lpModelGroup = &lpDinaPattern2->lpModelInfo->LowModel;


		Pattern2->SetPosi( &Posi , &angle );
		if ( Pattern2->TmParent && Pattern2->TmParent->MaxFrame>(int)frame ) 
			Pattern2->Frame = frame;

		//프레임 캐시 초기화 ( 안그러면 캐릭터 죽을때 찌그러짐 )
		if ( Pattern2->TmParent ) 
			Pattern2->TmParent->TmLastFrame = -1;
		else 
			Pattern2->TmLastFrame = -1;

		if ( lpModelGroup->ModelNameCnt ) 
		{
			ModelNameList[0] = lpModelGroup->szModelName[0];
			ModelNameList[1] = lpModelGroup->szModelName[1];
			ModelNameList[2] = lpModelGroup->szModelName[2];
			ModelNameList[3] = lpModelGroup->szModelName[3];
			//######################################################################################
			//작 성 자 : 오 영 석
			if( TalkFrame && lpTalkMotionInfo->State )
				RendSucess += Pattern2->ChoiseRenderD3D( &CameraPosi, &CameraAngle, ModelNameList, lpModelGroup->ModelNameCnt, TalkPattern, &FrameInfo );
			else
                RendSucess += Pattern2->ChoiseRenderD3D( &CameraPosi, &CameraAngle, ModelNameList, lpModelGroup->ModelNameCnt, &FrameInfo );
			//######################################################################################			
		}
		//######################################################################################
		//작 성 자 : 오 영 석
		else
		{
            if( TalkFrame && lpTalkMotionInfo->State )
				RendSucess += Pattern2->RenderD3D( &CameraPosi, &CameraAngle, TalkPattern, &FrameInfo );
			else
				RendSucess += Pattern2->RenderD3D( &CameraPosi, &CameraAngle, &FrameInfo );
		}
		//######################################################################################
	}

	smRender.ObjectVertexScale = 0;

	if ( RendSucess )
	{
		int We = 44*fONE;
		He = PatHeight;

		if ( smCharInfo.wPlayClass[1] ) {
			//크기 키우기
			He = (He*smCharInfo.wPlayClass[1])>>FLOATNS;
		}

		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) 
		{
			We = He*2;
		}

		if ( He<44*fONE ) He=44*fONE;

		smRender.SetCameraPosi( CameraPosi.x,CameraPosi.y,CameraPosi.z,CameraAngle.x,CameraAngle.y,CameraAngle.z );
		//RendPoint.z = smRender.GetRect2D( pX , pY+(24*fONE), pZ , 32*fONE , 40*fONE , &RendRect2D , &sPos );
		RendPoint.z = smRender.GetRect2D( pX , pY+(He>>1), pZ , We , He , &RendRect2D , &sPos );
		RendPoint.x = sPos.x;
		RendPoint.y = sPos.y;
	}


	if ( !Pattern->TmParent || !DisplayTools )
	{
		smRender.Color_R = cr;
		smRender.Color_G = cg;
		smRender.Color_B = cb;
		smRender.Color_A = ca;
		if ( nl )
		{
			smRender.smRendLight[0].Range=DarkLightRange;
			smRender.MarkLightStateDirty();
		}
		smRender.DistortionMesh = FALSE;
		return TRUE;
	}


	//Weapons and attached goods output
	if ( MotionInfo->State==CHRMOTION_STATE_ATTACK && dwPlayTime & 0x20 ) 
		BlinkFlag = TRUE;

	if ( BlinkFlag && !ShootingMode ) 
	{
		smRender.Color_R +=80;
		smRender.Color_G +=80;
		smRender.Color_B +=80;
	}

	Rend_HvLeftHand = TRUE;			//Weapons rendering absence
	Rend_HvRightHand = TRUE;		//Weapons rendering absence

	if ( smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER ) 
	{
		if ( dwItemSetting==0 || (OnStageField>=0 && StageField[OnStageField]->State!=FIELD_STATE_VILLAGE && MotionInfo->State!=CHRMOTION_STATE_YAHOO ) )
		{
			if ( HvLeftHand.PatTool ) 
			{
				pat = HvLeftHand.PatTool;

				if ( (HvLeftHand.dwItemCode&sinITEM_MASK2)==sinDS1 ) 
				{
					if ( (dwDispAppSkill&SKILL_APPMASK_SPARK_SHIELD) && PatSparkShield && smCharInfo.JOB_CODE==JOBCODE_MECHANICIAN) 
					{
						if ( MotionInfo->State==CHRMOTION_STATE_SKILL && (AttackSkil&0xFF)==SKILL_PLAY_SPARK_SHIELD && MotionEvent==0 )
							pat = HvLeftHand.PatTool;
						else
							pat = PatSparkShield;
					}
					if ( (dwDispAppSkill&SKILL_APPMASK_SPARK_SHIELD) && PatDivineShield && smCharInfo.JOB_CODE==JOBCODE_KNIGHT) 
					{
						if ( MotionInfo->State==CHRMOTION_STATE_SKILL && (AttackSkil&0xFF)==SKILL_PLAY_DIVINE_INHALATION && MotionEvent==0 )
							pat = HvLeftHand.PatTool;
						else
							pat = PatDivineShield;
					}
					if ( (dwDispAppSkill&SKILL_APPMASK_GODLY_SHIELD) && PatGodlyShield && smCharInfo.JOB_CODE==JOBCODE_KNIGHT)
					{
						if ( MotionInfo->State==CHRMOTION_STATE_SKILL && (AttackSkil&0xFF)==SKILL_PLAY_GODLY_SHIELD && MotionEvent==0 )
							pat = HvLeftHand.PatTool;
						else
							pat = PatGodlyShield;
					}
				}

				if ( MotionInfo->State==CHRMOTION_STATE_SKILL && 
					((AttackSkil&0xFF)==SKILL_PLAY_SHIELD_STRIKE || (AttackSkil&0xFF)==SKILL_PLAY_SOUL_SUCKER) && ShieldObjBip ) 
				{

					pat->LinkParentObject(  AnimPattern , ShieldObjBip );

					cr = smRender.Color_R;
					cg = smRender.Color_G;
					cb = smRender.Color_B;

					smRender.Color_R+=100;
					smRender.Color_G+=100;
					smRender.Color_B+=80;

				}
				else
				{
					pat->LinkParentObject(AnimPattern, HvLeftHand.ObjBip);
				}

				pat->SetPosi( &Posi , &angle );
				pat->Frame = frame;

				//Matrix copy
				memcpy( &HvLeftHand_Matrix , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );

				if ( !HvLeftHand.ColorBlink || !HvLeftHand.sColors[SMC_A] ) 
				{
					//Flashing Color Settings
					BlinkLevel = SetRenderBlinkColor( &HvLeftHand );

					//Flashing Scale
					if ( HvLeftHand.BlinkScale && BlinkLevel ) 
					{
						smIdentityMatrix( Mat );
						if ( HvLeftHand.BlinkScale<0 ) 
							BlinkScale = -HvLeftHand.BlinkScale;
						else
							BlinkScale = (BlinkLevel*HvLeftHand.BlinkScale)>>FLOATNS;
						Mat._11 = BlinkScale;
						Mat._22 = BlinkScale;
						Mat._33 = BlinkScale;
						pat->Frame =  -1;
						memcpy( &pat->obj3d[0]->mWorld , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );
						smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
					}

					pat->RenderD3D( &CameraPosi , &CameraAngle );
					RestoreRenderBlinkColor();		//Color Recovery

					//Effects attached to Strike Shield Shield
					if ( MotionInfo->State==CHRMOTION_STATE_SKILL && (AttackSkil&0xFF)==SKILL_PLAY_SHIELD_STRIKE && ShieldObjBip )
					{
						//((AttackSkil&0xFF)==SKILL_PLAY_SHIELD_STRIKE || (AttackSkil&0xFF)==SKILL_PLAY_SOUL_SUCKER) &&

						smRender.Color_R = cr;
						smRender.Color_G = cg;
						smRender.Color_B = cb;

						sPos3.x = pat->obj3d[0]->mWorld._41+pX;
						sPos3.z = pat->obj3d[0]->mWorld._42+pZ;
						sPos3.y = pat->obj3d[0]->mWorld._43+pY;
						sinEffect_Shield_Strike(&sPos3);
					}
				}
				else
					Rend_HvLeftHand = FALSE;

				pat->LinkParentObject( 0,0 );
				pat->TmLastFrame = -1;
			}

			//HideSkillWeapon
			//&& AttackSkil != SKILL_PLAY_MECHANIC_BOM 
			if ( HvRightHand.PatTool && !HideWeapon )
			{
				if ( (dwActionItemCode&sinITEM_MASK2)==sinWT1 && ShootingFlag  ) 
				{

				}
				else 
				{
					//if ( MotionInfo->State!=CHRMOTION_STATE_EAT ) {	//Potion Cracked Screen ttaembang
					pat = HvRightHand.PatTool;
					pat->LinkParentObject(  AnimPattern , HvRightHand.ObjBip );
					pat->SetPosi( &Posi , &angle );
					pat->Frame = frame;

					//Matrix copy
					memcpy( &HvRightHand_Matrix , &HvRightHand.ObjBip->mWorld , sizeof(smMATRIX) );

					if ( !HvRightHand.ColorBlink || !HvRightHand.sColors[SMC_A] ) 
					{
						//Flashing Color Settings
						BlinkLevel = SetRenderBlinkColor( &HvRightHand );

						//Flashing Scale
						if ( HvRightHand.BlinkScale && BlinkLevel ) 
						{
							smIdentityMatrix( Mat );
							if ( HvRightHand.BlinkScale<0 ) 
								BlinkScale = -HvRightHand.BlinkScale;
							else
								BlinkScale = (BlinkLevel*HvRightHand.BlinkScale)>>FLOATNS;

							Mat._11 = BlinkScale;
							Mat._22 = BlinkScale;
							Mat._33 = BlinkScale;
							pat->Frame =  -1;
							memcpy( &pat->obj3d[0]->mWorld , &HvRightHand.ObjBip->mWorld , sizeof(smMATRIX) );
							smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
						}

						pat->RenderD3D( &CameraPosi , &CameraAngle );
						RestoreRenderBlinkColor();		//Color Recovery
					}
					else
						Rend_HvRightHand = FALSE;

					pat->LinkParentObject( 0,0 );
					pat->TmLastFrame = -1;
				}
			}
		}
		else 
		{
			if ( dwActionItemCode ) 
			{

				BlinkScale = 0;

				//Mounted on
				if ( HvLeftHand.dwItemCode==dwActionItemCode )
				{
					pat = HvLeftHand.PatTool;
					if ( !HvLeftHand.ColorBlink || !HvLeftHand.sColors[SMC_A] ) 
					{
						//Flashing Color Settings
						BlinkLevel = SetRenderBlinkColor( &HvLeftHand );

						if ( HvLeftHand.BlinkScale && BlinkLevel ) {
							if ( HvLeftHand.BlinkScale<0 ) 
								BlinkScale = -HvLeftHand.BlinkScale;
							else
								BlinkScale = (BlinkLevel*HvLeftHand.BlinkScale)>>FLOATNS;
							memcpy( &pat->obj3d[0]->mWorld , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );
						}
					}
					else
						Rend_HvLeftHand = FALSE;
				}
				if ( HvRightHand.dwItemCode==dwActionItemCode ) 
				{
					pat = HvRightHand.PatTool;
					if ( !HvRightHand.ColorBlink || !HvRightHand.sColors[SMC_A] ) 
					{
						//Flashing Color Settings
						BlinkLevel = SetRenderBlinkColor( &HvRightHand );

						if ( HvRightHand.BlinkScale && BlinkLevel ) 
						{
							if ( HvRightHand.BlinkScale<0 ) 
								BlinkScale = -HvRightHand.BlinkScale;
							else
								BlinkScale = (BlinkLevel*HvRightHand.BlinkScale)>>FLOATNS;

							memcpy( &pat->obj3d[0]->mWorld , &HvRightHand.ObjBip->mWorld , sizeof(smMATRIX) );
						}
					}
					else
						Rend_HvRightHand = FALSE;
				}

				pat->LinkParentObject( AnimPattern , BackObjBip[dwItemSetting-1] );
				pat->SetPosi( &Posi , &angle );
				pat->Frame = frame;

				//Flashing Scale
				if (BlinkScale ) 
				{
					smIdentityMatrix( Mat );
					Mat._11 = BlinkScale;
					Mat._22 = BlinkScale;
					Mat._33 = BlinkScale;
					pat->Frame =  -1;
					smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
				}

				//Matrix copy
				if ( HvLeftHand.dwItemCode==dwActionItemCode )
				{
					memcpy( &HvLeftHand_Matrix , &BackObjBip[dwItemSetting-1]->mWorld , sizeof(smMATRIX) );
					if ( Rend_HvLeftHand ) {
						pat->RenderD3D( &CameraPosi , &CameraAngle );
						RestoreRenderBlinkColor();
					}
				}
				else 
				{
					memcpy( &HvRightHand_Matrix , &BackObjBip[dwItemSetting-1]->mWorld , sizeof(smMATRIX) );
					if ( Rend_HvRightHand ) 
					{
						pat->RenderD3D( &CameraPosi , &CameraAngle );
						RestoreRenderBlinkColor();
					}
				}

				pat->LinkParentObject( 0,0 );
				pat->TmLastFrame = -1;
			}

			if ( HvLeftHand.PatTool &&  dwActionItemCode!=HvLeftHand.dwItemCode ) 
			{
				pat = HvLeftHand.PatTool;
				pat->LinkParentObject(  AnimPattern , HvLeftHand.ObjBip );
				pat->SetPosi( &Posi , &angle );
				pat->Frame = frame;
				//Matrix copy
				memcpy( &HvLeftHand_Matrix , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );

				if ( !HvLeftHand.ColorBlink || !HvLeftHand.sColors[SMC_A] )
				{
					//Flashing Color Settings
					BlinkLevel = SetRenderBlinkColor( &HvLeftHand );

					//Flashing Scale
					if ( HvLeftHand.BlinkScale && BlinkLevel ) 
					{
						smIdentityMatrix( Mat );
						if ( HvLeftHand.BlinkScale<0 ) 
							BlinkScale = -HvLeftHand.BlinkScale;
						else
							BlinkScale = (BlinkLevel*HvLeftHand.BlinkScale)>>FLOATNS;

						Mat._11 = BlinkScale;
						Mat._22 = BlinkScale;
						Mat._33 = BlinkScale;
						pat->Frame =  -1;
						memcpy( &pat->obj3d[0]->mWorld , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );
						smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
					}
					pat->RenderD3D( &CameraPosi , &CameraAngle );
					RestoreRenderBlinkColor();		//Color Recovery
				}
				else
					Rend_HvLeftHand = FALSE;

				pat->LinkParentObject( 0,0 );
				pat->TmLastFrame = -1;
			}

		}

		//Pulling an arrow protests
		if ( ( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_SKILL )
			&& (dwActionItemCode&sinITEM_MASK2)==sinWS1 
			&& !HvRightHand.PatTool && !ShootingFlag && !HideWeapon) 
		{
			pat = PatArrow;
			pat->LinkParentObject(  AnimPattern , HvRightHand.ObjBip );
			pat->SetPosi( &Posi , &angle );
			pat->Frame = frame;
			pat->RenderD3D( &CameraPosi , &CameraAngle );
			pat->LinkParentObject( 0,0 );
			pat->TmLastFrame = -1;
		}
	}
   
   //Revived archer pulling an arrow protests
   //if( MotionInfo->State == CHRMOTION_STATE_ATTACK || MotionInfo->State == CHRMOTION_STATE_SKILL && smCharInfo.State==smCHAR_STATE_ENEMY && 
	  // smCharInfo.dwCharSoundCode == snCHAR_SOUND_REVIVED_ARCHER && !HvRightHand.PatTool && !ShootingFlag && !HideWeapon )
   //{
	  // pat = PatArrow;
	  // pat->LinkParentObject(  AnimPattern , HvRightHand.ObjBip );
	  // pat->SetPosi( &Posi , &angle );
	  // pat->Frame = frame;
	  // pat->RenderD3D( &CameraPosi , &CameraAngle );
	  // pat->LinkParentObject( 0,0 );
	  // pat->TmLastFrame = -1;
   //}

	//Arrows fly
	if ( ShootingFlag ) 
	{
		memcpy( &angle, &ShootingAngle , sizeof( POINT3D ) );
		angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

		if ( (dwActionItemCode&sinITEM_MASK2)==sinWS1 ) 
			pat = PatArrow;
		else
			pat = HvRightHand.PatTool;
			angle.x = (angle.x-ANGLE_90)&ANGCLIP;

		//angle.y = (-angle.y+ANGLE_90)&ANGCLIP;
		//angle.x = (angle.x+ANGLE_90)&ANGCLIP;
		//angle.x = (angle.x+ANGLE_90)&ANGCLIP;


		pat->SetPosi( &ShootingPosi , &angle );
		pat->Frame = 0;
		pat->RenderD3D( &CameraPosi , &CameraAngle );
	}

rendSkip:

	smRender.Color_R = cr;
	smRender.Color_G = cg;
	smRender.Color_B = cb;
	smRender.Color_A = ca;
	if (nl)
	{
		smRender.smRendLight[0].Range=DarkLightRange;
		smRender.MarkLightStateDirty();
	}
	smRender.DistortionMesh = FALSE;

	return TRUE;
}

int smCHAR::DrawShadow(bool drawProjectedShadow)
{
	int a;
	POINT3D	pos;
	POINT3D angle;
	POINT3D CameraPosi , CameraAngle;

	if ( PatSizeLevel<0 || !MotionInfo ) return FALSE;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	// Deferred hand effects use this rotation even when CSM suppresses the blob.
	angle.x = Angle.x;
	angle.y = (-Angle.y+ANGLE_180)&ANGCLIP;
	angle.z = Angle.z;

	if ( drawProjectedShadow && Pattern && PatShadow[PatSizeLevel] && MotionInfo->State!=CHRMOTION_STATE_RESTART &&
		RendSucess && RendPoint.z<12*64*fONE && PlayVanish<=0 ) {

		pos.x = pX;
		pos.y = PHeight+(1*fONE);	//pY;
		pos.z = pZ;



		a = smRender.Color_A;

		if ( MotionInfo->State==CHRMOTION_STATE_DEAD )
			smRender.Color_A = a-(FrameCounter<<1);			//죽을때 그림자 서서히 사라짐

		smRender.Color_A -=160;

		if ( smRender.Color_A>-240 ) 
		{
			renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
			smRender.SetMaterialGroup( smMaterialGroup );
			PatShadow[PatSizeLevel]->SetPosi( &pos, &angle );
			PatShadow[PatSizeLevel]->RenderD3D( &CameraPosi, &CameraAngle );
			renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
		}

		smRender.Color_A = a;

	}

	//테스트
	smPAT3D *pat;
	smMATRIX Mat;
	int BlinkLevel , BlinkScale;



	if ( RendSucess && !HideWeapon ) {
		if (!Rend_HvRightHand) {
			if ( HvRightHand.ColorBlink ) {
				pat = HvRightHand.PatTool;
				pat->SetPosi( &Posi , &angle );
				pat->Frame = -1;
				//점멸색상 설정
				BlinkLevel = SetRenderBlinkColor( &HvRightHand );
				memcpy( &pat->obj3d[0]->mWorld , &HvRightHand_Matrix , sizeof(smMATRIX) );
				//스케일 점멸
				if ( HvRightHand.BlinkScale && BlinkLevel ) {
					smIdentityMatrix( Mat );

					if ( HvRightHand.BlinkScale<0 ) 
						BlinkScale = -HvRightHand.BlinkScale;
					else
						BlinkScale = (BlinkLevel*HvRightHand.BlinkScale)>>FLOATNS;

					Mat._11 = BlinkScale;
					Mat._22 = BlinkScale;
					Mat._33 = BlinkScale;
					smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
				}

				pat->RenderD3D( &CameraPosi , &CameraAngle );
				RestoreRenderBlinkColor();		//색상복구
			}
		}
		if (!Rend_HvLeftHand) {
			if ( HvLeftHand.ColorBlink ) {
				pat = HvLeftHand.PatTool;
				pat->SetPosi( &Posi , &angle );
				pat->Frame = -1;
				//점멸색상 설정
				BlinkLevel = SetRenderBlinkColor( &HvLeftHand );
				memcpy( &pat->obj3d[0]->mWorld , &HvLeftHand_Matrix , sizeof(smMATRIX) );
				//스케일 점멸
				if ( HvLeftHand.BlinkScale && BlinkLevel ) {
					smIdentityMatrix( Mat );

					if ( HvLeftHand.BlinkScale<0 ) 
						BlinkScale = -HvLeftHand.BlinkScale;
					else
						BlinkScale = (BlinkLevel*HvLeftHand.BlinkScale)>>FLOATNS;

					Mat._11 = BlinkScale;
					Mat._22 = BlinkScale;
					Mat._33 = BlinkScale;
					smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
				}
				pat->RenderD3D( &CameraPosi , &CameraAngle );
				RestoreRenderBlinkColor();		//색상복구
			}
		}
/*
				BlinkLevel = SetRenderBlinkColor( &HvLeftHand );

				//스케일 점멸
				if ( HvLeftHand.BlinkScale && BlinkLevel ) {
					smIdentityMatrix( Mat );
					BlinkScale = (BlinkLevel*HvLeftHand.BlinkScale)>>FLOATNS;
					Mat._11 = fONE+BlinkScale;
					Mat._22 = fONE+BlinkScale;
					Mat._33 = fONE+BlinkScale;
					pat->Frame =  -1;
					memcpy( &pat->obj3d[0]->mWorld , &HvLeftHand.ObjBip->mWorld , sizeof(smMATRIX) );
					smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
				}

*/

	}

	int r,g,b,c,d;
	int cnt;

//#define	SKILL_APPMASK_EXTREME_SHIELD		0x0001
//	DWORD			dwDispAppSkill;			//스킬 적용표시

//	for(cnt=0;cnt<10;cnt++) {
//		if ( ContinueSkill[cnt].Flag && ContinueSkill[cnt].CODE==SKILL_EXTREME_SHIELD ) {

	pat = 0;

	if ( (dwDispAppSkill&SKILL_APPMASK_EXTREME_SHIELD) && 
		( MotionInfo->State!=CHRMOTION_STATE_SKILL || (AttackSkil&0xFF)!=SKILL_PLAY_EXTREME_SHIELD ) ) {
			pat = PatEffectShield;
		}
/*
	if ( (dwDispAppSkill&SKILL_APPMASK_SPARK_SHIELD) && 
		( MotionInfo->State!=CHRMOTION_STATE_SKILL || (AttackSkil&0xFF)!=SKILL_PLAY_SPARK_SHIELD ) ) {
			pat = PatSparkShield;
		}
*/
	if ( pat ) {
			//익스트림 쉴드 표시
			if ( RendSucess && HvLeftHand.PatTool && 
				(HvLeftHand.dwItemCode&sinITEM_MASK2)==sinDS1 ) {

				memcpy( &angle, &Angle , sizeof( POINT3D ) );
				angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

				Posi.x = pX;
				Posi.y = pY;
				Posi.z = pZ;
				a = smRender.Color_A;
				r = smRender.Color_R;
				g = smRender.Color_G;
				b = smRender.Color_B;
				smRender.Color_B = +128;

				//PatSparkShield
				//pat = PatEffectShield;//HvLeftHand.PatTool;;//PatEffectShield;

				pat->SetPosi( &Posi , &angle );

				d = dwPlayTime>>4;
				c = d&0x3F;
				if ( (d&0x40) ) {
					c = 0x40-c;
				}

				c += (int)(fONE*0.9f)+c;

				smIdentityMatrix( Mat );
				if ( PatEffectShield==pat ) {
					Mat._11 = c;
					Mat._22 = c;
					Mat._33 = c;
				}

				for( cnt=0;cnt<pat->nObj3d;cnt++) {
					memcpy( &pat->obj3d[cnt]->mWorld , &HvLeftHand_Matrix , sizeof(smMATRIX) );
					smMatrixMult( pat->obj3d[cnt]->mWorld , Mat , pat->obj3d[cnt]->mWorld );
				}

				smRender.Color_R = 0;
				smRender.Color_G = 0;
				smRender.Color_B = 0;
				smRender.Color_A = 0;

				pat->Frame = -1;
				pat->RenderD3D( &CameraPosi , &CameraAngle );

				smRender.Color_A = a;
				smRender.Color_R = r;
				smRender.Color_G = g;
				smRender.Color_B = b;
/*
				HvLeftHand.sColors[SMC_R] = 0;
				HvLeftHand.sColors[SMC_G] = 0;
				HvLeftHand.sColors[SMC_B] = 0;
				HvLeftHand.sColors[SMC_A] = -160;
*/
			}
	}


	int s,sz,maxSize;

	//익스팬션 스킬
	if ( (AttackSkil&0xFF)==SKILL_PLAY_EXPANSION && RendSucess && HvRightHand.PatTool && MotionInfo->State==CHRMOTION_STATE_ATTACK ) {

		sz = Expansion_Size[(AttackSkil>>8)-1];

		memcpy( &angle, &Angle , sizeof( POINT3D ) );
		angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

		Posi.x = pX;
		Posi.y = pY;
		Posi.z = pZ;
		a = smRender.Color_A;
		r = smRender.Color_R;
		smRender.Color_A = -96-(FrameCounter<<1);
		smRender.Color_R = +128;
		if ( smRender.Color_A<-192 ) smRender.Color_A=-192;

		pat = HvRightHand.PatTool;
		pat->SetPosi( &Posi , &angle );
		pat->Frame = -1;

		smIdentityMatrix( Mat );
		//Mat._11 = (int)(fONE*1.05f);
		//Mat._22 = (int)(fONE*1.05f);
		//Mat._33 = (int)(fONE*1.05f);
		s = FrameCounter<<3;
		maxSize = (sz*fONE)/100;
		if ( s>maxSize ) s=maxSize;
		s += (fONE/4);

		Mat._11 = fONE+s;
		Mat._22 = fONE+s;
		Mat._33 = fONE+s;

		memcpy( &pat->obj3d[0]->mWorld , &HvRightHand_Matrix , sizeof(smMATRIX) );
		smMatrixMult( pat->obj3d[0]->mWorld , Mat , pat->obj3d[0]->mWorld );
		pat->RenderD3D( &CameraPosi , &CameraAngle );

		smRender.Color_A = a;
		smRender.Color_R = r;
	}

	//블레스 캐슬 왕관
	if ( Clan_CastleMasterFlag && smCharInfo.ClassClan && PatCrown && RendSucess && RendPoint.z<12*64*fONE && PlayVanish<=0 ) {

		GetMoveLocation( 0 , 0, 0*fONE , 0, Angle.y , 0 );

		pos.x = pX+GeoResult_X;
		pos.y = pY+PatHeight+10*fONE;	//pY;
		pos.z = pZ+GeoResult_Z;

		cnt = (dwPlayTime>>2)&0xFF;
		if ( (cnt&0x80) ) {
			pos.y+= (cnt&0x7F);
		}
		else {
			pos.y+= 0x80-(cnt&0x7F);
		}

		angle.x = 0;
		angle.y = (dwPlayTime>>2)&ANGCLIP;
		angle.z = 0;

		//a = smRender.Color_A;
		//smRender.Color_A -=160;

		renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
		smRender.SetMaterialGroup( smMaterialGroup );
		PatCrown->SetPosi( &pos, &angle );
		PatCrown->RenderD3D( &CameraPosi, &CameraAngle );
		renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);

		//smRender.Color_A = a;
	}

	return TRUE;

}

int GetProjPosi( int &x3d , int &y3d, int &z3d , POINT3D *CameraPosi , POINT3D *CameraAngle )
{

	int x2d,y2d;
	smMATRIX	trans,rX,rY,rZ,rm;
//	smPOINT3D	*pV;
	int sx,sy,sz;
	int cx,cy,cz;

	cx = x3d - CameraPosi->x;
	cy = y3d - CameraPosi->y;
	cz = z3d - CameraPosi->z;

	smIdentityMatrix( rX );
	smIdentityMatrix( rY );
	smIdentityMatrix( rZ );
	smIdentityMatrix( trans );
	smZeroMatrix( rm );

	smRotateXMatrix( rX , (-CameraAngle->x)&ANGCLIP );
	smRotateYMatrix( rY , (-CameraAngle->y)&ANGCLIP );
	smRotateZMatrix( rZ , (-CameraAngle->z)&ANGCLIP );
	smTranslateMatrix( trans , cx,cy,cz  );

	smMatrixMult( rm , trans, rY );
	smMatrixMult( rm , rm, rX );
	smMatrixMult( rm , rm, rZ );


		sx = x3d * rm._11 +
			 y3d * rm._21 +
			 z3d * rm._31;


		sy = x3d * rm._12 +
			 y3d * rm._22 +
			 z3d * rm._32 ;

		sz = x3d * rm._13 +
			 y3d * rm._23 +
			 z3d * rm._33 ;

		x3d = (sx>>FLOATNS)+ rm._41 ;
		y3d = (sy>>FLOATNS)+ rm._42 ;
		z3d = (sz>>FLOATNS)+ rm._43 ;


    if (z3d > 0)
    {
		x3d = MidX + ((x3d * viewdistZ) / z3d);
		y3d = MidY - ((y3d * viewdistZ) / z3d);
		z3d >>=FLOATNS;
		return TRUE;

    }
    else
    {
		x2d = CLIP_OUT;
		y2d = CLIP_OUT;
		return FALSE;
    }

}

