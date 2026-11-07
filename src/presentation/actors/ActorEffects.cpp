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
#include "presentation/actors/ActorRenderSupport.h"
#include "render/scene/RenderMath.h"

static int MatMBlur;							//메트리얼 번호

static smTEXLINK smTexLinkMotionBlur[128];		//텍스쳐 좌표
static smVERTEX MbVertex[64];
static smFACE MbFace[64];

static smTEXLINK smTexLinkMotionBlur2[64];		//텍스쳐 좌표
static smVERTEX MbVertex2[32];
static smFACE MbFace2[32];


int	smCHAR::SetSmoking( int level )
{

	GetMoveLocation( 4*fONE , 0, 0 , 0, Angle.y , 0 );
	StartEffect( pX+GeoResult_X,pY+8*fONE,pZ+GeoResult_Z ,20,20, EFFECT_DUST1 );

	GetMoveLocation( -4*fONE , 0, 0 , 0, Angle.y , 0 );
	StartEffect( pX+GeoResult_X,pY+8*fONE,pZ+GeoResult_Z ,20,20, EFFECT_DUST1 );

	return TRUE;


}

int smCHAR::StartHandEffect(int Mode)
{
	POINT3D angle;
	POINT3D posi;
	smLib3d::Matrix sampledWorld;
	int x, y, z;

	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_FIGON || smCharInfo.dwCharSoundCode == snCHAR_SOUND_INFERNO) {
		const int handFlame = smCharInfo.dwCharSoundCode == snCHAR_SOUND_INFERNO ? MONSTER_INFERNO_POWER1 : MONSTER_PIGON_POWER1;

		memcpy(&angle, &Angle, sizeof(POINT3D));
		angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

		{
			if (!this->GetNodeTransform(HvLeftHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
		}

		x = int(sampledWorld(0, 3) * fONE);
		z = int(sampledWorld(2, 3) * fONE);
		y = int(sampledWorld(1, 3) * fONE);
		StartEffectMonster(x, y, z, handFlame);


		{
			if (!this->GetNodeTransform(HvRightHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
		}

		x = int(sampledWorld(0, 3) * fONE);
		z = int(sampledWorld(2, 3) * fONE);
		y = int(sampledWorld(1, 3) * fONE);
		StartEffectMonster(x, y, z, handFlame);

		//파이곤 손에 불 붙이기
		//StartEffectMonster( 
		//HvLeftHand.Socket = AnimPat->GetObjectFromName( "Bip01 L Hand" );
		//HvRightHand.Socket = AnimPat->GetObjectFromName( "Bip01 R Hand" );
	}
	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_SEN) {
		if (MotionInfo->State != CHRMOTION_STATE_DEAD) {
			memcpy(&angle, &Angle, sizeof(POINT3D));
			angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

			{
				if (!this->GetNodeTransform(HvLeftHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
			}

			x = int(sampledWorld(0, 3) * fONE);
			z = int(sampledWorld(2, 3) * fONE);
			y = int(sampledWorld(1, 3) * fONE);

			posi.x = x;
			posi.y = y;
			posi.z = z;
			sinEffect_Sen(&posi);
			//임시로 없앴음
			//StartEffectMonster( x,y,z, MONSTER_PIGON_POWER1 );
		}
	}

	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_MUTANTTREE) {
		if (MotionInfo->State != CHRMOTION_STATE_DEAD) {
			memcpy(&angle, &Angle, sizeof(POINT3D));
			angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

			{
				if (!this->GetNodeTransform(HvLeftHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
			}

			x = int(sampledWorld(0, 3) * fONE);
			z = int(sampledWorld(2, 3) * fONE);
			y = int(sampledWorld(1, 3) * fONE);

			posi.x = x;
			posi.y = y + 5 * fONE;
			posi.z = z;
			sinEffect_MutentTree_Smoke(&posi);
		}
	}

	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_RATOO) {
		if (MotionInfo->State != CHRMOTION_STATE_DEAD) {
			sinEffect_Ratoo_Aura2(this);
		}
	}
	/*
	if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_SHADOW ) {

	memcpy( &angle, &Angle , sizeof( POINT3D ) );
	angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

	{
		if (!this->GetNodeTransform(HvLeftHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
	}

	x = int(sampledWorld(0, 3) * fONE);
	z = int(sampledWorld(2, 3) * fONE);
	y = int(sampledWorld(1, 3) * fONE);

	posi.x = x;
	posi.y = y+5*fONE;
	posi.z = z;
	sinEffect_MutentTree_Smoke( &posi );

	//StartEffectMonster( x,y,z, MONSTER_PIGON_POWER2 );


	{
		if (!this->GetNodeTransform(HvRightHand.Socket, frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
	}

	x = int(sampledWorld(0, 3) * fONE);
	z = int(sampledWorld(2, 3) * fONE);
	y = int(sampledWorld(1, 3) * fONE);

	posi.x = x;
	posi.y = y+5*fONE;
	posi.z = z;
	sinEffect_MutentTree_Smoke( &posi );

	//StartEffectMonster( x,y,z, MONSTER_PIGON_POWER2 );

	}
	*/

	return TRUE;

}

void smCHAR::SetIceFoot( int TypeNum, DWORD dwPlayTime, int x, int z )
{
	if( smGameStage[OnStageField] == NULL )
		return;
	int loop = 0;
	for( loop=0; loop < ICE_FOOT_COUNT_MAX; loop++ )
	{
		if( m_IceFootInfo[loop].Life == 0 )
			break;
	}

	if( loop >= ICE_FOOT_COUNT_MAX )
		return;

	POINT3D FootPos;
	FootPos.x = pX + x;
	//FootPos.y = PHeight;
	FootPos.y = pY + (10*fONE);
	FootPos.z = pZ + z;

	POINT3D FaceAngle;
	if( smGameStage[OnStageField]->CheckFaceIceFoot( &FootPos, &FaceAngle, 32*fONE ) == 0 )
		return;

	m_IceFootInfo[loop].Life       = 1;
	m_IceFootInfo[loop].dwPlayTime = dwPlayTime;
	m_IceFootInfo[loop].TypeNum    = TypeNum;
	m_IceFootInfo[loop].FootPos.x  = FootPos.x;
	m_IceFootInfo[loop].FootPos.y  = FootPos.y;
	m_IceFootInfo[loop].FootPos.z  = FootPos.z;
	m_IceFootInfo[loop].FootAngle.x = -(FaceAngle.x-ANGLE_180) & ANGCLIP;
	m_IceFootInfo[loop].FootAngle.y = (-Angle.y) & ANGCLIP;	
	m_IceFootInfo[loop].FootAngle.z = (FaceAngle.z-ANGLE_180) & ANGCLIP;
}

int smCHAR::DrawIceFoot(void)
{
	if( MotionInfo == NULL || !BodyModel || MotionInfo->State == CHRMOTION_STATE_RESTART || RendSucess == 0 )
		return FALSE;

	POINT3D CameraPosi, CameraAngle;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	int b_r, b_g, b_b, b_a;
	b_r = Priston::Render::projectedGeometry.Color_R;
	b_g = Priston::Render::projectedGeometry.Color_G;
	b_b = Priston::Render::projectedGeometry.Color_B;
	b_a = Priston::Render::projectedGeometry.Color_A;

	Priston::Render::projectedGeometry.Color_R  = 0;
	Priston::Render::projectedGeometry.Color_G  = 0;
	Priston::Render::projectedGeometry.Color_B  = 0;
	Priston::Render::projectedGeometry.Color_A  = 0;

	Priston::Render::projectedGeometry.m_dwRenderType = smRENDER_TYPE_ICE;

	Priston::Render::projectedGeometry.SetMaterialGroup( ::smMaterialGroup );
	renderDevice.SetDepthWriteEnabled(FALSE);
	for( int loop=0; loop < ICE_FOOT_COUNT_MAX; loop++ )
	{
		if( m_IceFootInfo[loop].Life )
		{
			float Alpha = float(dwPlayTime - m_IceFootInfo[loop].dwPlayTime) * ICE_FOOT_ALPHA_STEP;
			if( Alpha >= 200 )
				m_IceFootInfo[loop].Life = 0;
			else
			{
				Priston::Render::projectedGeometry.Color_A = -int(Alpha);
				const auto &foot = m_IceFootInfo[loop];
				if (const auto &mesh = PatIceFoot[foot.TypeNum])
					renderDevice.DrawMesh(*mesh, Priston::Render::BuildModelTransform(foot.FootPos, foot.FootAngle),
						foot.FootPos, CameraPosi, CameraAngle);
			}
		}
	}
	renderDevice.SetDepthWriteEnabled(TRUE);

	Priston::Render::projectedGeometry.Color_R = b_r;
	Priston::Render::projectedGeometry.Color_G = b_g;
	Priston::Render::projectedGeometry.Color_B = b_b;
	Priston::Render::projectedGeometry.Color_A = b_a;

	Priston::Render::projectedGeometry.m_dwRenderType = 0;
	return TRUE;
}

int smCHAR::DrawMotionBlur()
{

	if ( HideWeapon || !DisplayFlag || !RendSucess || !smMotionInfo ) return FALSE;

	if ( RendPoint.z<24*64*fONE ) {
		//손에 효과 주기 ( 파이곤 용 )
		StartHandEffect( 0 );
	}

	if ( ( smCharInfo.State!=smCHAR_STATE_USER && PkMode_CharState!=smCHAR_STATE_USER ) || RendPoint.z>10*64*fONE ) return FALSE;

	if ( ShootingMode || (smMotionInfo->MotionInfo[action].State!=CHRMOTION_STATE_ATTACK && smMotionInfo->MotionInfo[action].State!=CHRMOTION_STATE_SKILL ) )
		return FALSE;

	if ( HvLeftHand.Model )
		DrawMotionBlurTool( &HvLeftHand );

	if ( HvRightHand.Model )
		DrawMotionBlurTool( &HvRightHand );

	return TRUE;
}

int smCHAR::DrawMotionBlurTool( smCHARTOOL *ChrTool )
{
	DWORD ClipStates;
	smVERTEX *vp1,*vp2;
	smVERTEX *vp3,*vp4;

	int cnt,vcnt;
	int	sin,cos;
	DWORD pframe;
	smLib3d::Matrix sampledWorld;
    smLib3d::Vec3 attachmentPoint;
	POINT3D angle;
	POINT3D pTop , pBot;
	int szLevel;
	int mLevel;
	int mFrames;
	int mLevel2;
	smVERTEX	*lpVertex;
	smFACE		*lpFace;

	int r,g,b;


	if ( !DisplayFlag || !dwActionItemCode || (dwActionItemCode&sinITEM_MASK2)==sinDS1 ) return FALSE;//|| ChrTool->SizeMax<fONE*8 ) return FALSE;


	if ( ActionPattern==0 ) {
		//주인공은 32단계
		mLevel = 32;
		mFrames = 40;
		mLevel2 = mLevel<<1;
		lpVertex = MbVertex;
		lpFace = MbFace;
	}
	else {
		//다른 캐릭은 16단계
		mLevel = 16;
		mFrames = 80;
		mLevel2 = mLevel<<1;
		lpVertex = MbVertex2;
		lpFace = MbFace2;
	}

	pTop.x = 0;
	pTop.y = 0;
	pTop.z = 0;
	//pTop.z = ChrTool->SizeMin;

	pBot.x = 0;
	pBot.y = 0;
	pBot.z = ChrTool->SizeMax;	//fONE*20;

	szLevel = pBot.z/(mLevel<<1);

	if ( dwActionItemTwoHand ) {
		cnt = (-ANGLE_45/5)&ANGCLIP;
		//양손무기는 5도 기울어짐
		/*
		pTop.y = (pTop.z*(GetSin[ ANGLE_45/9 ]>>8))>>8;
		pBot.y = (pBot.z*(GetSin[ ANGLE_45/9 ]>>8))>>8;
		*/
		sin = GetSin[cnt]>>8;
		cos = GetCos[cnt]>>8;

		pTop.y = -( pTop.z*sin )>>8;
		pTop.z = ( pTop.z*cos )>>8;

		pBot.y = -( pBot.z*sin )>>8;
		pBot.z = ( pBot.z*cos )>>8;
	}

	memcpy( &angle, &Angle , sizeof( POINT3D ) );
	angle.y = (-angle.y+ANGLE_180)&ANGCLIP;

	if ( ActionGameMode ) {
		if ( angle.y>ANGLE_180 )
			angle.y = ANGLE_270;
		else
			angle.y = ANGLE_90;
	}


	if ( ChrTool->Model && ChrTool->Socket != smLib3d::NoIndex ) {
		for( cnt=0;cnt<mLevel;cnt++) {
			pframe = frame-(cnt*mFrames);
			if ( pframe<MotionInfo->StartFrame ) pframe = MotionInfo->StartFrame;

			{
				if (!GetNodeTransform(ChrTool->Socket, pframe, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE;
			}

			vcnt = cnt<<1;

			attachmentPoint = smLib3d::TransformPoint(sampledWorld, {pTop.x / double(fONE), pTop.z / double(fONE), pTop.y / double(fONE)});

			lpVertex[vcnt].x = int(attachmentPoint.x * fONE);
			lpVertex[vcnt].z = int(attachmentPoint.z * fONE);
			lpVertex[vcnt].y = int(attachmentPoint.y * fONE);

			vcnt++;

			attachmentPoint = smLib3d::TransformPoint(sampledWorld, {pBot.x / double(fONE), pBot.z / double(fONE), pBot.y / double(fONE)});

			lpVertex[vcnt].x = int(attachmentPoint.x * fONE);
			lpVertex[vcnt].z = int(attachmentPoint.z * fONE);
			lpVertex[vcnt].y = int(attachmentPoint.y * fONE);

			pTop.z += szLevel;
			pBot.z -= szLevel;
		}
	}

	//클리핑 모드값
	ClipStates = ( SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM );

	Priston::Render::projectedGeometry.Init();
    Priston::Render::projectedGeometry.SetCameraPosi( smCHAR_CameraX,smCHAR_CameraY,smCHAR_CameraZ,
		smCHAR_CameraAngX,smCHAR_CameraAngY,smCHAR_CameraAngZ );


	for (cnt = 0; cnt<mLevel2; cnt++) 
		Priston::Render::projectedGeometry.AddObjectVertex( &lpVertex[cnt] );

	for (cnt = 0; cnt<(mLevel2-2); cnt+=2) {
		vp1 = &lpVertex[cnt];
		vp2 = &lpVertex[cnt+1];
		vp3 = &lpVertex[cnt+2];
		vp4 = &lpVertex[cnt+3];

		if ( vp1->x!=vp3->x || vp1->y!=vp3->y || vp1->z!=vp3->z ||
			 vp2->x!=vp4->x || vp2->y!=vp4->y || vp2->z!=vp4->z ) {
			Priston::Render::projectedGeometry.AddObjectFace( &lpFace[cnt] );
			Priston::Render::projectedGeometry.AddObjectFace( &lpFace[cnt+1] );
		}
	}
/*
				lpCurPlayer->HvRightHand.ColorBlink = 9;
				lpCurPlayer->HvRightHand.sColors[0] = 220;
				lpCurPlayer->HvRightHand.sColors[1] = 80;
				lpCurPlayer->HvRightHand.sColors[2] = 0;
				lpCurPlayer->HvRightHand.sColors[3] = 0;
*/

//		int r,g,b;

	r = Priston::Render::projectedGeometry.Color_R;
	g = Priston::Render::projectedGeometry.Color_G;
	b = Priston::Render::projectedGeometry.Color_B;

	//스킬 색상 적용 ( 우선 )
	if ( AttackSkil ) {
		cnt = SetSkillMotionBlurColor( AttackSkil );
	}

	//무기 색상 적용
	if ( !cnt && ChrTool->ColorBlink ) {
		Priston::Render::projectedGeometry.Color_R += ChrTool->sColors[SMC_R]>>1;
		Priston::Render::projectedGeometry.Color_G += ChrTool->sColors[SMC_G]>>1;
		Priston::Render::projectedGeometry.Color_B += ChrTool->sColors[SMC_B]>>1;
	}


	if ( Priston::Render::projectedGeometry.nRendFace ) {
		Priston::Render::projectedGeometry.SetClipStates( ClipStates );				// 클리핑 선택
		Priston::Render::projectedGeometry.ClipRendFace();							// 전체 렌더링 페이스를 클리핑
        Priston::Render::projectedGeometry.GeomVertex2D( FALSE );				// 버텍스를 2D좌표로 변환
		Priston::Render::projectedGeometry.RenderD3D();
	}

	Priston::Render::projectedGeometry.Color_R = r;
	Priston::Render::projectedGeometry.Color_G = g;
	Priston::Render::projectedGeometry.Color_B = b;

	return TRUE;
}

int InitMotionBlur()
{
	int cnt;
	int TlCnt;
	float fVCnt,fVCnt2;
	float fBlurLevel;
	int MbCnt,MvCnt;
	

	MatMBlur =  CreateTextureMaterial( "image\\MotionMask.bmp" ,NULL , TRUE , FALSE ,FALSE  , SMMAT_BLEND_ADDCOLOR );//ALPHA );

	///////////////////////// 32단계 /////////////////////////

	fBlurLevel = 1.0f/32;
	TlCnt = 0;
	fVCnt = 0;
	fVCnt2 = 0+ fBlurLevel;

	for( cnt=0; cnt<32; cnt++ ) {

		smTexLinkMotionBlur[TlCnt].NextTex  = 0;
		smTexLinkMotionBlur[TlCnt].hTexture = 0;
		smTexLinkMotionBlur[TlCnt].v[0] = fVCnt;
		smTexLinkMotionBlur[TlCnt].v[1] = fVCnt;
		smTexLinkMotionBlur[TlCnt].v[2] = fVCnt2;
		smTexLinkMotionBlur[TlCnt].u[0] = 0;
		smTexLinkMotionBlur[TlCnt].u[1] = 1;
		smTexLinkMotionBlur[TlCnt].u[2] = 0;

		TlCnt++;

		smTexLinkMotionBlur[TlCnt].NextTex  = 0;
		smTexLinkMotionBlur[TlCnt].hTexture = 0;
		smTexLinkMotionBlur[TlCnt].v[0] = fVCnt2;
		smTexLinkMotionBlur[TlCnt].v[1] = fVCnt;
		smTexLinkMotionBlur[TlCnt].v[2] = fVCnt2;
		smTexLinkMotionBlur[TlCnt].u[0] = 0;
		smTexLinkMotionBlur[TlCnt].u[1] = 1;
		smTexLinkMotionBlur[TlCnt].u[2] = 1;

		TlCnt++;

		fVCnt = fVCnt2;
		fVCnt2 += fBlurLevel;

	}

	MbCnt = 0;
	MvCnt = 0;

	ZeroMemory( MbVertex , sizeof( smVERTEX ) * 64 );

	for( cnt=0; cnt<32; cnt++) {

		MbFace[ MbCnt ].lpTexLink = &smTexLinkMotionBlur[MbCnt];
		MbFace[ MbCnt ].v[0] = MvCnt;
		MbFace[ MbCnt ].v[1] = MvCnt+1;
		MbFace[ MbCnt ].v[2] = MvCnt+2;
		MbFace[ MbCnt ].v[3] = MatMBlur;
		MbCnt++;

		MbFace[ MbCnt ].lpTexLink = &smTexLinkMotionBlur[MbCnt];
		MbFace[ MbCnt ].v[0] = MvCnt+2;
		MbFace[ MbCnt ].v[1] = MvCnt+1;
		MbFace[ MbCnt ].v[2] = MvCnt+3;
		MbFace[ MbCnt ].v[3] = MatMBlur;
		MbCnt++;
		MvCnt+=2;

	}


	///////////////////////// 16단계 /////////////////////////


	fBlurLevel = 1.0f/16;
	TlCnt = 0;
	fVCnt = 0;
	fVCnt2 = 0+ fBlurLevel;

	for( cnt=0; cnt<16; cnt++ ) {

		smTexLinkMotionBlur2[TlCnt].NextTex  = 0;
		smTexLinkMotionBlur2[TlCnt].hTexture = 0;
		smTexLinkMotionBlur2[TlCnt].v[0] = fVCnt;
		smTexLinkMotionBlur2[TlCnt].v[1] = fVCnt;
		smTexLinkMotionBlur2[TlCnt].v[2] = fVCnt2;
		smTexLinkMotionBlur2[TlCnt].u[0] = 0;
		smTexLinkMotionBlur2[TlCnt].u[1] = 1;
		smTexLinkMotionBlur2[TlCnt].u[2] = 0;

		TlCnt++;

		smTexLinkMotionBlur2[TlCnt].NextTex  = 0;
		smTexLinkMotionBlur2[TlCnt].hTexture = 0;
		smTexLinkMotionBlur2[TlCnt].v[0] = fVCnt2;
		smTexLinkMotionBlur2[TlCnt].v[1] = fVCnt;
		smTexLinkMotionBlur2[TlCnt].v[2] = fVCnt2;
		smTexLinkMotionBlur2[TlCnt].u[0] = 0;
		smTexLinkMotionBlur2[TlCnt].u[1] = 1;
		smTexLinkMotionBlur2[TlCnt].u[2] = 1;

		TlCnt++;

		fVCnt = fVCnt2;
		fVCnt2 += fBlurLevel;

	}

	MbCnt = 0;
	MvCnt = 0;

	ZeroMemory( MbVertex , sizeof( smVERTEX ) * 32 );

	for( cnt=0; cnt<16; cnt++) {

		MbFace2[ MbCnt ].lpTexLink = &smTexLinkMotionBlur2[MbCnt];
		MbFace2[ MbCnt ].v[0] = MvCnt;
		MbFace2[ MbCnt ].v[1] = MvCnt+1;
		MbFace2[ MbCnt ].v[2] = MvCnt+2;
		MbFace2[ MbCnt ].v[3] = MatMBlur;
		MbCnt++;

		MbFace2[ MbCnt ].lpTexLink = &smTexLinkMotionBlur2[MbCnt];
		MbFace2[ MbCnt ].v[0] = MvCnt+2;
		MbFace2[ MbCnt ].v[1] = MvCnt+1;
		MbFace2[ MbCnt ].v[2] = MvCnt+3;
		MbFace2[ MbCnt ].v[3] = MatMBlur;
		MbCnt++;
		MvCnt+=2;

	}

	return TRUE;
}

