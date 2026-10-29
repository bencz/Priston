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

namespace
{
// Weapons held twice: the Assassin's dagger in both hands, the Martial Artist's vambrace on
// both forearms. Null sockets keep the hand bones; the left model is <prefix><code>. In town
// the daggers hang on two back bones of the motion skeleton; null back sockets keep the
// weapon in the hands (ePT and ChinaPT clients).
struct DualWeapon
{
	int jobCode;
	DWORD family;
	const char *rightSocket;
	const char *leftSocket;
	const char *leftModelPrefix;
	const char *backSockets[2];
};
constexpr DualWeapon DualWeapons[] = {
	{ JOBCODE_ASSASSIN, sinWD1, nullptr, "Bip weapon05", "it", { "Bip in07", "Bip in08" } },
	{ JOBCODE_MARTIALARTIST, sinWV1, "Bip01 R Forearm", "Bip01 L Forearm", "Lit", { nullptr, nullptr } },
};

const DualWeapon *FindDualWeapon( int jobCode , DWORD itemCode )
{
	for ( const auto &dual : DualWeapons )
		if ( dual.jobCode==jobCode && dual.family==(itemCode & sinITEM_MASK2) ) return &dual;
	return nullptr;
}

bool IsDualWeapon( int jobCode , DWORD itemCode )
{
	return FindDualWeapon( jobCode , itemCode )!=nullptr;
}

smLib3d::Index FindToolSocket( const smLib3d::Model &model , int jobCode , DWORD itemCode , bool left )
{
	const DualWeapon *dual = FindDualWeapon( jobCode , itemCode );
	const char *preferred = dual ? ( left ? dual->leftSocket : dual->rightSocket ) : nullptr;
	if ( preferred )
	{
		const auto socket = model.FindNode( preferred );
		if ( socket!=smLib3d::NoIndex ) return socket;
	}
	return model.FindNode( !left ? szBipName_RightHand :
		(itemCode & sinITEM_MASK2)==sinDS1 ? szBipName_Shield : szBipName_LeftHand );
}
}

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
    HvRightHand.Socket = BodyModel ?
        FindToolSocket(*BodyModel->model, smCharInfo.JOB_CODE, HvRightHand.dwItemCode, false) : smLib3d::NoIndex;
    HvLeftHand.Socket = BodyModel ?
        FindToolSocket(*BodyModel->model, smCharInfo.JOB_CODE, HvLeftHand.dwItemCode, true) : smLib3d::NoIndex;
    BackSockets[0] = find(szBipName_BackSpine);
    BackSockets[1] = find(szBipName_BackSpineBow);
    BackSockets[2] = find(szBipName_BackSpineCross);
    for (const auto &dual : DualWeapons)
        if (dual.jobCode == smCharInfo.JOB_CODE)
            for (int side = 0; side < 2; ++side)
                DualBackSockets[side] = dual.backSockets[side] ? find(dual.backSockets[side]) : smLib3d::NoIndex;
    ShieldSocket = find(szBipName_Shield2);
    AttackSocket = smLib3d::NoIndex;
    const int job = smCharInfo.JOB_CODE;
    if (job == JOBCODE_ARCHER || job == JOBCODE_ATALANTA || job == JOBCODE_ASSASSIN || job == JOBCODE_MARTIALARTIST)
        AttackSocket = find(szBipName_LFoot);
    if (job == JOBCODE_MAGICIAN || job == JOBCODE_SHAMAN) AttackSocket = find(szBipName_Head);
    PatHeight = BodyModel ? BodyModel->heightFixed : 0;
    PatWidth = BodyModel ? int((std::int64_t(BodyModel->widthFixed) * 160) >> FLOATNS) : 0;
}

void smCHAR::MirrorDualWeaponEffects()
{
	if ( !HvLeftHand.dwItemCode || HvLeftHand.dwItemCode!=HvRightHand.dwItemCode ||
		!IsDualWeapon( smCharInfo.JOB_CODE , HvRightHand.dwItemCode ) )
		return;
	HvLeftHand.ColorBlink = HvRightHand.ColorBlink;
	memcpy( HvLeftHand.sColors , HvRightHand.sColors , sizeof( HvLeftHand.sColors ) );
	HvLeftHand.DispEffect = HvRightHand.DispEffect;
	HvLeftHand.BlinkScale = HvRightHand.BlinkScale;
	HvLeftHand.EffectKind = HvRightHand.EffectKind;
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
    // Orbs are represented by their skill effect; they are not hand meshes.
    if (left && (dwItemCode & sinITEM_MASK2) == sinOM1) dwItemCode = 0;
    const auto attach = [&](smCHARTOOL &target, bool targetLeft, DWORD code, const char *meshName) {
        std::shared_ptr<const Priston::Assets::CharacterModel> model;
        std::optional<smLib3d::Pose> pose;
        if (code)
        {
            try
            {
                model = Priston::Assets::LoadCharacterModel(meshName);
                pose.emplace(model->model);
            }
            catch (const std::exception &error)
            {
                Log::getInstance()->output(LOG_ERROR, "Equipment model load failed: %s: %s", meshName, error.what());
                code = 0;
            }
        }
        Priston::Assets::RetireCharacterModel(std::move(target.Model));
        target.Model = std::move(model);
        target.Pose = std::move(pose);
        target.dwItemCode = code;
        target.SizeMax = target.Model ? target.Model->heightFixed : 0;
        target.SizeMin = 0;
        wStickItems[targetLeft ? smPLAYBUFF_ITEM_LEFT : smPLAYBUFF_ITEM_RIGHT] = code ? GetSinItemNumFromCode(code) : -1;
        target.Socket = FindToolSocket(*BodyModel->model, smCharInfo.JOB_CODE, code, targetLeft);
        return code;
    };
    const bool pairedLeft = !left && HvLeftHand.dwItemCode && HvLeftHand.dwItemCode == HvRightHand.dwItemCode &&
        IsDualWeapon(smCharInfo.JOB_CODE, HvRightHand.dwItemCode);
    dwItemCode = attach(*tool, left, dwItemCode, szToolMeshName);
    const DualWeapon *dual = left ? nullptr : FindDualWeapon(smCharInfo.JOB_CODE, dwItemCode);
    if (dual)
    {
        char leftMeshName[64] = {};
        sinGetItemInfo(dwItemCode, leftMeshName, dual->leftModelPrefix);
        attach(HvLeftHand, true, dwItemCode, leftMeshName);
        MirrorDualWeaponEffects();
    }
    else if (pairedLeft)
        attach(HvLeftHand, true, 0, nullptr);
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
		// Claws and the Martial Artist's vambraces stay on the hands in town.
		const DWORD family = dwActionItemCode & sinITEM_MASK2;
		const DualWeapon *dual = FindDualWeapon( smCharInfo.JOB_CODE , dwActionItemCode );
		if ( family==sinWC1 || ( dual && !dual->backSockets[0] ) )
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
		( (dwActionItemCode&sinITEM_MASK2)==sinWM1 && ( smCharInfo.JOB_CODE==JOBCODE_MAGICIAN || smCharInfo.JOB_CODE==JOBCODE_PRIESTESS ) ) ||
		( (dwActionItemCode&sinITEM_MASK2)==sinWN1 && smCharInfo.JOB_CODE==JOBCODE_SHAMAN ) )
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

