#include "game/actors/AnimationItems.h"
#include "render/scene/RenderMath.h"
#include "game/skills/AnimationSkillCatalog.h"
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
#include "render/profiling/FrameMetrics.h"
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
std::vector<smLib3d::Index> TalkNodeMapping(const smLib3d::Model &target, const smLib3d::Model &talk)
{
    std::vector<smLib3d::Index> result;
    result.reserve(talk.Data().nodes.size());
    for (const auto &node : talk.Data().nodes) result.push_back(target.FindNode(node.name));
    return result;
}

void EvaluateCharacterPose(smLib3d::Pose &pose, int ticks, const smLib3d::Matrix &root,
    std::optional<double> rotationEnd = {})
{
    pose.Evaluate(pose.Source().Data().animations.empty() ? smLib3d::NoIndex : 0,
        std::max(ticks, 0) / 4800.0, root, false, rotationEnd);
}
}

void smCHAR::SetModels(std::shared_ptr<const Priston::Assets::CharacterModel> body,
    std::shared_ptr<const Priston::Assets::CharacterModel> head, ModelLoadMode mode)
{
    if (!body || !body->model) throw smLib3d::Error("Character requires a body model");
    // Construct all mutable state before publishing either half of the actor.
    std::optional<smLib3d::Pose> bodyPose(std::in_place, body->model), headPose, talkPose;
    if (head) headPose.emplace(head->model);
    const auto talk = body->talk ? body->talk : head ? head->talk : nullptr;
    std::vector<smLib3d::Index> bodyTalk, headTalk;
    if (talk)
    {
        talkPose.emplace(talk);
        bodyTalk = TalkNodeMapping(*body->model, *talk);
        if (head) headTalk = TalkNodeMapping(*head->model, *talk);
    }
    BodyModel = std::move(body);
    BodyPose = std::move(bodyPose);
    smMotionInfo = &BodyModel->metadata;
    MotionInfo = nullptr;
    TalkFrame = TalkSoundSum = 0;
    lpTalkMotionInfo = nullptr;
    lpTalkModelParent = nullptr;
    TalkPose.reset();
    BindModelSockets();
    // The original body bind selected STAND before binding the new head.
    // The queued replacement selected it again; fresh loads selected index 0.
    // Keep both the random draws and the old head fallback until this finishes.
    SetMotionFromCode(CHRMOTION_STATE_STAND);
    if (mode == ModelLoadMode::Initial)
        ChangeMotion(0);
    else
        SetMotionFromCode(CHRMOTION_STATE_STAND);
    // A fallback into a head being removed cannot remain a metadata pointer.
    // Recover to the body rather than keep the original dangling reference.
    if (!MotionInfo || (MotionSelectFrame && HeadModel != head))
    {
        MotionInfo = nullptr;
        ChangeMotion(0);
    }
    HeadModel = std::move(head);
    HeadPose = std::move(headPose); TalkPose = std::move(talkPose);
    HeadSharesBodyPose = HeadModel && smLib3d::Pose::SameEvaluation(*BodyModel->model, *HeadModel->model);
    BodyTalkNodes = std::move(bodyTalk); HeadTalkNodes = std::move(headTalk);
    smMotionInfo2 = HeadModel ? &HeadModel->metadata : nullptr;
    lpTalkModelParent = smMotionInfo->szTalkLinkFile[0] ? smMotionInfo :
        smMotionInfo2 && smMotionInfo2->szTalkLinkFile[0] ? smMotionInfo2 : nullptr;
    AnimDispMode = HeadModel && BodyModel->skeletonKey != HeadModel->skeletonKey;
    PatDispMode = DISP_MODE_PATMAIN;
    if (HeadModel && !AnimDispMode) PatDispMode |= DISP_MODE_PATSUB;
    if (TalkPose && lpTalkModelParent)
        PatDispMode |= DISP_MODE_PATTALK;
    else
    {
        TalkPose.reset();
        lpTalkModelParent = nullptr;
    }
    if (smConfig.DebugMode)
    {
        Debug_TalkZoomMode = Debug_TalkRepeatMode = 0;
        Debug_TalkRepeatModeType = -1;
    }
}

void smCHAR::EvaluateModels(const POINT3D &rotation, int interval)
{
    if (!BodyPose) return;
    const Priston::Render::Profiling::CpuDurationScope scope(Priston::Render::Profiling::ProjectedCpuSample(
        Priston::Render::Profiling::ProjectedCpuSection::ActorEvaluateModels));
    const POINT3D position{pX, pY, pZ};
    const double scale = smCharInfo.wPlayClass[1] ? smCharInfo.wPlayClass[1] / double(fONE) : 1.0;
    const auto root = Priston::Render::BuildModelTransform(position, rotation, scale);
    const std::optional<double> rotationEnd = FrameInfo.EndFrame > 0 ?
        std::optional<double>(FrameInfo.EndFrame / 4800.0) : std::nullopt;
    const int bodyTicks = BodyModel->durationTicks > int(frame) ? frame : 80;
    const int headTicks = HeadPose && HeadModel->durationTicks > int(frame) ? frame : 80;
    smLib3d::Index talkClip = smLib3d::NoIndex;
    if (TalkPose && TalkFrame)
    {
        const auto &animations = TalkPose->Source().Data().animations;
        const auto clip = BodyModel->talk ? BodyModel->talkClip : HeadModel->talkClip;
        if (clip >= animations.size() || TalkFrame / 4800.0 >= animations[clip].duration)
            TalkFrame = 0;
        else if (lpTalkMotionInfo && lpTalkMotionInfo->State)
            talkClip = clip;
    }
    const bool talking = talkClip != smLib3d::NoIndex;
    const bool kept = BodyPose->Revision() == Shown.body && (!HeadPose || HeadPose->Revision() == Shown.head) &&
        rotationEnd == Shown.rotationEnd && talking == Shown.talking && (!talking || TalkFrame == Shown.talkFrame);
    const bool sameRoot = root.values == Shown.root.values;
    if (kept && sameRoot && bodyTicks == Shown.bodyTicks && headTicks == Shown.headTicks) return;
    const auto record = [&] {
        Shown.body = BodyPose->Revision();
        Shown.head = HeadPose ? HeadPose->Revision() : 0;
        Shown.root = root;
    };
    if (kept && !talking && interval > 0 && MotionInfo == Shown.motion && frame >= Shown.frame &&
        frame - Shown.frame < DWORD(interval))
    {
        BodyPose->SetRootTransform(root);
        if (HeadPose)
        {
            if (HeadSharesBodyPose && Shown.headTicks == Shown.bodyTicks)
                HeadPose->AdoptEvaluation(*BodyPose);
            else
                HeadPose->SetRootTransform(root);
        }
        record();
        return;
    }
    EvaluateCharacterPose(*BodyPose, bodyTicks, root, rotationEnd);
    if (HeadPose)
    {
        if (HeadSharesBodyPose && headTicks == bodyTicks)
            HeadPose->AdoptEvaluation(*BodyPose);
        else
            EvaluateCharacterPose(*HeadPose, headTicks, root, rotationEnd);
    }
    if (talking)
    {
        TalkPose->Evaluate(talkClip, TalkFrame / 4800.0, false);
        BodyPose->ApplyOverlay(*TalkPose, BodyTalkNodes);
        if (HeadPose) HeadPose->ApplyOverlay(*TalkPose, HeadTalkNodes);
    }
    record();
    Shown.bodyTicks = bodyTicks;
    Shown.headTicks = headTicks;
    Shown.frame = frame;
    Shown.motion = MotionInfo;
    Shown.rotationEnd = rotationEnd;
    Shown.talking = talking;
    Shown.talkFrame = talking ? TalkFrame : 0;
}

bool smCHAR::GetNodeTransform(smLib3d::Index node, int ticks, const POINT3D &rotation,
    smLib3d::Matrix &world)
{
    if (!BodyModel || node >= BodyModel->model->Data().nodes.size()) return false;
    const Priston::Render::Profiling::CpuDurationScope scope(Priston::Render::Profiling::ProjectedCpuSample(
        Priston::Render::Profiling::ProjectedCpuSection::ActorNodeTransform));
    // The node's chain alone, as EvaluateCharacterPose would place it, without changing the rendered pose.
    const auto &model = *BodyModel->model;
    world = smLib3d::Pose::EvaluateNodeWorld(model, node, model.Data().animations.empty() ? smLib3d::NoIndex : 0,
        std::max(ticks, 0) / 4800.0, Priston::Render::BuildModelTransform(POINT3D{pX, pY, pZ}, rotation), false);
    return true;
}

bool smCHAR::GetNodeTransform(smLib3d::Pose &pose, smLib3d::Index node, int ticks,
    const POINT3D &rotation, smLib3d::Matrix &world) const
{
    if (node >= pose.Source().Data().nodes.size()) return false;
    const Priston::Render::Profiling::CpuDurationScope scope(Priston::Render::Profiling::ProjectedCpuSample(
        Priston::Render::Profiling::ProjectedCpuSection::ActorNodeTransform));
    EvaluateCharacterPose(pose, ticks,
        Priston::Render::BuildModelTransform(POINT3D{pX, pY, pZ}, rotation));
    world = pose.World()[node];
    return true;
}

bool smCHAR::GetNodeTransform(std::string_view name, int ticks, const POINT3D &rotation,
    smLib3d::Matrix &world)
{
    return BodyModel && GetNodeTransform(BodyModel->model->FindNode(name), ticks, rotation, world);
}

int smCHAR::ChangeMotion( int Motion , int DpMode )
{
    const bool secondary = DpMode && MotionSelectFrame;
    auto *metadata = secondary ? smMotionInfo2 : smMotionInfo;
    if (!metadata || Motion < 0 || metadata->MotionCount > MOTION_INFO_MAX ||
        static_cast<unsigned>(Motion) >= metadata->MotionCount) return FALSE;
    if (DpMode || AnimDispMode)
        PatDispMode = secondary ? DISP_MODE_PATSUB : DISP_MODE_PATMAIN;
    if (!DpMode) MotionSelectFrame = 0;
    MotionInfo = &metadata->MotionInfo[Motion];

	frame = MotionInfo->StartFrame*160;
	action	=	Motion;
	FrameCounter = 0;

	AttackSkil = 0;
	HideWeapon = 0;
	MotionLoop = 0;

	dwEventFrameExt[0] = 0;
	dwEventFrameExt[1] = 0;
	dwEventFrameExt[2] = 0;
	dwEventFrameExt[3] = 0;

	//######################################################################################
	//작 성 자 : 오 영 석
	FrameInfo.StartFrame = frame;
	FrameInfo.EndFrame = MotionInfo->EndFrame*160;
	//######################################################################################

	return TRUE;
}

int smCHAR::AutoChangeTalkMotion( int TalkModeType )
{
	if( !TalkPose || !lpTalkModelParent || !lpTalkModelParent->TalkMotionCount ||
        TalkModeType < 0 || TalkModeType >= TALK_MOTION_FILE_MAX )
		return 0;

	int TalkCnt = 0;
	if( lpTalkModelParent->TalkMotionRate[ CHRMOTION_EXT ] )
	{
		TalkCnt = rand() % 100;
		TalkCnt = lpTalkModelParent->TalkMotionRateCnt[ TalkModeType ][ TalkCnt ];
	}
	else
		TalkCnt = rand() % lpTalkModelParent->TalkMotionCount;

	if (TalkCnt < 0 || static_cast<unsigned>(TalkCnt) >= lpTalkModelParent->TalkMotionCount) return 0;
	lpTalkMotionInfo = &lpTalkModelParent->TalkMotionInfo[ TalkCnt ];
	TalkFrame = lpTalkMotionInfo->StartFrame * 160;

	return 1;
}

int smCHAR::FindMotionCountFromCode( DWORD MotionCode )
{
    if (!smMotionInfo || smMotionInfo->MotionCount > MOTION_INFO_MAX) return 0;
	int cnt;
	int FindCnt =0;

	for(cnt=0;cnt<(int)smMotionInfo->MotionCount;cnt++) {
		if ( smMotionInfo->MotionInfo[ cnt ].State == MotionCode ) {
			FindCnt++;
		}
	}

	return FindCnt;
}

int smCHAR::SetMotionFromCode( DWORD MotionCode )
{
	// A failed model load has no animation table to select from.
	if (!smMotionInfo || smMotionInfo->MotionCount > MOTION_INFO_MAX)
		return FALSE;
	int cnt, cnt2, itcnt;
	int FoundNum[64];
	int FindCnt;

	int FoundNum2[64];
	int FindCnt2;
	int StageVillage;
	DWORD	dwActItemCode;
	int	atSkill = 0;
	int	skillCode;

	DWORD	dwJobCodeMask;

	DWORD dwFindCode;

	const smMODELINFO	*lpMotionInfo;

	if (smCharInfo.JOB_CODE>0 && smCharInfo.JOB_CODE<=MAX_JOBNUM)
		dwJobCodeMask = BitMaskJobNames[smCharInfo.JOB_CODE - 1].dwBitMask;
	else
		dwJobCodeMask = 0;


	FindCnt = 0;
	FindCnt2 = 0;
	MotionSelectFrame = 0;

	dwActItemCode = Priston::Game::AnimationWeaponCode(dwActionItemCode);

	if (OnStageField >= 0) {
		if (StageField[OnStageField]->State == FIELD_STATE_VILLAGE) {
			StageVillage = 1;
			dwActItemCode = 0;
		}
		else
			StageVillage = 2;
	}
	else {
#ifdef _W_SERVER
		StageVillage = 3;
#else
		if (GameMode == 1) StageVillage = 1;
		else StageVillage = 3;
#endif
	}


	lpMotionInfo = smMotionInfo;

	if (MotionCode == CHRMOTION_STATE_SKILL && AttackSkil) {
		atSkill = AttackSkil;
	}

	for (cnt = 0; cnt<(int)smMotionInfo->MotionCount; cnt++) {
		//각종 조건에 맞는 모션을 찾는다 ( 동작/맵위치/직업 등을 고려 )
		if (smMotionInfo->MotionInfo[cnt].State == MotionCode &&
			(!smMotionInfo->MotionInfo[cnt].MapPosition || (smMotionInfo->MotionInfo[cnt].MapPosition&StageVillage)) &&
			(!smMotionInfo->MotionInfo[cnt].dwJobCodeBit || !dwJobCodeMask ||
			(smMotionInfo->MotionInfo[cnt].dwJobCodeBit&dwJobCodeMask))) {

			if (atSkill) {
				//스킬 모션일 경우
				skillCode = atSkill & 0xFF;
				if (Priston::Game::MotionSupportsSkill(smMotionInfo->MotionInfo[cnt], skillCode)) {
					//스킬 검색 성공
					FoundNum[FindCnt++] = cnt;
					if (FindCnt >= 32) break;
				}
			}
			else {
				FoundNum[FindCnt++] = cnt;
				if (FindCnt >= 32) break;
			}
		}
	}


	if (FindCnt == 0 && AnimDispMode && HeadModel && smMotionInfo2 &&
		smMotionInfo2->MotionCount <= MOTION_INFO_MAX) {
		//2차 모델에서 정보를 찾음
		for (cnt = 0; cnt<(int)smMotionInfo2->MotionCount; cnt++) {
			if (smMotionInfo2->MotionInfo[cnt].State == MotionCode &&
				(!smMotionInfo2->MotionInfo[cnt].MapPosition || (smMotionInfo2->MotionInfo[cnt].MapPosition&StageVillage)) &&
                (!smMotionInfo2->MotionInfo[cnt].dwJobCodeBit || !dwJobCodeMask ||
                    (smMotionInfo2->MotionInfo[cnt].dwJobCodeBit & dwJobCodeMask)) &&
                (!atSkill || Priston::Game::MotionSupportsSkill(smMotionInfo2->MotionInfo[cnt], atSkill & 0xFF))) {
				FoundNum[FindCnt++] = cnt;
				if (FindCnt >= 32) break;
			}
		}

		if (FindCnt) {
			MotionSelectFrame = 1;
			lpMotionInfo = smMotionInfo2;
		}
	}

	for (cnt = 0; cnt<FindCnt; cnt++) {
		itcnt = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeCount;
		if (itcnt == 0) {
			FoundNum2[FindCnt2++] = FoundNum[cnt];
		}
		else if (itcnt > 0 && itcnt <= MOTION_TOOL_MAX) {
			if (dwActItemCode) {
				for (cnt2 = 0; cnt2<itcnt; cnt2++) {
					dwFindCode = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeList[cnt2];
					if (dwFindCode < MAX_ITEM && dwActItemCode == sItem[dwFindCode].CODE) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
			else {
				for (cnt2 = 0; cnt2<itcnt; cnt2++) {
					dwFindCode = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeList[cnt2];
					if (dwFindCode == Priston::Game::UnarmedMotionItem) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
		}
	}

	// An item added after this INX was authored can use an animation from
	// the same weapon family and handedness.
	if (FindCnt2 == 0 && dwActItemCode) {
		const int activeItem = GetSinItemNumFromCode(dwActItemCode);
		if (activeItem >= 0) {
			for (cnt = 0; cnt < FindCnt; cnt++) {
				const smMOTIONINFO &motion = lpMotionInfo->MotionInfo[FoundNum[cnt]];
				if (motion.ItemCodeCount <= 0 || motion.ItemCodeCount > MOTION_TOOL_MAX)
					continue;
				for (cnt2 = 0; cnt2 < motion.ItemCodeCount; cnt2++) {
					dwFindCode = motion.ItemCodeList[cnt2];
					if (dwFindCode < MAX_ITEM && sItem[dwFindCode].CODE &&
						(sItem[dwFindCode].CODE & sinITEM_MASK2) == (dwActItemCode & sinITEM_MASK2) &&
						sItem[dwFindCode].Class == sItem[activeItem].Class &&
						sItem[dwFindCode].WeaponClass == sItem[activeItem].WeaponClass) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
		}
	}

	// Equipped normal attacks must match a weapon filter; do not turn an
	// unresolved weapon into a punch or an arbitrary first attack.
	const bool equippedAttack = MotionCode == CHRMOTION_STATE_ATTACK && dwActItemCode != 0;
	if (FindCnt2 == 0 && !equippedAttack) {
		for (cnt = 0; cnt < FindCnt; cnt++) {
			const smMOTIONINFO &motion = lpMotionInfo->MotionInfo[FoundNum[cnt]];
			if (motion.ItemCodeCount <= 0 || motion.ItemCodeCount > MOTION_TOOL_MAX)
				continue;
			for (cnt2 = 0; cnt2 < motion.ItemCodeCount; cnt2++) {
				if (motion.ItemCodeList[cnt2] == Priston::Game::UnarmedMotionItem) {
					FoundNum2[FindCnt2++] = FoundNum[cnt];
					break;
				}
			}
		}
	}
	if (FindCnt2 == 0 && FindCnt > 0 && !equippedAttack)
		FoundNum2[FindCnt2++] = FoundNum[0];
	if (FindCnt2 == 0)
		return FALSE;

	//FoundNum2[0] = 115;FindCnt2=1;

	if (FindCnt2 == 1) {
		ChangeMotion(FoundNum2[0], AnimDispMode);
	}
	else {
		if (FindCnt2) {
			ChangeMotion(FoundNum2[(rand() % FindCnt2)], AnimDispMode);
		}
	}

	if (atSkill) {
		AttackSkil = atSkill;
	}

	return FindCnt;
}

int smCHAR::FindActionFromFrame( int sframe )
{
	DWORD cnt;
	DWORD compFrame;

	compFrame = sframe / 160;

	for( cnt=0;cnt<smMotionInfo->MotionCount;cnt++) {
		if ( smMotionInfo->MotionInfo[ cnt ].StartFrame<compFrame &&
			smMotionInfo->MotionInfo[ cnt ].EndFrame>compFrame ) 
			return cnt;
	}

	return -1;
}

