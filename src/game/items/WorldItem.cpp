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

#define ITEM_TRANS_LIMIT_TIME		10000

scITEM::scITEM()
{
	Init();
}

scITEM::~scITEM()
{
	Close();
}

void scITEM::Init()
{
	ZeroMemory( &Head , sizeof( scITEM ) );
}

int scITEM::Close()
{

	Flag = 0;

	if ( lpDinaPattern ) {
		AddRemoveDynPattern( lpDinaPattern );
		//smDPAT_Delete( lpDinaPattern );
		lpDinaPattern = 0;
	}

	Pattern = 0;

	return TRUE;
}

int scITEM::SetPattern( smPAT3D *pat )
{
	Pattern = pat;
	return TRUE;
}

int scITEM::SetPosi( int x, int y, int z )
{
//	int py1;
	int py2 = 0;

	pX = x;
	pZ = z;
	pY = y;

	if ( pY==0 ) 
	{
		if ( smGameStage[0] )
			pY = smGameStage[0]->GetHeight( pX , pZ );

		if ( smGameStage[1] )
			py2 = smGameStage[1]->GetHeight( pX , pZ );

		if ( py2>pY ) 
			pY = py2;
	}

	return TRUE;
}

int scITEM::SetTransItem( TRANS_ITEM *lpTransItem )
{
	dwLastTransTime = dwPlayTime;

//	state = lpTransItem->state

	Flag = TRUE;

	lstrcpy( szName , lpTransItem->szName );
	//lstrcpy( szModelName , lpTransItem->szModelName );
	SetPosi( lpTransItem->x, lpTransItem->y , lpTransItem->z );
	lpStgArea = lpTransItem->lpStgArea;

	ItemCode = lpTransItem->ItemCode;


	Angle.y = ((pX+pZ)>>2)&ANGCLIP;

	if ( sinGetItemInfo( ItemCode , szModelName )==FALSE || ItemCode==0 )
		lstrcpy( szModelName , "char\\flag\\flag.ini" );

/*
	switch ( ItemCode ) {
	case 0:
		lstrcpy( szModelName , "char\\flag\\flag.ini" );
		break;
	case 1:
		lstrcpy( szModelName , "DropItem\\DRcoin.ASE" );
		break;
	case 2:
		lstrcpy( szModelName , "weapons\\Weapon_low\\Iw07.ASE" );
		break;
	}
*/

	if ( !PatLoading )
		AddLoaderItem( this , szModelName );

	return TRUE;
}

int scITEM::Draw()
{
	POINT3D CameraPosi , CameraAngle;
	POINT3D angle;
//	smPAT3D *pat;
	int r,g,b;
	int scale;

	if( ItemCode==0 && !DisplayDebug ) 
		return FALSE;

	//Check whether the pattern (if you received this communication model for file untested)
	if ( !DisplayFlag || !Pattern ) 
		return FALSE;

	//The update removes the item requested timeout
	if ( dwPlayTime>(dwLastTransTime+ITEM_TRANS_LIMIT_TIME) ) 
	{
		Close();
		return FALSE;
	}

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	memcpy( &angle, &Angle , sizeof( POINT3D ) );

	Posi.x = pX;
	Posi.y = pY+6*fONE;
	Posi.z = pZ;
	
	int	BlinkFlag;

	BlinkFlag = FALSE;

	if ( (ItemCode&sinITEM_MASK1)==sinITEM_WEAPON )
		angle.x = ANGLE_90;

	if ( ItemCode && (dwPlayTime & 0x80) )
		BlinkFlag = TRUE;


	//SOD For certain items, the size variation of the field highlighted
	if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->FieldCode==rsSOD_FIELD ) 
	{
		if ( (ItemCode&sinITEM_MASK2)==sinPM1 || (ItemCode&sinITEM_MASK2)==sinSD2 ) 
		{
			scale = (dwPlayTime>>2)&0x1FF;

			if ( (scale&0x100)!=0 )
				scale = fONE-(scale&0xFF);

			if ( (ItemCode&sinITEM_MASK2)==sinPM1 )
				scale *= 3;

			smRender.ObjectVertexScale = scale+fONE;
		}
	}

	if ( BlinkFlag ) 
	{
		r = smRender.Color_R;
		g = smRender.Color_G;
		b = smRender.Color_B;

		smRender.Color_R +=100;
		smRender.Color_G +=100;
		smRender.Color_B +=100;

		Pattern->SetPosi( &Posi , &angle );
		Pattern->Frame = 0;
		Pattern->RenderD3D( &CameraPosi , &CameraAngle );

		smRender.Color_R =r;
		smRender.Color_G =g;
		smRender.Color_B =b;
	}
	else 
	{
		Pattern->SetPosi( &Posi , &angle );
		Pattern->Frame = 0;
		Pattern->RenderD3D( &CameraPosi , &CameraAngle );
	}

	smRender.ObjectVertexScale = 0;

	return TRUE;
}

