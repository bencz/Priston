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
	smMATRIX *mWorld;
	int x, y, z;

	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_FIGON) {

		memcpy(&angle, &Angle, sizeof(POINT3D));
		angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

		AnimObjectTree(HvLeftHand.ObjBip, frame, angle.x, angle.y, angle.z);
		mWorld = &HvLeftHand.ObjBip->mWorld;
		x = pX + mWorld->_41;
		z = pZ + mWorld->_42;
		y = pY + mWorld->_43;
		StartEffectMonster(x, y, z, MONSTER_PIGON_POWER1);


		AnimObjectTree(HvRightHand.ObjBip, frame, angle.x, angle.y, angle.z);
		mWorld = &HvRightHand.ObjBip->mWorld;
		x = pX + mWorld->_41;
		z = pZ + mWorld->_42;
		y = pY + mWorld->_43;
		StartEffectMonster(x, y, z, MONSTER_PIGON_POWER1);

		//파이곤 손에 불 붙이기
		//StartEffectMonster( 
		//HvLeftHand.ObjBip = AnimPat->GetObjectFromName( "Bip01 L Hand" );
		//HvRightHand.ObjBip = AnimPat->GetObjectFromName( "Bip01 R Hand" );
	}
	if (smCharInfo.dwCharSoundCode == snCHAR_SOUND_SEN) {
		if (MotionInfo->State != CHRMOTION_STATE_DEAD) {
			memcpy(&angle, &Angle, sizeof(POINT3D));
			angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

			AnimObjectTree(HvLeftHand.ObjBip, frame, angle.x, angle.y, angle.z);
			mWorld = &HvLeftHand.ObjBip->mWorld;
			x = pX + mWorld->_41;
			z = pZ + mWorld->_42;
			y = pY + mWorld->_43;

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

			AnimObjectTree(HvLeftHand.ObjBip, frame, angle.x, angle.y, angle.z);
			mWorld = &HvLeftHand.ObjBip->mWorld;
			x = pX + mWorld->_41;
			z = pZ + mWorld->_42;
			y = pY + mWorld->_43;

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

	AnimObjectTree( HvLeftHand.ObjBip , frame , angle.x , angle.y , angle.z );
	mWorld = &HvLeftHand.ObjBip->mWorld;
	x = pX + mWorld->_41;
	z = pZ + mWorld->_42;
	y = pY + mWorld->_43;

	posi.x = x;
	posi.y = y+5*fONE;
	posi.z = z;
	sinEffect_MutentTree_Smoke( &posi );

	//StartEffectMonster( x,y,z, MONSTER_PIGON_POWER2 );


	AnimObjectTree( HvRightHand.ObjBip , frame , angle.x , angle.y , angle.z );
	mWorld = &HvRightHand.ObjBip->mWorld;
	x = pX + mWorld->_41;
	z = pZ + mWorld->_42;
	y = pY + mWorld->_43;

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
	if( MotionInfo == NULL || Pattern == NULL || MotionInfo->State == CHRMOTION_STATE_RESTART || RendSucess == 0 )
		return FALSE;

	POINT3D CameraPosi, CameraAngle;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	int b_r, b_g, b_b, b_a;
	b_r = smRender.Color_R;
	b_g = smRender.Color_G;
	b_b = smRender.Color_B;
	b_a = smRender.Color_A;

	smRender.Color_R  = 0;
	smRender.Color_G  = 0;
	smRender.Color_B  = 0;
	smRender.Color_A  = 0;

	smRender.m_dwRenderType = smRENDER_TYPE_ICE;

	smRender.SetMaterialGroup( ::smMaterialGroup );
	renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
	for( int loop=0; loop < ICE_FOOT_COUNT_MAX; loop++ )
	{
		if( m_IceFootInfo[loop].Life )
		{
			float Alpha = float(dwPlayTime - m_IceFootInfo[loop].dwPlayTime) * ICE_FOOT_ALPHA_STEP;
			if( Alpha >= 200 )
				m_IceFootInfo[loop].Life = 0;
			else
			{
				smRender.Color_A = -int(Alpha);
				PatIceFoot[ m_IceFootInfo[loop].TypeNum ]->SetPosi( &m_IceFootInfo[loop].FootPos, &m_IceFootInfo[loop].FootAngle );
				PatIceFoot[ m_IceFootInfo[loop].TypeNum ]->RenderD3D( &CameraPosi, &CameraAngle );
			}
		}
	}
	renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);

	smRender.Color_R = b_r;
	smRender.Color_G = b_g;
	smRender.Color_B = b_b;
	smRender.Color_A = b_a;

	smRender.m_dwRenderType = 0;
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

	if ( HvLeftHand.PatTool ) 
		DrawMotionBlurTool( &HvLeftHand );

	if ( HvRightHand.PatTool ) 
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
	int rx,ry,rz;
	smMATRIX *mWorld;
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


	mWorld = &ChrTool->ObjBip->mWorld;

	if ( ChrTool->PatTool && ChrTool->ObjBip ) {
		for( cnt=0;cnt<mLevel;cnt++) {
			pframe = frame-(cnt*mFrames);
			if ( pframe<MotionInfo->StartFrame ) pframe = MotionInfo->StartFrame;

			AnimObjectTree( ChrTool->ObjBip , pframe , angle.x , angle.y , angle.z );

			vcnt = cnt<<1;

			rx = pTop.x * mWorld->_11 +
				 pTop.y * mWorld->_21 +
				 pTop.z * mWorld->_31 ;

			ry = pTop.x * mWorld->_12 +
				 pTop.y * mWorld->_22 +
				 pTop.z * mWorld->_32 ;

			rz = pTop.x * mWorld->_13 +
				 pTop.y * mWorld->_23 +
				 pTop.z * mWorld->_33 ;

			lpVertex[vcnt].x = pX + (rx>>FLOATNS) + mWorld->_41;
			lpVertex[vcnt].z = pZ + (ry>>FLOATNS) + mWorld->_42;
			lpVertex[vcnt].y = pY + (rz>>FLOATNS) + mWorld->_43;

			vcnt++;

			rx = pBot.x * mWorld->_11 +
				 pBot.y * mWorld->_21 +
				 pBot.z * mWorld->_31 ;

			ry = pBot.x * mWorld->_12 +
				 pBot.y * mWorld->_22 +
				 pBot.z * mWorld->_32 ;

			rz = pBot.x * mWorld->_13 +
				 pBot.y * mWorld->_23 +
				 pBot.z * mWorld->_33 ;

			lpVertex[vcnt].x = pX + (rx>>FLOATNS) + mWorld->_41;
			lpVertex[vcnt].z = pZ + (ry>>FLOATNS) + mWorld->_42;
			lpVertex[vcnt].y = pY + (rz>>FLOATNS) + mWorld->_43;

			pTop.z += szLevel;
			pBot.z -= szLevel;
		}
	}

	//클리핑 모드값
	ClipStates = ( SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM );

	smRender.Init();
	smRender.SetCameraPosi( smCHAR_CameraX,smCHAR_CameraY,smCHAR_CameraZ, 
		smCHAR_CameraAngX,smCHAR_CameraAngY,smCHAR_CameraAngZ );


	for (cnt = 0; cnt<mLevel2; cnt++) 
		smRender.AddObjectVertex( &lpVertex[cnt] );

	for (cnt = 0; cnt<(mLevel2-2); cnt+=2) {
		vp1 = &lpVertex[cnt];
		vp2 = &lpVertex[cnt+1];
		vp3 = &lpVertex[cnt+2];
		vp4 = &lpVertex[cnt+3];

		if ( vp1->x!=vp3->x || vp1->y!=vp3->y || vp1->z!=vp3->z ||
			 vp2->x!=vp4->x || vp2->y!=vp4->y || vp2->z!=vp4->z ) {
			smRender.AddObjectFace( &lpFace[cnt] );
			smRender.AddObjectFace( &lpFace[cnt+1] );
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

	r = smRender.Color_R;
	g = smRender.Color_G;
	b = smRender.Color_B;

	//스킬 색상 적용 ( 우선 )
	if ( AttackSkil ) {
		cnt = SetSkillMotionBlurColor( AttackSkil );
	}

	//무기 색상 적용
	if ( !cnt && ChrTool->ColorBlink ) {
		smRender.Color_R += ChrTool->sColors[SMC_R]>>1;
		smRender.Color_G += ChrTool->sColors[SMC_G]>>1;
		smRender.Color_B += ChrTool->sColors[SMC_B]>>1;
	}


	if ( smRender.nRendFace ) {
		smRender.SetClipStates( ClipStates );				// 클리핑 선택
		smRender.ClipRendFace();							// 전체 렌더링 페이스를 클리핑
		smRender.GeomVertex2D( FALSE );				// 버텍스를 2D좌표로 변환  
		smRender.RenderD3D();
	}

	smRender.Color_R = r;
	smRender.Color_G = g;
	smRender.Color_B = b;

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

