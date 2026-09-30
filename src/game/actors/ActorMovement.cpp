#include "game/world/Stage.h"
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

int smCHAR::SetPosi( int x, int y, int z , int angX, int angY, int angZ )
{
	int sy;

	pX = x;
	pZ = z;
	pY = y;

	if ( y==0 && lpStage ) 
		pY = lpStage->GetHeight( pX , pZ );

	if ( pY==0 ) {

		if ( smGameStage[0] )
			pY = smGameStage[0]->GetHeight( pX , pZ );

		if ( smGameStage[1] ) {
			sy = smGameStage[1]->GetHeight( pX , pZ );
			if ( pY<sy ) pY = sy;
		}
	}


	pY -= 2*fONE;

	PHeight = pY;

	Angle.x = angX;
	Angle.y = angY;
	Angle.z = angZ;

	return TRUE;
}

int smCHAR::SetTargetPosi( int x, int z )
{

	tx = x<<FLOATNS;
	tz = z<<FLOATNS;
	MoveFlag = TRUE;

	Angle.y = GetRadian2D( pX ,pZ, tx, tz );

	if ( ActionPattern==0) 	{
		if ( MoveMode )
			SetMotionFromCode( CHRMOTION_STATE_RUN );
		else
			SetMotionFromCode( CHRMOTION_STATE_WALK );						
	}

	return Angle.y;
}

int smCHAR::SetTargetPosi2( int x, int z )
{

	tx = x<<FLOATNS;
	tz = z<<FLOATNS;

	Angle.y = GetRadian2D( pX ,pZ, tx, tz );

	return Angle.y;
}

int smCHAR::SetNextTarget( int x, int y, int z )
{
	ptNextTarget.x = x;
	ptNextTarget.y = y;
	ptNextTarget.z = z;

	return TRUE;
}

int smCHAR::SetAction( int nAction )
{
//			if ( CheckLocateBox( pX, pZ , tx, tz , 16*fONE )==TRUE )

	if ( nAction==0 ) MoveFlag = FALSE;

	return TRUE;

}

int smCHAR::MoveAngle2( int step )
{
	int x,z,y;
	int he,hy;
	int OldStageField;
	POINT3D MovePosi;
	int MovLevel[2];

	WaterHeight = CLIP_OUT;

#ifndef _W_SERVER

	if ( smConfig.DebugMode && VRKeyBuff['N'] ) {

		x = pX + (( (GetSin[Angle.y&ANGCLIP]>>FLOATNS) * step )>>FLOATNS);
		z = pZ + (( (GetCos[Angle.y&ANGCLIP]>>FLOATNS) * step )>>FLOATNS);
		y = pY;

		//y = smStage->GetHeight( x , z );
		//if ( abs( pY-y )>(16*fONE) ) return FALSE;

		pY=y;
		pX=x; 
		pZ=z;

		return TRUE;
	}
#else
	if ( DontMoveFlag ) 
		return FALSE;
#endif

	POINT3D Posi;

	he = 0;

	Posi.x = x = pX;
	Posi.y = y = pY;
	Posi.z = z = pZ;

	OldStageField = OnStageField;
	OnStageField = -1;

	if ( step==0 || PHeight<y  ) {
		if ( lpStage ) {
			he = lpStage->GetFloorHeight( x,y,z , BodyModel->heightFixed );
		}
		else {
			if ( smGameStage[0] ) {
				he = smGameStage[0]->GetFloorHeight( x,y,z , BodyModel->heightFixed );
				OnStageField = 0;
			}

			if ( smGameStage[1] ) {
				hy = smGameStage[1]->GetFloorHeight( x,y,z , BodyModel->heightFixed );
				if ( he<hy ) {
					he = hy;
					OnStageField = 1;
				}
			}
		}
		if ( he!=CLIP_OUT )
			y = he;
		else
			y = -80*fONE;

		if ( (pY-y)>8*fONE ) {
			if ( MotionInfo->State!=CHRMOTION_STATE_FALLDOWN && (pY-y)>32*fONE ) {
				FallHeight = pY-y;
				SetMotionFromCode( CHRMOTION_STATE_FALLDOWN );
			}
			PHeight = y;
			pY -= 8*fONE;
		}
		else {
			pY = y;
			PHeight = y;
			if ( MotionInfo->State==CHRMOTION_STATE_FALLDOWN ) {
				if ( FallHeight>200*fONE )
					SetMotionFromCode( CHRMOTION_STATE_FALLDAMAGE );
				else
					SetMotionFromCode( CHRMOTION_STATE_FALLSTAND );

				SetSmoking(0);

			}
		}
		return TRUE;
	}
	else {
        const Priston::World::Stage::OccupancyQuery occupied = OverLapPosi2 ?
            +[](int x, int y, int z) { return CheckOtherPlayPosi(x, y, z) != nullptr; } : nullptr;
		if ( lpStage && lpStage->CheckNextMove( &Posi, &Angle , &MovePosi, step , BodyModel->widthFixed , BodyModel->heightFixed , occupied )>0 ) {
			x = MovePosi.x;
			y = MovePosi.y;
			z = MovePosi.z;
		}
		else {
			MovLevel[0] = 0;
			MovLevel[1] = 0;

			if ( smGameStage[0] && (MovLevel[0]=smGameStage[0]->CheckNextMove( &Posi, &Angle , &MovePosi , step , BodyModel->widthFixed , BodyModel->heightFixed, occupied ))>0 ) {

				if ( smGameStage[0]->WaterHeight()!=CLIP_OUT )
					WaterHeight = smGameStage[0]->WaterHeight();


				if ( StageField[0]->LimitLevel<=smCharInfo.Level ) {

					OnStageField = 0;

					he = MovePosi.y;
					x = MovePosi.x;
					y = MovePosi.y;
					z = MovePosi.z;
				}

			}
			if ( smGameStage[1] && (MovLevel[1]=smGameStage[1]->CheckNextMove( &Posi, &Angle , &MovePosi, step , BodyModel->widthFixed , BodyModel->heightFixed,occupied )>0) ) {

				if ( smGameStage[1]->WaterHeight()!=CLIP_OUT )
					WaterHeight = smGameStage[1]->WaterHeight();

				if ( StageField[1]->LimitLevel<=smCharInfo.Level ) {
					if ( MovLevel[0] && abs(he-MovePosi.y)<fONE*8 ) {
						if ( MovLevel[0]>MovLevel[1] ) {
							x = MovePosi.x;
							y = MovePosi.y;
							z = MovePosi.z;
							OnStageField = 1;
						}
					}
					else {
						if ( he<MovePosi.y ) {//Posi.y ) {
							x = MovePosi.x;
							y = MovePosi.y;
							z = MovePosi.z;
							OnStageField = 1;
						}
					}
				}
			}
		}
	}

	pX = x;
	pZ = z;

	if ( (pY-y)>8*fONE ) {

		if ( MotionInfo->State!=CHRMOTION_STATE_FALLDOWN  && (pY-y)>32*fONE ) {
			FallHeight = pY-y;
			SetMotionFromCode( CHRMOTION_STATE_FALLDOWN );
		}

		PHeight = y;
		pY -= 8*fONE;
	}
	else {
		pY = y;
		PHeight = y;
		if ( MotionInfo->State==CHRMOTION_STATE_FALLDOWN ) {
			if ( FallHeight>200*fONE ) 
				SetMotionFromCode( CHRMOTION_STATE_FALLDAMAGE );
			else
				SetMotionFromCode( CHRMOTION_STATE_FALLSTAND );

			SetSmoking(0);

		}
	}

	if ( OnStageField>=0 && OldStageField!=OnStageField ) {
		OnStageFieldState = StageField[ OnStageField ]->State;
		if ( OldStageField<0 || OnStageFieldState!=StageField[ OldStageField ]->State ) {
			SetMotionFromCode( MotionInfo->State );
		}
	}
	if ( OnStageField<0 )
		OnStageField = OldStageField;

	return TRUE;
}

int smCHAR::MoveAngle( int step )
{
	return	MoveAngle2( step*fONE );
}

int smCHAR::ChangeMoveMode()
{
//CHRMOTION_STATE_RUN
/*
							if ( !SetMotionFromCode( CHRMOTION_STATE_SOMETIME ) ) {
								Angle.y = (cnt<<4)&ANGCLIP;
								ChangeMotion( CHRMOTION_WALK );						
							}						
						}
						else {
							if ( !SetMotionFromCode( TRUE ) ) {
								Angle.y = (cnt<<4)&ANGCLIP;
								ChangeMotion( CHRMOTION_WALK );						
*/
	if ( MoveMode==0 ) MoveMode = 1;
	else MoveMode = 0;

	if ( MoveFlag ) {
		if ( MoveMode )
			SetMotionFromCode( CHRMOTION_STATE_RUN );
		else
			SetMotionFromCode( CHRMOTION_STATE_WALK );						
	}

	return MoveMode;
}

