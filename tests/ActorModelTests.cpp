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
#include "app/playmain.h"
#include "network/dispatch/netplay.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "assets/models/PatternCache.h"
#include "app/sinLinkHeader.h"
#include "game/skills/SkillCodes.h"
#include <algorithm>
#include <iterator>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

extern int ShieldStrikeTime;

namespace
{
void RequireActor(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}

std::shared_ptr<const Priston::Assets::CharacterModel> ActorModel(double handOffset)
{
    smLib3d::Asset source;
    source.nodes.resize(4);
    source.nodes[0].name = "root";
    source.nodes[1].name = "Bip01 R Hand";
    source.nodes[1].parent = 0;
    source.nodes[1].local(1, 3) = handOffset;
    source.nodes[2].name = "Head";
    source.nodes[2].parent = 0;
    source.nodes[2].local(1, 3) = 3;
    source.nodes[3].name = "Bip weapon01";
    source.nodes[3].parent = 0;
    source.nodes[3].local(1, 3) = handOffset + 1;
    smLib3d::AnimationClip clip;
    clip.duration = 1;
    smLib3d::NodeTrack track;
    track.node = 1;
    track.end = 1;
    track.translations = {{0, {0, handOffset, 0}}, {1, {4, handOffset, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    track.node = 3;
    track.translations = {{0, {0, handOffset + 1, 0}}, {1, {8, handOffset + 1, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    source.animations.push_back(clip);
    auto result = std::make_shared<Priston::Assets::CharacterModel>();
    result->model = std::make_shared<const smLib3d::Model>(std::move(source));
    result->durationTicks = 4800;
    result->metadata.MotionCount = 1;
    result->metadata.MotionInfo[0].State = CHRMOTION_STATE_STAND;
    result->metadata.MotionInfo[0].EndFrame = 30;
    std::strcpy(result->metadata.szTalkLinkFile, "talk.ini");
    result->metadata.TalkMotionCount = 1;
    result->metadata.TalkMotionInfo[0].State = CHRMOTION_STATE_TALK_AR;
    result->metadata.TalkMotionInfo[0].EndFrame = 30;
    smLib3d::Asset talk;
    talk.nodes.resize(1);
    talk.nodes[0].name = "Head";
    talk.nodes[0].local(1, 3) = 3;
    clip.tracks.clear();
    track.node = 0;
    track.translations = {{0, {0, 3, 0}}, {1, {0, 3, 2}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    talk.animations.push_back(clip);
    result->talk = std::make_shared<const smLib3d::Model>(std::move(talk));
    return result;
}

void NpcSharedMotionState()
{
    auto model = std::make_shared<Priston::Assets::CharacterModel>(*ActorModel(2));
    model->metadata.MotionCount = 2;
    model->metadata.MotionInfo[0].State = CHRMOTION_STATE_WALK;
    model->metadata.MotionInfo[1] = model->metadata.MotionInfo[0];
    model->metadata.MotionInfo[1].State = CHRMOTION_STATE_STAND;
    model->metadata.NpcMotionRate[CHRMOTION_EXT] = 1;
    std::fill(std::begin(model->metadata.NpcMotionRateCnt), std::end(model->metadata.NpcMotionRateCnt), 1);
    auto actor = std::make_unique<smCHAR>();
    auto peer = std::make_unique<smCHAR>();
    actor->OnStageField = peer->OnStageField = -1;
    actor->SetModels(model, {}, smCHAR::ModelLoadMode::Initial);
    peer->SetModels(model, {}, smCHAR::ModelLoadMode::Initial);
    actor->ActionPattern = 12;
    RequireActor(!actor->lpStage && !smGameStage[0] && !smGameStage[1], "NPC fixture requires blocked movement");
    RequireActor(actor->Main() && actor->action == 1 &&
        model->metadata.MotionInfo[0].State == CHRMOTION_STATE_STAND &&
        peer->MotionInfo->State == CHRMOTION_STATE_STAND,
        "NPC blocked-walk transition lost its persistent shared motion state");
    RequireActor(peer->FindMotionCountFromCode(CHRMOTION_STATE_WALK) == 0 && peer->ChangeMotion(0) &&
        peer->MotionInfo->State == CHRMOTION_STATE_STAND,
        "A later NPC motion selection ignored the shared transition");
}

void DeferredEquipmentPose()
{
    auto model = std::make_shared<Priston::Assets::CharacterModel>(*ActorModel(2));
    auto speech = model->talk->Data();
    speech.nodes[0].name = "Bip01 R Hand";
    model->talk = std::make_shared<const smLib3d::Model>(std::move(speech));
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    actor->SetModels(model);
    actor->pX = 10 * fONE; actor->pY = 20 * fONE; actor->pZ = 30 * fONE;
    actor->Angle.y = ANGLE_180;
    actor->frame = 2400;
    actor->smCharInfo.State = smCHAR_STATE_USER;
    actor->smCharInfo.wPlayClass[1] = 2 * fONE;
    actor->DisplayFlag = actor->DisplayTools = TRUE;
    RequireActor(actor->AutoChangeTalkMotion(TALK_MOTION_FILE) == 1, "Cannot activate equipment speech fixture");
    actor->TalkFrame = 2400;
    actor->HvRightHand.Model = model;
    actor->HvRightHand.ColorBlink = 1;
    actor->HvRightHand.sColors[SMC_A] = 1; // Actual tool draw is deferred to DrawShadow.
    actor->HvRightHand.Socket = model->model->FindNode("Bip01 R Hand");
    actor->Draw();
    const auto &cached = actor->HvRightHand_Matrix;
    RequireActor(!actor->Rend_HvRightHand && cached(0, 3) == 10 && cached(1, 3) == 23 &&
        cached(2, 3) == 31 && cached(0, 0) == 1,
        "Deferred equipment lost the displayed speech pose or inherited vertex-only character scaling");
    smLib3d::Matrix historical;
    RequireActor(actor->GetNodeTransform(actor->HvRightHand.Socket, 2400, {}, historical) &&
        historical(0, 3) == 12 && historical(1, 3) == 22 && historical(2, 3) == 30,
        "Effect sampling must retain the independent raw animation clock");
}

// A shield strike tints the striking actor's equipment only: Draw leaves the colour it found, so the next actors
// (and the next frame) do not start from the striker's anger tint.
void ShieldStrikeTintStaysOnTheActor()
{
    auto model = std::make_shared<Priston::Assets::CharacterModel>(*ActorModel(2));
    model->metadata.MotionInfo[0].State = CHRMOTION_STATE_SKILL;
    const auto hand = model->model->FindNode("Bip01 R Hand");
    for (const int skill : {SKILL_PLAY_SOUL_SUCKER, SKILL_PLAY_SHIELD_STRIKE})
    {
        auto actor = std::make_unique<smCHAR>();
        actor->OnStageField = -1;
        actor->SetModels(model);
        actor->smCharInfo.State = smCHAR_STATE_USER;
        actor->DisplayFlag = actor->DisplayTools = TRUE;
        actor->dwItemSetting = 0;
        actor->AttackSkil = skill;
        actor->AttackAnger = 100;
        actor->ShieldSocket = hand;
        actor->HvLeftHand.Model = model;
        actor->HvLeftHand.Socket = hand;
        actor->HvLeftHand.ColorBlink = 1;
        actor->HvLeftHand.sColors[SMC_A] = 1; // Deferred: the strike branch runs, the draw does not.
        RequireActor(actor->MotionInfo && actor->MotionInfo->State == CHRMOTION_STATE_SKILL, "Strike fixture is not in a skill");
        Priston::Render::projectedGeometry.Color_R = 7;
        Priston::Render::projectedGeometry.Color_G = 8;
        Priston::Render::projectedGeometry.Color_B = 9;
        actor->Draw();
        RequireActor(Priston::Render::projectedGeometry.Color_R == 7 && Priston::Render::projectedGeometry.Color_G == 8 &&
                Priston::Render::projectedGeometry.Color_B == 9,
            "A shield strike left its actor's tint on the colours the next actor starts from");
    }
    Priston::Render::projectedGeometry.Color_R = Priston::Render::projectedGeometry.Color_G =
        Priston::Render::projectedGeometry.Color_B = 0;
}

void InitialMotionOrder()
{
    auto body = std::make_shared<Priston::Assets::CharacterModel>(*ActorModel(2));
    auto head = std::make_shared<Priston::Assets::CharacterModel>(*ActorModel(3));
    body->skeletonKey = "body";
    head->skeletonKey = "head";
    body->metadata.MotionCount = 3;
    body->metadata.MotionInfo[0].State = CHRMOTION_STATE_RUN;
    for (unsigned i = 1; i != 3; ++i)
    {
        body->metadata.MotionInfo[i] = body->metadata.MotionInfo[0];
        body->metadata.MotionInfo[i].State = CHRMOTION_STATE_STAND;
        body->metadata.MotionInfo[i].StartFrame = i * 10;
    }
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    std::srand(41);
    std::rand(); // Body binding's first STAND choice.
    const int replacementAction = 1 + std::rand() % 2;
    const int afterReplacement = std::rand();
    std::srand(41);
    actor->SetModels(body, head);
    RequireActor(actor->action == replacementAction && std::rand() == afterReplacement &&
        actor->frame == unsigned(replacementAction * 10 * 160),
        "Queued model binding changed STAND selection, random consumption or frame units");
    RequireActor(actor->AnimDispMode == 1 && actor->PatDispMode == (DISP_MODE_PATMAIN | DISP_MODE_PATTALK),
        "Initial motion selection erased the speech display flag of a separate head");

    actor->Init();
    actor->OnStageField = -1;
    std::srand(41);
    std::rand();
    const int afterInitial = std::rand();
    std::srand(41);
    actor->SetModels(body, head, smCHAR::ModelLoadMode::Initial);
    RequireActor(actor->action == 0 && actor->frame == 0 && std::rand() == afterInitial &&
        actor->PatDispMode == (DISP_MODE_PATMAIN | DISP_MODE_PATTALK),
        "Fresh model loading must select STAND, then motion zero, then enable head and speech");

    // A newly supplied head must not become a fallback before the body is bound.
    body = std::make_shared<Priston::Assets::CharacterModel>(*body);
    body->metadata.MotionCount = 1;
    actor->Init();
    actor->OnStageField = -1;
    actor->SetModels(body, head);
    RequireActor(actor->MotionInfo == &body->metadata.MotionInfo[0],
        "Body initialization searched the new head before its original binding point");
    actor->SetModels(body, head);
    RequireActor(actor->MotionInfo == &head->metadata.MotionInfo[0],
        "Replacement discarded the previously bound head's motion fallback");
    actor->SetModels(body);
    RequireActor(actor->MotionInfo == &body->metadata.MotionInfo[0] && !actor->HeadModel,
        "Removing a fallback head retained a dangling motion record");
}

void LoadComposedCharacter()
{
    const auto previous = std::filesystem::current_path();
    const auto directory = previous / ("native-motion-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    RequireActor(std::filesystem::create_directory(directory), "Cannot create isolated motion fixtures");
    struct Cleanup
    {
        std::filesystem::path previous, directory;
        int debug;
        ~Cleanup()
        {
            smConfig.DebugMode = debug;
            std::error_code error;
            std::filesystem::current_path(previous, error);
            std::filesystem::remove_all(directory, error);
        }
    } cleanup{previous, directory, smConfig.DebugMode};
    std::filesystem::current_path(directory);
    smConfig.DebugMode = 1;
    const std::string scene = "*3DSMAX_ASCIIEXPORT 200\n*SCENE { *SCENE_LASTFRAME 30 }\n";
    const auto skeleton = [&](int start, bool animated) {
        return scene + "*GEOMOBJECT { *NODE_NAME \"Bip root\" " +
            (animated ? "*TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 " + std::to_string(start) +
                " 0 0 *CONTROL_POS_SAMPLE 4800 " + std::to_string(start + 10) + " 0 0 } }" : "") + " }\n";
    };
    { std::ofstream file("base.ase"); file << skeleton(0, false); }
    { std::ofstream file("first.ase"); file << skeleton(0, true); }
    { std::ofstream file("second.ase"); file << skeleton(20, true); }
    {
        std::ofstream file("body.ase");
        file << skeleton(1000, true) << R"ASE(
*GEOMOBJECT { *NODE_NAME "body"
 *MESH { *MESH_NUMVERTEX 3 *MESH_NUMFACES 1
  *MESH_VERTEX_LIST { *MESH_VERTEX 0 0 0 0 *MESH_VERTEX 1 1 0 0 *MESH_VERTEX 2 0 1 0 }
  *MESH_FACE_LIST { *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_MTLID 0 }
 }
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 0 "Bip root"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 1 "Bip root"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 2 "Bip root"
}
)ASE";
    }
    // Original CP949 INI tokens, independent of the source compiler's encoding.
    const char *motionFile = "*\xB5\xBF\xC0\xDB\xC6\xC4\xC0\xCF";
    const char *motionSource = "*\xB5\xBF\xC0\xDB\xB8\xF0\xC0\xBD";
    const char *modelFile = "*\xB8\xF0\xBE\xE7\xC6\xC4\xC0\xCF";
    const char *stand = "*\xBC\xAD\xC0\xD6\xB1\xE2\xB5\xBF\xC0\xDB";
    {
        std::ofstream file("actor.ini", std::ios::binary);
        file << modelFile << " body.ase\n" << motionFile << " merged.ase\n" << motionSource << " base.ase\n"
            << motionSource << " first.ase\n" << stand << "1 1 11\n"
            << motionSource << " second.ase\n" << stand << "2 1 11\n";
    }
    const auto check = [](const Priston::Assets::CharacterModel &character) {
        const auto &asset = character.model->Data();
        RequireActor(asset.sourceMotionRanges.size() == 3 && asset.sourceMotionRanges[0].y == 0 &&
            asset.sourceMotionRanges[2].x == 1 && asset.nodes.size() == 2 && asset.meshes.size() == 1,
            "INI composition lost source order, static duration, model geometry or external joint identity");
        bool first = false, second = false;
        for (unsigned i = 0; i < character.metadata.MotionCount; ++i)
        {
            const auto &motion = character.metadata.MotionInfo[i];
            first |= motion.MotionFrame == 2 && motion.StartFrame == 1 && motion.EndFrame == 11;
            second |= motion.MotionFrame == 3 && motion.StartFrame == 31 && motion.EndFrame == 41;
        }
        RequireActor(first && second, "INI source selector offset was omitted or applied more than once");
        smLib3d::Pose pose(character.model);
        pose.Evaluate(0, 1.5, false);
        std::vector<smLib3d::Vec3> positions;
        pose.Skin(0, positions);
        RequireActor(positions[0].x == 25, "Body export overrode the composed skeleton animation");
    };
    auto character = Priston::Assets::LoadCharacterModel("actor.ini");
    check(*character);
    RequireActor(std::filesystem::exists("merged.smb") && std::filesystem::exists("actor.inx"),
        "INI fallback did not publish the absent skeleton and index");
    character.reset();
    character = Priston::Assets::LoadCharacterModel("actor.ini");
    check(*character); // Existing INX reload must keep source-local frame numbers.
    character.reset();
    std::filesystem::remove("actor.inx");
    { std::ofstream file("first.ase"); file << "invalid source: the existing merged SMB must be used\n"; }
    character = Priston::Assets::LoadCharacterModel("actor.ini");
    check(*character);
}
}

bool SameWorld(const std::vector<smLib3d::Matrix> &a, const std::vector<smLib3d::Matrix> &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
        [](const smLib3d::Matrix &x, const smLib3d::Matrix &y) { return x.values == y.values; });
}

// EvaluateModels evaluates nothing for inputs it already shows; within its interval the held sampling follows the
// actor's root with the bits a full evaluation of the held ticks there gives; speech and a longer advance sample again.
void ShownPoseReuse()
{
    RequireActor(ActorAnimationInterval(100 * 100, true) == 0 && ActorAnimationInterval(600 * 600, true) == 160 &&
        ActorAnimationInterval(1100 * 1100, true) == 320 && ActorAnimationInterval(100 * 100, false) == 160 &&
        ActorAnimationInterval(600 * 600, false) == 320, "Animation intervals changed with distance or visibility");
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    actor->SetModels(ActorModel(2));
    actor->pX = 10 * fONE; actor->pY = 20 * fONE; actor->pZ = 30 * fONE;
    actor->frame = 2400;
    actor->EvaluateModels({}, 160);
    const auto shown = actor->BodyPose->Revision();
    actor->EvaluateModels({}, 160);
    RequireActor(actor->BodyPose->Revision() == shown, "Inputs already shown were evaluated again");

    actor->frame = 2500;
    actor->pX += 5 * fONE;
    actor->EvaluateModels({}, 160);
    const auto held = actor->BodyPose->World();
    RequireActor(actor->BodyPose->Revision() != shown && held[1](0, 3) == 17,
        "A held sampling did not follow the actor's root, or sampled again");
    actor->Shown = {};
    actor->frame = 2400;
    actor->EvaluateModels({});
    RequireActor(SameWorld(actor->BodyPose->World(), held),
        "A held sampling at a new root differs from a full evaluation of its ticks there");

    actor->frame = 2560;
    actor->EvaluateModels({}, 160);
    const auto advanced = actor->BodyPose->World();
    RequireActor(advanced[1](0, 3) != 17, "An advance of the whole interval kept the held sampling");
    actor->Shown = {};
    actor->EvaluateModels({});
    RequireActor(SameWorld(actor->BodyPose->World(), advanced), "A sampling after the interval differs from a full one");

    RequireActor(actor->AutoChangeTalkMotion(TALK_MOTION_FILE) == 1, "Talk metadata was not bound");
    actor->TalkFrame = 2400;
    actor->EvaluateModels({}, 160);
    actor->frame = 2600;
    actor->EvaluateModels({}, 160);
    const auto talking = actor->BodyPose->World();
    actor->Shown = {};
    actor->EvaluateModels({});
    RequireActor(SameWorld(actor->BodyPose->World(), talking) && talking[1](0, 3) != advanced[1](0, 3),
        "A speaking actor held its sampling");
}

std::vector<int> OccupiedSlots()
{
    std::vector<int> slots;
    for (int slot = Priston::Actors::ActorSlots::Next(0); slot < OTHER_PLAYER_MAX;
        slot = Priston::Actors::ActorSlots::Next(slot + 1))
        slots.push_back(slot);
    return slots;
}

// The other actors' occupied slots follow every change of their Flag (assignment, Init, Close, an actor copied in),
// lookups by serial find live actors through the cache and past a reused slot, and an actor's buffers copy with it.
void ActorSlotsFollowFlags()
{
    for (int slot = 0; slot < OTHER_PLAYER_MAX; ++slot)
        RequireActor(!chrOtherPlayer[slot].Flag, "Actor slot fixture requires an empty array");
    RequireActor(OccupiedSlots().empty() && Priston::Actors::ActorSlots::NextFree(0) == 0,
        "An empty array reported occupied slots");
    std::vector<int> expected;
    unsigned state = 7;
    for (int step = 0; step < 3000; ++step)
    {
        state = state * 1103515245u + 12345u;
        const int slot = static_cast<int>((state >> 8) % OTHER_PLAYER_MAX);
        smCHAR &actor = chrOtherPlayer[slot];
        switch ((state >> 20) % 4)
        {
        case 0: actor.Flag = TRUE; break;
        case 1: actor.Flag = FALSE; break;
        case 2: actor.Init(); break;
        default: actor.Flag = chrOtherPlayer[(slot * 7 + 3) % OTHER_PLAYER_MAX].Flag; break;
        }
    }
    for (int slot = 0; slot < OTHER_PLAYER_MAX; ++slot)
        if (chrOtherPlayer[slot].Flag) expected.push_back(slot);
    RequireActor(OccupiedSlots() == expected, "The occupied slots differ from the actors' Flags");
    int firstFree = 0;
    while (firstFree < OTHER_PLAYER_MAX && chrOtherPlayer[firstFree].Flag) ++firstFree;
    RequireActor(Priston::Actors::ActorSlots::NextFree(0) == firstFree, "The first free slot differs from the Flags");
    for (int slot = 0; slot < OTHER_PLAYER_MAX; ++slot) chrOtherPlayer[slot].Flag = FALSE;
    RequireActor(OccupiedSlots().empty(), "Clearing every Flag left occupied slots");

    chrOtherPlayer[40].Flag = TRUE;
    chrOtherPlayer[40].dwObjectSerial = 0x1234;
    RequireActor(FindAutoPlayer(0x1234) == &chrOtherPlayer[40] && FindAutoPlayer(0x1234) == &chrOtherPlayer[40],
        "A live actor was not found by its serial");
    chrOtherPlayer[40].dwObjectSerial = 0x5678;
    chrOtherPlayer[9].Flag = TRUE;
    chrOtherPlayer[9].dwObjectSerial = 0x1234;
    RequireActor(FindAutoPlayer(0x1234) == &chrOtherPlayer[9] && FindAutoPlayer(0x5678) == &chrOtherPlayer[40],
        "A serial's cached slot was taken after it changed hands");
    chrOtherPlayer[9].Close();
    RequireActor(!FindAutoPlayer(0x1234) && !OccupiedSlots().empty() && OccupiedSlots().front() == 40,
        "A closed actor was still found, or its slot stayed occupied");

    smCHAR &copyTarget = chrOtherPlayer[41];
    chrOtherPlayer[40].PlayBuff[3].frame = 77;
    chrOtherPlayer[40].srTransBuff[5] = 'x';
    copyTarget = chrOtherPlayer[40];
    chrOtherPlayer[40].PlayBuff[3].frame = 78;
    RequireActor(copyTarget.Flag && OccupiedSlots() == std::vector<int>{40, 41} && copyTarget.PlayBuff[3].frame == 77 &&
        copyTarget.srTransBuff[5] == 'x' && static_cast<smPLAYBUFF *>(copyTarget.PlayBuff) !=
        static_cast<smPLAYBUFF *>(chrOtherPlayer[40].PlayBuff), "An actor copied in shared its buffers or slot state");
    chrOtherPlayer[40].Close();
    copyTarget.Close();
    RequireActor(OccupiedSlots().empty(), "Closing the actors left occupied slots");
}

// Shield Strike's glow is emitted by the tick, once a tick, while a shown user holds the shield in the skill's motion.
void ShieldStrikeEmittedByTick()
{
    smLib3d::Asset source;
    source.nodes.resize(2);
    source.nodes[0].name = "root";
    source.nodes[1].name = "Bip-shield";
    source.nodes[1].parent = 0;
    source.nodes[1].local(1, 3) = 5;
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(source));
    model->durationTicks = 4800;
    model->metadata.MotionCount = 1;
    model->metadata.MotionInfo[0].State = CHRMOTION_STATE_SKILL;
    model->metadata.MotionInfo[0].EndFrame = 30;
    Priston::Render::EffectMaterialGroup group{16};
    auto *const previousGroup = smMaterialGroup;
    auto *const previousMaterials = smMaterial;
    smMaterialGroup = &group;
    smMaterial = group.smMaterial;
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    actor->SetModels(model);
    actor->HvLeftHand.Model = model;
    actor->smCharInfo.State = smCHAR_STATE_USER;
    actor->dwItemSetting = 0;
    actor->DisplayFlag = TRUE;
    actor->FlagShow = TRUE;
    actor->AttackSkil = SKILL_PLAY_SHIELD_STRIKE;
    const int before = ShieldStrikeTime;
    actor->EmitTickEffects();
    actor->EmitTickEffects();
    const bool emitted = ShieldStrikeTime == before + 2;
    actor->AttackSkil = SKILL_PLAY_SOUL_SUCKER;
    actor->EmitTickEffects();
    const bool otherSkill = ShieldStrikeTime == before + 2;
    actor->AttackSkil = SKILL_PLAY_SHIELD_STRIKE;
    actor->FlagShow = FALSE;
    actor->EmitTickEffects();
    const bool hidden = ShieldStrikeTime == before + 2;
    ShieldStrikeTime = before;
    actor->Close();
    smMaterial = previousMaterials;
    smMaterialGroup = previousGroup;
    RequireActor(emitted && otherSkill && hidden, "Shield Strike was not emitted once a tick, or was without its skill");
}

// The actors a frame shows evaluate across the job workers before drawing: each Draw then finds its pose shown, with
// the bits a serial evaluation gives.
void ParallelEvaluationMatchesDraw()
{
    smCHAR *previous = lpCurPlayer;
    lpCurPlayer = nullptr;
    smCHAR_SetCameraPosi(0, 0, 0, 0, 0, 0);
    const auto model = ActorModel(2);
    constexpr int count = 24;
    for (int index = 0; index < count; ++index)
    {
        smCHAR &actor = chrOtherPlayer[index];
        actor.Init();
        actor.Flag = TRUE;
        actor.DisplayFlag = TRUE;
        actor.OnStageField = -1;
        actor.SetModels(model);
        actor.pX = index * 300 * fONE; actor.pY = 20 * fONE; actor.pZ = 30 * fONE;
        actor.Angle.y = index * 64;
        actor.frame = 400 + index * 150;
    }
    EvaluateShownActors();
    for (int index = 0; index < count; ++index)
    {
        smCHAR &actor = chrOtherPlayer[index];
        const auto revision = actor.BodyPose->Revision();
        const auto shown = actor.BodyPose->World();
        const int distance = (actor.pX >> FLOATNS) * (actor.pX >> FLOATNS) + 20 * 20 + 30 * 30;
        actor.EvaluateModels(actor.ShownAngle(), actor.ShownAnimationInterval(distance));
        RequireActor(actor.BodyPose->Revision() == revision, "Draw evaluated a pose the parallel pass had shown");
        actor.Shown = {};
        actor.EvaluateModels(actor.ShownAngle());
        RequireActor(SameWorld(actor.BodyPose->World(), shown), "A parallel evaluation differs from a serial one");
        actor.Close();
        actor.Flag = 0;
    }
    lpCurPlayer = previous;
}

int RunActorModelTests()
{
    DeferredEquipmentPose();
    ShieldStrikeTintStaysOnTheActor();
    NpcSharedMotionState();
    InitialMotionOrder();
    LoadComposedCharacter();
    ShownPoseReuse();
    ParallelEvaluationMatchesDraw();
    ShieldStrikeEmittedByTick();
    ActorSlotsFollowFlags();
    const auto model = ActorModel(2);
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    actor->SetModels(model);
    actor->pX = 10 * fONE; actor->pY = 20 * fONE; actor->pZ = 30 * fONE;
    actor->frame = 2400;
    RequireActor(actor->AutoChangeTalkMotion(TALK_MOTION_FILE) == 1, "Talk metadata was not bound");
    actor->TalkFrame = 2400;
    actor->EvaluateModels({});
    RequireActor(actor->BodyPose->World()[1](0, 3) == 12 && actor->BodyPose->World()[2](2, 3) == 31,
        "Native body animation or named talk overlay changed units");
    const auto rendered = actor->BodyPose->World();
    smLib3d::Matrix socket;
    RequireActor(actor->GetNodeTransform("bip01 r hand", 0, {}, socket) &&
        socket(0, 3) == 10 && socket(1, 3) == 22 && socket(2, 3) == 30,
        "Attachment query did not evaluate its own frame in world coordinates");
    RequireActor(actor->BodyPose->World()[1].values == rendered[1].values &&
        actor->BodyPose->World()[2].values == rendered[2].values,
        "Historical effect query changed the rendered body or talk pose");
    RequireActor(!actor->GetNodeTransform("absent", 0, {}, socket), "Missing socket reported success");
    actor->pX += 5 * fONE;
    RequireActor(actor->GetNodeTransform("Bip01 R Hand", 0, {}, socket) && socket(0, 3) == 15,
        "Attachment query ignored a position change at the same animation frame");
    const POINT3D quarterTurn{0, ANGLE_90, 0};
    RequireActor(actor->GetNodeTransform("Bip01 R Hand", 2400, quarterTurn, socket) &&
        std::abs(socket(0, 3) - 15) < 1e-9 && std::abs(socket(2, 3) - 32) < 1e-9,
        "Attachment rotation changed the game facing convention");

    auto copy = std::make_unique<smCHAR>(*actor);
    actor->Close();
    RequireActor(copy->BodyModel == model && copy->MotionInfo == &model->metadata.MotionInfo[0] &&
        copy->TalkPose && !actor->BodyPose,
        "Actor copy or retirement invalidated shared model ownership");
    copy->pX = 0;
    copy->frame = 0;
    copy->TalkFrame = 0;
    copy->EvaluateModels({});
    RequireActor(copy->BodyPose->World()[1](0, 3) == 0 && copy->BodyPose->World()[2](2, 3) == 30,
        "Actor instance retained another instance's pose or a finished talk overlay");
    const auto *motion = copy->MotionInfo;
    RequireActor(!copy->ChangeMotion(-1) && !copy->ChangeMotion(1) && copy->MotionInfo == motion,
        "Invalid motion selection changed the active metadata pointer");
    RequireActor(!copy->AutoChangeTalkMotion(TALK_MOTION_FILE_MAX), "Invalid talk category accepted");
    copy->SetModels(ActorModel(9));
    RequireActor(copy->GetNodeTransform("Bip01 R Hand", 0, {}, socket) && socket(1, 3) == 29,
        "Model replacement retained an attachment pose from the previous skeleton");
    copy->Init();
    RequireActor(!copy->BodyModel && !copy->BodyPose && !copy->TalkPose && !copy->MotionInfo,
        "Actor initialization retained native model state");

    // Piercing selects its bone exactly at Time == 1 and retains that binding.
    // Replacing armor after activation must not silently rebind the effect.
    actor->SetModels(model);
    actor->pX = 10 * fONE; actor->pY = 20 * fONE; actor->pZ = 30 * fONE;
    actor->Angle.y = ANGLE_180;
    cASSAEFFECT effect;
    effect.pChar = actor.get();
    effect.CODE = SKILL_PIERCING;
    effect.CenterPosi = {111, 222, 333};
    sinAssaSkillEffectProcess(&effect);
    RequireActor(!effect.CharacterPose && effect.Obj == smLib3d::NoIndex && effect.CenterPosi.x == 111 &&
        effect.CenterPosi.y == 222 && effect.CenterPosi.z == 333,
        "Piercing selected or sampled a node before its activation tick");
    effect.Time = 1;
    sinAssaSkillEffectProcess(&effect);
    RequireActor(effect.CharacterPose && effect.Obj == 3 && effect.CenterPosi.y == 23 * fONE,
        "Piercing did not bind the authored node on its activation tick");
    actor->SetModels(ActorModel(9));
    actor->frame = 2400;
    effect.Time = 2;
    sinAssaSkillEffectProcess(&effect);
    RequireActor(&effect.CharacterPose->Source() == model->model.get() && effect.CenterPosi.x == 14 * fONE &&
        effect.CenterPosi.y == 23 * fONE && effect.CenterPosi.z == 30 * fONE,
        "Piercing rebound to a replacement model or stopped sampling the character clock");
    std::cout << "Native actor ownership, socket history, motion bounds and talk overlay passed.\n";
    return 0;
}
