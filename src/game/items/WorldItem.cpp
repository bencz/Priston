#include "core/text/BoundedText.h"
#include <cstdio>
#include "assets/models/PatternCache.h"
#include "render/scene/RenderMath.h"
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

#define ITEM_TRANS_LIMIT_TIME		10000

scITEM::scITEM()
{
	Init();
}

// Shared members release themselves; global teardown must not re-enter a
// cache whose static lifetime may already have ended. Game removal uses Close.
scITEM::~scITEM() = default;

void scITEM::Init()
{
    Model.reset();
    Pose.reset();
    Head = 0;
    DisplayFlag = Flag = pX = pY = pZ = 0;
    szModelName[0] = szName[0] = 0;
    StgArea = 0;
    PatLoading = ItemCode = ServerCode = 0;
    dwLastTransTime = 0;
    RendPoint = Posi = Angle = {};
}

int scITEM::Close()
{
    Flag = DisplayFlag = 0;
    Pose.reset();
    Priston::Assets::RetireCharacterModel(std::move(Model));
    return TRUE;
}

void scITEM::SetModel(std::shared_ptr<const Priston::Assets::CharacterModel> model)
{
    // Construct before replacing the current item so a failed allocation leaves
    // its published model and independent pose intact.
    std::optional<smLib3d::Pose> pose;
    if (model)
    {
        pose.emplace(model->model);
        if (!model->model->Data().animations.empty()) pose->Evaluate(0, 0, false);
    }
    Model = std::move(model);
    Pose = std::move(pose);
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

	Priston::Text::Copy( szName , lpTransItem->szName );
	//lstrcpy( szModelName , lpTransItem->szModelName );
	SetPosi( lpTransItem->x, lpTransItem->y , lpTransItem->z );
	StgArea = lpTransItem->StgArea;

	ItemCode = lpTransItem->ItemCode;


	Angle.y = ((pX+pZ)>>2)&ANGCLIP;

	if ( sinGetItemInfo( ItemCode , szModelName )==FALSE || ItemCode==0 )
		Priston::Text::Copy( szModelName , "char\\flag\\flag.ini" );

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
	if ( !DisplayFlag || !Model || !Pose )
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

			Priston::Render::projectedGeometry.ObjectVertexScale = scale+fONE;
		}
	}

    r = Priston::Render::projectedGeometry.Color_R;
    g = Priston::Render::projectedGeometry.Color_G;
    b = Priston::Render::projectedGeometry.Color_B;
    if (BlinkFlag)
    {
        Priston::Render::projectedGeometry.Color_R += 100;
        Priston::Render::projectedGeometry.Color_G += 100;
        Priston::Render::projectedGeometry.Color_B += 100;
    }
    Pose->SetRootTransform(Priston::Render::BuildModelTransform(Posi, angle,
        Priston::Render::projectedGeometry.ObjectVertexScale ? double(Priston::Render::projectedGeometry.ObjectVertexScale) / fONE : 1.0));
    const bool drawn = renderDevice.DrawModel(Model->model, *Pose, Model->directory, Posi, CameraPosi, CameraAngle);
    Priston::Render::projectedGeometry.Color_R = r;
    Priston::Render::projectedGeometry.Color_G = g;
    Priston::Render::projectedGeometry.Color_B = b;
    Priston::Render::projectedGeometry.ObjectVertexScale = 0;
    return drawn ? TRUE : FALSE;
}
