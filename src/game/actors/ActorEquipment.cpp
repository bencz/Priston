#include "core/diagnostics/Log.h"
#include "core/diagnostics/GameLog.h"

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

int smCHAR::GetToolBipPoint(smCHARTOOL *tool, int *x, int *y, int *z)
{
    if (!DisplayFlag || !tool) return FALSE;
    POINT3D rotation = Angle;
    rotation.y = (ANGLE_180 - rotation.y) & ANGCLIP;
    smLib3d::Matrix world;
    if (!GetNodeTransform(tool->Socket, frame, rotation, world)) return FALSE;
    *x = int(world(0, 3) * fONE);
    *y = int(world(1, 3) * fONE);
    *z = int(world(2, 3) * fONE);
    return TRUE;
}

int smCHAR::GetAttackPoint(int *x, int *y, int *z)
{
    if (!DisplayFlag) return FALSE;
    const int length = HvRightHand.Model ? HvRightHand.SizeMax / 2 : 0;
    const auto socket = AttackSocket != smLib3d::NoIndex && !length && !ShootingMode ?
        AttackSocket : HvRightHand.Socket;
    POINT3D rotation = Angle;
    rotation.y = (ANGLE_180 - rotation.y) & ANGCLIP;
    smLib3d::Matrix world;
    if (!GetNodeTransform(socket, frame, rotation, world)) return FALSE;
    const auto point = smLib3d::TransformPoint(world, {0, length / double(fONE), 0});
    *x = int(point.x * fONE); *y = int(point.y * fONE); *z = int(point.z * fONE);
    return TRUE;
}

void smCHAR::BindModelSockets()
{
    const auto find = [&](const char *name) {
        return BodyModel ? BodyModel->model->FindNode(name) : smLib3d::NoIndex;
    };
    HvRightHand.Socket = find(szBipName_RightHand);
    HvLeftHand.Socket = find((HvLeftHand.dwItemCode & sinITEM_MASK2) == sinDS1 ?
        szBipName_Shield : szBipName_LeftHand);
    BackSockets[0] = find(szBipName_BackSpine);
    BackSockets[1] = find(szBipName_BackSpineBow);
    BackSockets[2] = find(szBipName_BackSpineCross);
    ShieldSocket = find(szBipName_Shield2);
    AttackSocket = smLib3d::NoIndex;
    if (smCharInfo.JOB_CODE == 3 || smCharInfo.JOB_CODE == 5) AttackSocket = find(szBipName_LFoot);
    if (smCharInfo.JOB_CODE == 7) AttackSocket = find(szBipName_Head);
    PatHeight = BodyModel ? BodyModel->heightFixed : 0;
    PatWidth = BodyModel ? int((std::int64_t(BodyModel->widthFixed) * 160) >> FLOATNS) : 0;
}

int smCHAR::SetTool( DWORD dwItemCode , int hvPosi  )
{
	Utils_Log(LOG_DEBUG, "smCHAR::SetTool: dwItemCode: %d   hvPosi: %d ", dwItemCode, hvPosi);
	char szToolMeshName[64] = {};
	int cnt;



	if ( smCharInfo.State!=smCHAR_STATE_USER && PkMode_CharState!=smCHAR_STATE_USER ) 
		return FALSE;

	// Unknown item codes must not reuse an uninitialized model path or leave
	// an older weapon active after an equipment update.
	if ( dwItemCode && !sinGetItemInfo( dwItemCode , szToolMeshName ) )
		dwItemCode = 0;

    smCHARTOOL *tool = hvPosi == hvPOSI_RHAND ? &HvRightHand :
        hvPosi == hvPOSI_LHAND ? &HvLeftHand : nullptr;
    if (!tool || !BodyModel || tool->Socket == smLib3d::NoIndex) return FALSE;
    const bool left = tool == &HvLeftHand;
    const auto stick = left ? smPLAYBUFF_ITEM_LEFT : smPLAYBUFF_ITEM_RIGHT;
    std::shared_ptr<const Priston::Assets::CharacterModel> model;
    std::optional<smLib3d::Pose> pose;
    // Orbs are represented by their skill effect; they are not hand meshes.
    if (left && (dwItemCode & sinITEM_MASK2) == sinOM1) dwItemCode = 0;
    if (dwItemCode)
    {
        try
        {
            model = Priston::Assets::LoadCharacterModel(szToolMeshName);
            pose.emplace(model->model);
        }
        catch (const std::exception &error)
        {
            Log::getInstance()->output(LOG_ERROR, "Equipment model load failed: %s: %s", szToolMeshName, error.what());
            dwItemCode = 0;
        }
    }
    Priston::Assets::RetireCharacterModel(std::move(tool->Model));
    tool->Model = std::move(model);
    tool->Pose = std::move(pose);
    tool->dwItemCode = dwItemCode;
    tool->SizeMax = tool->Model ? tool->Model->heightFixed : 0;
    tool->SizeMin = 0;
    wStickItems[stick] = dwItemCode ? GetSinItemNumFromCode(dwItemCode) : -1;
    tool->Socket = BodyModel->model->FindNode(!left ? szBipName_RightHand :
        (dwItemCode & sinITEM_MASK2) == sinDS1 ? szBipName_Shield : szBipName_LeftHand);
    if (dwItemCode && (!left || (dwItemCode & sinITEM_MASK2) != sinDS1)) dwActionItemCode = dwItemCode;

	if ( dwActionItemCode ) 
	{
		if ( dwActionItemCode!=HvLeftHand.dwItemCode && dwActionItemCode!=HvRightHand.dwItemCode ) 
		{
			dwActionItemCode = 0;
			//wStickItems[smPLAYBUFF_ITEM_ACTION] = -1;
		}

		//Setting range attack
		if ( dwActionItemCode==HvLeftHand.dwItemCode ) 
			AttackToolRange = (HvLeftHand.SizeMax * 200)>>8;

		if ( dwActionItemCode==HvRightHand.dwItemCode )
			AttackToolRange = (HvRightHand.SizeMax * 200)>>8;

		cnt = 0;
		dwItemSetting = 1;
		// Claws stay on the hand in town, including newly registered tiers.
		const DWORD family = dwActionItemCode & sinITEM_MASK2;
		if ( family==sinWC1 )
			dwItemSetting = 0;
		else if ( family==sinWS1 )
		{
			// The existing model attachment distinguishes bows (left hand) from
			// crossbows (right hand). Back slots 2/3 are in-cro/in-bow respectively.
			const int item = GetSinItemNumFromCode( dwActionItemCode );
			if ( item>=0 )
				dwItemSetting = sItem[item].SetModelPosi==INVENTORY_POS_LHAND ? 3 : 2;
		}
		// Preserve the authored per-item exceptions below.
		
		while(1) 
		{
			if ( dwItemCodeFromVillage[cnt]==0 ) break;
			if ( dwItemCodeFromVillage[cnt]==dwActionItemCode )
			{
				dwItemSetting = 0;
				break;
			}
			cnt++;
		}

		cnt = 0;
		while(1) 
		{
			if ( dwItemCodeFromVillage_Bow[cnt]==0 ) break;
			if ( dwItemCodeFromVillage_Bow[cnt]==dwActionItemCode ) 
			{
				dwItemSetting = 2;
				break;
			}
			cnt++;
		}

		cnt = 0;
		while(1) 
		{
			if ( dwItemCodeFromVillage_Cross[cnt]==0 ) break;
			if ( dwItemCodeFromVillage_Cross[cnt]==dwActionItemCode )
			{
				dwItemSetting = 3;
				break;
			}
			cnt++;
		}
		
	}
	else
		AttackToolRange = 0;


	if ( (dwActionItemCode&sinITEM_MASK2)==sinWS1 || (dwActionItemCode&sinITEM_MASK2)==sinWT1 ||
		( (dwActionItemCode&sinITEM_MASK2)==sinWM1 && ( smCharInfo.JOB_CODE==7 || smCharInfo.JOB_CODE==8 ) ) )
	{
		//활 , 마법 지팡이
		ShootingMode = TRUE;
	}
	else
		ShootingMode = FALSE;

	if ( (smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER ) && dwItemCode==dwActionItemCode ) 
	{
		if ( MotionInfo && MotionInfo->State!=CHRMOTION_STATE_DEAD && MotionInfo->State!=CHRMOTION_STATE_DAMAGE &&
			MotionInfo->State!=CHRMOTION_STATE_RESTART ) 
		{
			SetMotionFromCode( MotionInfo->State );
			AttackCritcal = -1;
		}

		if ( dwItemCode ) 
		{
			//양손 무기 첵크
			for( cnt=0;cnt<MAX_ITEM;cnt++)
			{
				if ( sItem[cnt].CODE==dwItemCode )
				{
					if ( sItem[cnt].Class==ITEM_CLASS_WEAPON_TWO && !ShootingMode )
						dwActionItemTwoHand = TRUE;
					else
						dwActionItemTwoHand = FALSE;
					break;
				}
			}
		}
	}

	DisplayTools = TRUE;
	return TRUE;
}

