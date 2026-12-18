#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "game/combat/damage.h"
#include "game/skills/CompanionSkills.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoEffectManager.h"
#include "presentation/effects/controllers/HoEffectView.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/actors/pets/LowLevelPetSystem.h"
#include "game/actors/pets/PCBangPetSystem.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <fstream>
#include <memory>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}

smMOTIONINFO ownerMotion{};

void PrepareCombat()
{
    ownerMotion.State = CHRMOTION_STATE_STAND;
    lpCurPlayer->MotionInfo = &ownerMotion;
    lpCurPlayer->OnStageField = -1;
    lpCurPlayer->Flag = TRUE;
    lpCurPlayer->FlagShow = TRUE;
    lpCurPlayer->pX = lpCurPlayer->pY = lpCurPlayer->pZ = 0;
    lpCurPlayer->smCharInfo.JOB_CODE = 0; // No inventory recalculation in this host.
    lpCurPlayer->smCharInfo.ClassClan = 0;
    lpCurPlayer->smCharInfo.Attack_Damage[0] = 10;
    lpCurPlayer->smCharInfo.Attack_Damage[1] = 20;
    sInven[0].ItemIndex = 1;
    cInvenTory.InvenItem[0].sItemInfo.Damage[0] = 10;
    cInvenTory.InvenItem[0].sItemInfo.Damage[1] = 20;
    auto &target = chrOtherPlayer[0];
    target.Flag = TRUE;
    target.DisplayFlag = TRUE;
    target.smCharInfo.State = smCHAR_STATE_ENEMY;
    target.smCharInfo.Brood = 0;
    target.smCharInfo.ClassClan = 0;
    target.smCharInfo.Life[0] = target.smCharInfo.Life[1] = 1000;
    target.pX = 20 * fONE;
    target.pY = target.pZ = 0;
    lpCurPlayer->chrAttackTarget = &target;
    dmAttackCount = 0;
}

void CheckFalconIsolation()
{
    Priston::Game::FalconTiming first, second;
    for (int tick = 0; tick < 41; ++tick)
        Require(!first.AdvanceGate(), "Falcon gate opened early");
    Require(first.AdvanceGate(), "Falcon gate did not retain its legacy threshold");
    Require(!second.AdvanceGate(), "Falcons share a gate counter");
    for (int tick = 0; tick < 120; ++tick) first.AdvanceHover();
    Require(first.hoverOffset == 3600 && second.hoverOffset == 0, "Falcons share hover state");
    for (int tick = 0; tick < 120; ++tick) first.AdvanceHover();
    Require(first.hoverOffset == 0 && first.hoverTicks == 0, "Falcon hover cycle changed");
    for (int tick = 0; tick < 9; ++tick)
        Require(!first.AdvanceReturn(tick == 0), "Falcon return completed early");
    Require(first.AdvanceReturn(false), "Falcon return delay changed");
    Require(!second.AdvanceReturn(true), "Falcons share return state");
}

void CheckHitMarker()
{
    Priston::Game::CompanionHitEvent hit;
    Require(!hit.Consume(339 * 160.f, 340 * 160.f, true), "Hit preceded its marker");
    Require(!hit.Consume(340 * 160.f, 340 * 160.f, false), "Missing target consumed hit");
    Require(hit.Consume(341 * 160.f, 340 * 160.f, true), "Crossed marker was missed");
    Require(!hit.Consume(342 * 160.f, 340 * 160.f, true), "Hit repeated within a cycle");
    hit.Reset();
    Require(hit.Consume(340 * 160.f, 340 * 160.f, true), "New cycle lost its hit");
}

void CheckMagneticSphere()
{
    PrepareCombat();
    HoEffectType_Magnetic_Sphere sphere;
    sphere.Init(lpCurPlayer, 30.f, 1.f);
    Require(sphere.IsLive(), "Missing mesh cancelled Magnetic Sphere");
    for (int tick = 0; tick < 70; ++tick) sphere.Main(1.f / 70.f);
    Require(dmAttackCount == 0, "Magnetic Sphere attack interval changed");
    for (int tick = 0; tick < 3; ++tick) sphere.Main(1.f / 70.f);
    Require(dmAttackCount == 1, "Missing mesh/particles suppressed or duplicated Magnetic Sphere attack");
    ownerMotion.State = CHRMOTION_STATE_DEAD;
    for (int tick = 0; tick < 150; ++tick) sphere.Main(1.f / 70.f);
    Require(!sphere.IsLive() && dmAttackCount == 1, "Magnetic Sphere attacked after owner death");

    PrepareCombat();
    HoEffectType_Magnetic_Sphere expired;
    expired.Init(lpCurPlayer, 1.f / 70.f, 0.f);
    expired.Main(1.f / 70.f);
    Require(!expired.IsLive() && dmAttackCount == 0, "Expired Magnetic Sphere emitted a final attack");
}

void CheckDancingSword()
{
    PrepareCombat();
    AssaSkill3DancingSword sword;
    sword.Start(lpCurPlayer, 0, 30, 1);
    for (int tick = 1; tick <= 349; ++tick)
    {
        sword.Time = tick;
        sword.Main();
    }
    Require(dmAttackCount == 0, "Dancing Sword attacked before its legacy tick");
    sword.Time = 350;
    sword.Main();
    Require(dmAttackCount == 1, "Missing mesh suppressed Dancing Sword attack");
    POINT3D camera{};
    sword.Draw(&camera, &camera); // Missing meshes must be safe in both paths.
    for (int tick = 351; tick <= 700; ++tick)
    {
        sword.Time = tick;
        sword.Main();
    }
    Require(dmAttackCount == 2, "Missing geometry left Dancing Sword stuck in its attack state");

    PrepareCombat();
    AssaSkill3DancingSword dying;
    dying.Start(lpCurPlayer, 0, 30, 1);
    dying.Time = 350;
    ownerMotion.State = CHRMOTION_STATE_DEAD;
    dying.Main();
    Require(dmAttackCount == 0, "Dancing Sword attacked before processing owner death");
}

void CheckBrokenEffectMesh()
{
    // Test both discovery-time loading and a later lookup of a registered asset.
    // No shipped model is changed: CTest runs this in its empty asset directory.
    std::ofstream("broken.smd", std::ios::binary | std::ios::trunc) << "invalid";
    const BOOL previousLoading = HoEffectResLoadingFlag;
    HoEffectResLoadingFlag = TRUE;
    char path[] = "broken.smd";
    LoadResFile(path, false);
    HoEffectResLoadingFlag = previousLoading;
    char name[] = "broken.ase";
    Require(!AssaSearchModel(name),
        "Corrupt effect mesh was accepted or dereferenced during loading");
    std::string mesh, skeleton;
    Require(AssaModelFiles(name, mesh, skeleton) && skeleton.empty(),
        "Native effect lookup lost a registered mesh symbol");
    Require(!HoEffectResManager::GetInstance()->GetResMesh(mesh, skeleton),
        "Corrupt registered mesh was accepted by the native effect owner");
    std::remove(path);
}

void CheckFalconController(const std::shared_ptr<const HoEffectResMesh> &resource)
{
    PrepareCombat();
    HoEffectPatFalcon falcon;
    falcon.SetSkillCode(SKILL_FALCON);
    Require(falcon.StartAni(0, 0, 0, 0, 0, 0, resource, lpCurPlayer, 0),
        "Falcon controller could not start");
    for (int tick = 0; tick < 41; ++tick) falcon.Main();
    Require(falcon.WorkState == FALCON_GATE_START && dmAttackCount == 0,
        "Falcon gate ended before its original tick");
    falcon.Main();
    Require(falcon.WorkState == FALCON_START, "Falcon gate did not complete");
    for (int tick = 0; tick < 100 && falcon.WorkState == FALCON_START; ++tick) falcon.Main();
    Require(falcon.WorkState == FALCON_KEEP_ON && dmAttackCount == 0,
        "Falcon did not finish its entry animation before attacking");
    ownerMotion.State = CHRMOTION_STATE_ATTACK;
    falcon.Main();
    Require(falcon.WorkState == FALCON_ATTACK && dmAttackCount == 1,
        "Native/missing Falcon geometry changed its combat request");
    falcon.Draw(0, 0, 0, 0, 0, 0);
    lpCurPlayer->HoSkillCode = 0;
    falcon.Main();
    Require(!falcon.GetState() && dmAttackCount == 1,
        "Cancelled Falcon retained its active state or attacked again");
    EffectMgr.Shutdown();
}

void CheckPetTiming(const std::shared_ptr<const HoEffectResMesh> &resource)
{
    PrepareCombat();
    sinChar = &lpCurPlayer->smCharInfo;
    sinChar->Life[1] = 200;
    sinChar->Level = 20;
    sinSetLife(50);
    HoPCBangPet healer;
    healer.SetIdle(lpCurPlayer, HoPCBangPet::Type::BurstD, resource, nullptr);
    healer.SetFsmState(HoPCBangPet::PCBang_FsmState::Skill);
    healer.FsmEventProcess(HoPCBangPet::PCBang_FsmStateEvent::EVENT_INIT);
    for (int tick = 0; tick < 59; ++tick) healer.Main();
    Require(sinGetLife() == 50, "PC-bang pet healed before frame 180");
    healer.Draw(0, 0, -100 * fONE, 0, 0, 0);
    healer.Main();
    Require(sinGetLife() == 70, "PC-bang pet resource migration changed its heal marker or amount");
    for (int tick = 60; tick < 100; ++tick) healer.Main();
    Require(sinGetLife() == 70 && healer.GetFsmState() == HoPCBangPet::PCBang_FsmState::Idle,
        "PC-bang pet repeated its heal or failed to exit at frame 200");

    // Remote pets run the same animation cycle without sending local damage.
    auto &remote = chrOtherPlayer[0];
    remote.Angle.y = 777;
    HoLowLevelPet pet;
    pet.SetIdle(&remote, HoLowLevelPet::Type::Terry, resource, nullptr);
    pet.SetFsmAttackState(lpCurPlayer);
    pet.SetFsmState(HoLowLevelPet::FsmState::Skill);
    pet.FsmEventProcess(HoLowLevelPet::FsmStateEvent::EVENT_INIT);
    const auto activeShots = [] {
        return std::count_if(std::begin(cAssaEffect), std::end(cAssaEffect),
            [](const cASSAEFFECT *effect) { return effect != nullptr; });
    };
    const auto initialShots = activeShots();
    for (int tick = 0; tick < 29; ++tick) pet.Main();
    Require(activeShots() == initialShots, "Low-level pet emitted before frame 270");
    pet.Main();
    Require(activeShots() == initialShots + 1, "Low-level pet lost its frame-270 projectile");
    for (int tick = 30; tick < 59; ++tick) pet.Main();
    Require(pet.GetFsmState() == HoLowLevelPet::FsmState::Skill, "Low-level pet exited its skill early");
    pet.Draw(0, 0, -100 * fONE, 0, 0, 0);
    pet.Main();
    Require(pet.GetFsmState() == HoLowLevelPet::FsmState::Idle && activeShots() == initialShots + 1,
        "Low-level pet repeated its projectile or lost its frame-300 transition");
    for (auto *&effect : cAssaEffect)
    {
        delete effect;
        effect = nullptr;
    }
}

void CheckEffectPoseSampling(const std::shared_ptr<const HoEffectResMesh> &animatedResource)
{
    for (bool animated : {false, true})
    {
        auto data = animatedResource->model->Data();
        if (!animated) data.animations.clear();
        auto resource = std::make_shared<HoEffectResMesh>();
        resource->model = std::make_shared<const smLib3d::Model>(std::move(data));
        cASSAEFFECT effect;
        effect.SetMesh(resource, Priston::Render::BlendMode::Alpha);
        effect.Time = 17;
        effect.AniCount = 23;
        smLib3d::Pose expected(resource->model), viewPose(resource->model);
        if (!animated)
        {
            // Static effects retain instance-local constraints when their root changes.
            smLib3d::Matrix constrained;
            constrained(0, 3) = -9;
            constrained(1, 1) = 1.5;
            for (auto *pose : {&expected, &viewPose, &*effect.MeshPose})
                pose->SetNodeWorldTransform(0, constrained);
        }
        SMeshRenderInfo info;
        info.m_Mesh = resource.get();
        info.m_Pose = &viewPose;
        info.m_Color = color4(200, 150, 100, 80);
        for (int frame : {-160, 0, 1200, 4800, 4960})
        {
            const POINT3D position{-544 + frame, 3 * fONE, 400 * fONE};
            const POINT3D angle{ANGLE_45, frame & ANGCLIP, ANGLE_90};
            const auto root = Priston::Render::BuildModelTransform(position, angle);
            expected.SetRootTransform(root);
            if (animated) expected.Evaluate(0, frame / 4800.0, false);
            effect.UpdateMeshPose(frame, position, angle);
            info.m_Pos = point3(position.x / 256.f, position.y / 256.f, position.z / 256.f);
            info.m_Angle = point3(float(angle.x), float(angle.y), float(angle.z));
            info.m_iCurrentFrame = frame;
            auto &geometry = Priston::Render::projectedGeometry;
            const int oldColors[] = {geometry.Color_R, geometry.Color_G, geometry.Color_B, geometry.Color_A};
            Require(HoEffectView::UpdateMesh(&info, 0, 0, 0, 0, 0, 0), "Effect view rejected a valid pose");
            for (const auto *pose : {&viewPose, &*effect.MeshPose})
                for (std::size_t node = 0; node < expected.World().size(); ++node)
                    Require(pose->World()[node].values == expected.World()[node].values &&
                        pose->SkinMatrices()[node].values == expected.SkinMatrices()[node].values &&
                        pose->InverseSkinMatrices()[node].values == expected.InverseSkinMatrices()[node].values,
                        "Effect sampling changed placement, animation time or retained static constraints");
            Require(effect.Time == 17 && effect.AniCount == 23 && info.m_iCurrentFrame == frame &&
                geometry.Color_R == oldColors[0] && geometry.Color_G == oldColors[1] &&
                geometry.Color_B == oldColors[2] && geometry.Color_A == oldColors[3],
                "Effect pose preparation advanced its clock or leaked view tint");
        }
    }
}

void CheckEffectDepthSorting()
{
    Require(sinSortEffectDepth(nullptr, -1) == TRUE && sinSortEffectDepth(nullptr, 0) == TRUE,
        "Empty/single-entry sort changed its no-access contract");
    for (int count : {0, 1, 2, 32, 64, 65, 127, 256, 1000, 5000})
        for (int pattern = 0; pattern < 7; ++pattern)
        {
            std::vector<sinEFFECT_ZDEPTH> entries;
            std::uint32_t random = 903;
            for (int i = 0; i < count; ++i)
            {
                random = random * 1664525u + 1013904223u;
                int depth = static_cast<int>(random & 0x7fffffffu);
                if (i & 1) depth = -depth;
                if (pattern == 1) depth = i;
                if (pattern == 2) depth = count - i;
                if (pattern == 3) depth = 42;
                if (pattern == 4) depth = i % 5 - 2;
                if (pattern == 5) depth = i % 2 ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
                if (pattern == 6) depth = static_cast<int>(random & 255u) << 16;
                // IDs deliberately do not represent input order, and can repeat.
                entries.push_back({(count - i) % 71, depth});
            }
            auto expected = entries;
            std::stable_sort(expected.begin(), expected.end(), [](const auto &a, const auto &b) {
                return a.ZDepth > b.ZDepth;
            });
            entries.push_back({-99, -12345});
            sinSortEffectDepth(entries.data(), count - 1);
            for (int i = 0; i < count; ++i)
                Require(entries[i].Index == expected[i].Index && entries[i].ZDepth == expected[i].ZDepth,
                    "Effect depth sorting changed signed order or tie stability");
            Require(entries.back().Index == -99 && entries.back().ZDepth == -12345,
                "Effect depth sort wrote beyond the occupied range");
        }
}

// Slots from `processed` onward (a full pool's overflow slot) must never draw.
template<class Effect, std::size_t Capacity>
void CheckEffectDrawQueue(Effect *(&pool)[Capacity], void (*draw)(POINT3D *, POINT3D *),
    std::size_t processed = Capacity)
{
    struct RecordingEffect final : Effect
    {
        std::vector<int> &calls;
        explicit RecordingEffect(std::vector<int> &output) : calls(output) {}
        void Draw(POINT3D *, POINT3D *) override { calls.push_back(this->Index); }
    };
    for (auto *effect : pool)
        Require(!effect, "Sorted queue fixture requires an empty effect pool");
    std::vector<int> calls;
    std::vector<std::unique_ptr<RecordingEffect>> effects;
    calls.reserve(Capacity);
    effects.reserve(Capacity);
    auto hiddenOwner = std::make_unique<smCHAR>();
    hiddenOwner->FlagShow = 0;
    POINT3D camera{321, -512, 201}, angle{31, 256, 19};
    auto &geometry = Priston::Render::projectedGeometry;
    geometry.SetCameraPosi(0, 0, 0, 0, 0, 0);
    const auto initialCamera = geometry.mCamera;
    draw(&camera, &angle);
    Require(calls.empty() && geometry.CameraPosiX == 0 &&
        std::memcmp(&initialCamera, &geometry.mCamera, sizeof(initialCamera)) == 0,
        "Empty effect queue changed the camera");
    for (int i = 0; i < Capacity; ++i)
    {
        auto effect = std::make_unique<RecordingEffect>(calls);
        effect->Index = i;
        effect->Time = i % 11 == 0 ? -1 : 17;
        effect->Bone = i % 13 == 0;
        effect->pChar = i % 17 == 0 ? hiddenOwner.get() : nullptr;
        // Repeated positions exercise depth ties; some positions lie behind the view.
        effect->Posi = {0, 0, (i % 23 - 11) * fONE};
        if (i % 7 != 0 || i >= static_cast<int>(processed)) pool[i] = effect.get();
        effects.push_back(std::move(effect));
    }
    for (bool masked : {false, true})
    {
        geometry.CameraPosiMask = masked;
        geometry.SetCameraPosi(camera.x, camera.y, camera.z, angle.x, angle.y, angle.z);
        std::vector<sinEFFECT_ZDEPTH> expected;
        for (int i = 0; i < static_cast<int>(processed); ++i)
            if (auto *effect = pool[i]; effect && !effect->Bone && effect->Time > 0)
                expected.push_back({i, geometry.GetDepthZ(effect->Posi.x, effect->Posi.y, effect->Posi.z)});
        std::stable_sort(expected.begin(), expected.end(), [](const auto &a, const auto &b) {
            return a.ZDepth > b.ZDepth;
        });
        std::vector<int> expectedCalls;
        for (const auto &entry : expected)
            if (!pool[entry.Index]->pChar) expectedCalls.push_back(entry.Index);
        for (int repeat = 0; repeat < 2; ++repeat)
        {
            calls.clear();
            draw(&camera, &angle);
            Require(calls == expectedCalls, "Effect draw ordering, ties, filtering or queue reset changed");
        }
        for (int i = 0; i < Capacity; ++i)
            Require(effects[i]->Time == (i % 11 == 0 ? -1 : 17), "Drawing advanced an effect clock");
    }
    geometry.CameraPosiMask = false;
    for (auto *&effect : pool) effect = nullptr;
}

// A full pool hands out its unvisited overflow slot; a replaced occupant and
// held effects stay allocated until released or the pool resets.
void CheckAssaPoolOverflow()
{
    for (auto *effect : cAssaEffect)
        Require(!effect, "Overflow fixture requires an empty effect pool");
    std::vector<std::unique_ptr<cASSAEFFECT>> occupants;
    for (int i = 0; i < cASSAEFFECT_MAX; ++i)
    {
        occupants.push_back(std::make_unique<cASSAEFFECT>());
        cAssaEffect[i] = occupants.back().get();
    }
    cAssaEffectEnd = cASSAEFFECT_MAX;
    Require(GetAssaEffect() == cASSAEFFECT_MAX && !cAssaEffect[cASSAEFFECT_MAX],
        "A full effect pool did not hand out its overflow slot");
    auto *overflow = new cASSAEFFECT;
    cAssaEffect[cASSAEFFECT_MAX] = overflow;
    AssaHoldEffect(overflow);
    Require(GetAssaEffect() == cASSAEFFECT_MAX && !cAssaEffect[cASSAEFFECT_MAX] && overflow->Holders == 1,
        "A replaced overflow effect was not retained for its holders");
    AssaReleaseEffect(overflow);
    auto *held = new cASSAEFFECT;
    AssaHoldEffect(held);
    AssaRetireEffect(held);
    Require(held->Retired && held->Holders == 1, "A held effect was deleted when it left the pool");
    held->Time = held->Max_Time;
    AssaReleaseEffect(held);
    for (int i = 0; i < cASSAEFFECT_MAX; ++i) cAssaEffect[i] = nullptr;
    cAssaEffectEnd = 0;
}

void CheckSinDrawQueue()
{
    for (const auto &effect : sinEffect)
        Require(effect.State == SIN_EFFECT_DEAD, "SinEffect draw fixture requires an empty pool");
    auto &geometry = Priston::Render::projectedGeometry;
    const auto draw = [&] {
        geometry.Init();
        sinDrawEffect(0, 0, 0, 0, 0, 0);
        for (const auto &entry : sinEffect_ZDepth)
            Require(entry.Index == 0, "SinEffect retained an occupied depth entry after drawing");
    };
    draw();
    Require(geometry.nRendVertex == 0, "Empty SinEffect queue generated geometry");

    auto &last = sinEffect[SIN_MAX_EFFECT - 1];
    last.State = SIN_EFFECT_ALIVE;
    last.LifeTime = 17;
    last.sinFace = sinSetFace(0, 0, 0, 200 * fONE, 2 * fONE, 2 * fONE, 255, 255, 255, 255);
    // A dead slot must not determine the rendering kind of the sorted effect.
    sinEffect[0].MeshFlag = 1;
    draw();
    Require(geometry.nRendVertex == 4 && last.LifeTime == 17,
        "SinEffect chose an unsorted slot's kind or advanced the effect lifetime");
    sinEffect[0] = {};
    last.MeshFlag = 1;
    last.Mesh = sinCreateEffectQuad(fONE, fONE, 0);
    last.ObjectPosi = {0, 0, 300 * fONE};
    draw();
    Require(geometry.nRendVertex == 0 && last.LifeTime == 17,
        "A sparse procedural SinEffect mesh was rendered as a billboard");
    last = {};

    for (int i = 0; i < SIN_MAX_EFFECT; ++i)
    {
        auto &effect = sinEffect[i];
        effect.State = SIN_EFFECT_ALIVE;
        effect.LifeTime = 17;
        effect.sinFace = sinSetFace(0, (i % 3) * fONE, 0, (200 + i % 11) * fONE,
            2 * fONE, 2 * fONE, 255, 255, 255, 255);
    }
    // The greatest pool index at the nearest depth must draw last, including ties.
    const int nearestSlot = ((SIN_MAX_EFFECT - 1) / 11) * 11;
    for (int repeat = 0; repeat < 2; ++repeat)
    {
        draw();
        Require(geometry.nRendVertex == 4 &&
            geometry.VertexAt(0).tx == (nearestSlot % 3) * fONE - fONE &&
            geometry.VertexAt(0).tz == (200 - 24) * fONE,
            "SinEffect full queue changed depth order, ties or reset behavior");
    }
    for (auto &effect : sinEffect)
    {
        Require(effect.LifeTime == 17, "SinEffect drawing advanced simulation");
        effect = {};
    }
}

void CheckProceduralEffectQueues()
{
    // Exercise the public factory, expiry and draw paths without a graphics
    // device. The final billboard's generated vertices identify the last draw.
    Require(AnimDataMgr.SequenceDataBufferCount == 0, "Ho animation fixture is not isolated");
    struct Fixture
    {
        Priston::Render::EffectMaterialGroup group{1};
        Priston::Render::EffectMaterialGroup *oldGroup = smMaterialGroup;
        Priston::Render::EffectMaterial *oldMaterial = smMaterial;
        Priston::Render::EffectMaterial *oldRenderMaterial = Priston::Render::projectedGeometry.smRendMaterial;
        int oldMaterialCount = Priston::Render::projectedGeometry.nMaterial;
        Fixture()
        {
            group.MaterialCount = 1;
            smMaterialGroup = &group;
            smMaterial = group.smMaterial;
            // The initialized image entry refers to material zero. Rendering
            // geometry does not require a resident texture in this host.
            AnimDataMgr.Init();
            auto &sequence = AnimDataMgr.SequenceDataBuffer[0];
            std::strcpy(sequence.IniName, "Blood1.ini");
            sequence.DataFileIndex = 0;
            sequence.StartBlendValue = 255;
            sequence.BlendType = 1;
            sequence.AnimFrameCount = 1;
            sequence.AnimFrame = new hoAnimFrame[1]{};
            sequence.AnimFrame[0].Delay = 1;
            sequence.AnimFrame[0].AlphaValue = 255;
            AnimDataMgr.SequenceDataBufferCount = 1;
        }
        ~Fixture()
        {
            AnimDataMgr.Init();
            auto &geometry = Priston::Render::projectedGeometry;
            geometry.Init();
            geometry.smRendMaterial = oldRenderMaterial;
            geometry.nMaterial = oldMaterialCount;
            smMaterial = oldMaterial;
            smMaterialGroup = oldGroup;
        }
    } fixture;
    auto manager = std::make_unique<HoEffectMgr>();
    auto &geometry = Priston::Render::projectedGeometry;
    geometry.CameraPosiMask = false;
    SetDxProjection(0.8f, 800, 600, 16.f, 1600.f);
    CheckSinDrawQueue();
    const auto draw = [&] {
        geometry.Init();
        geometry.SetCameraPosi(0, 0, 0, 0, 0, 0);
        manager->Draw(0, 0, 0, 0, 0, 0);
    };
    const auto expectLast = [&](int x, int z) {
        Require(geometry.nRendVertex == 4 && geometry.VertexAt(0).tx == x &&
            geometry.VertexAt(0).tz == z - 24 * fONE,
            "Ho sorted queue skipped a live slot or changed back-to-front/tie order");
    };
    draw();
    Require(geometry.nRendVertex == 0, "Empty Ho queue generated geometry");
    Require(manager->Start(0, 0, 300 * fONE, EFFECT_DAMAGE1), "Cannot start expiring Ho effect");
    Require(manager->Start(0, 0, 400 * fONE, EFFECT_DAMAGE1), "Cannot start second expiring Ho effect");
    manager->Main();
    Require(manager->Start(fONE, 0, 200 * fONE, EFFECT_DAMAGE1), "Cannot start surviving Ho effect");
    manager->Main(); // Two slots expire; the sole survivor lies beyond the old count+1 prefix.
    draw();
    expectLast(fONE, 200 * fONE);
    draw();
    expectLast(fONE, 200 * fONE);
    manager->Main();
    draw();
    Require(geometry.nRendVertex == 0, "Drawing changed Ho effect expiry or retained a stale slot");

    for (int i = 0; i < MAX_EFFECTOBJECT_BUFFER; ++i)
        Require(manager->Start((i % 3) * fONE, 0,
            (200 + MAX_EFFECTOBJECT_BUFFER - i) * fONE, EFFECT_DAMAGE1), "Ho queue lost capacity");
    Require(!manager->Start(0, 0, 100 * fONE, EFFECT_DAMAGE1), "Ho queue exceeded its capacity");
    draw();
    expectLast(((MAX_EFFECTOBJECT_BUFFER - 1) % 3) * fONE, 201 * fONE);
    manager->Shutdown();
    for (int i = 0; i < 3; ++i)
        Require(manager->Start(i * fONE, 0, 200 * fONE, EFFECT_DAMAGE1), "Cannot start tied Ho effects");
    draw();
    expectLast(2 * fONE, 200 * fONE);
}

void CheckEffectMeshInstances()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.nodes[0].name = "Bip01";
    smLib3d::AnimationClip clip;
    clip.duration = 1;
    smLib3d::NodeTrack track;
    track.node = 0;
    track.end = 1;
    track.translations = {{0, {0, 0, 0}}, {1, {2, 0, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(track)));
    asset.animations.push_back(std::move(clip));
    asset.materials.resize(2);
    asset.materials[0].model = smLib3d::MaterialModel::MetallicRoughness;
    asset.materials[1].model = smLib3d::MaterialModel::Priston;
    smLib3d::Mesh mesh;
    mesh.node = 0;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.normals.resize(3, {0, 0, 1});
    mesh.tangents.resize(3, {1, 0, 0, 1});
    mesh.indices = {0, 1, 2};
    mesh.primitives.push_back({0, 3, 0});
    asset.meshes.push_back(mesh);
    mesh.primitives[0].material = 1;
    asset.meshes.push_back(std::move(mesh));
    const char *file = "effect-instances.smd";
    struct RemoveFile { const char *path; ~RemoveFile() { std::remove(path); } } cleanup{file};
    smLib3d::Save(file, asset);
    const BOOL previousLoading = HoEffectResLoadingFlag;
    HoEffectResLoadingFlag = TRUE;
    char search[] = "effect-instances.smd";
    LoadResFile(search, false);
    HoEffectResLoadingFlag = previousLoading;
    const auto resource = AssaSearchModel("effect-instances.ase");
    Require(resource != nullptr, "Native effect fixture failed to load");
    CheckEffectPoseSampling(resource);
    const auto &prepared = resource->model->Data();
    Require(prepared.meshes[0].normals.size() == 3 && prepared.meshes[0].tangents.size() == 3,
        "Priston effect lighting discarded a native PBR mesh's normal/tangent data");
    Require(prepared.meshes[1].normals.empty() && prepared.meshes[1].colors[0].x == static_cast<float>(208.0 / 255.0),
        "Priston effect lost its zero-normal brightness policy");
    const auto authored = HoEffectResManager::GetInstance()->GetResMesh(file, {}, HoEffectMeshMaterial::Authored);
    const auto authoredNormals = HoEffectResManager::GetInstance()->GetResMesh(file, {},
        HoEffectMeshMaterial::Authored, HoEffectMeshShading::Authored);
    Require(authoredNormals && authoredNormals != authored &&
        authoredNormals->model->Data().meshes[1].normals.size() == 3 &&
        authoredNormals->model->Data().meshes[1].tangents.size() == 3 &&
        authoredNormals->model->Data().meshes[1].colors.empty(),
        "SinBaram authored normals reused the zero-normal resource variant");
    cSINEFFECT2 original{};
    original.SetMesh(authoredNormals);
    auto copied = original;
    copied.MeshPose->Evaluate(0, 0.5, false);
    Require(original.MeshPose->World()[0](0, 3) == 0 && copied.MeshPose->World()[0](0, 3) == 1,
        "Copying a SinBaram effect shared mutable animation state");
    original = {};
    Require(copied.MeshPose && copied.Mesh == authoredNormals && !original.Mesh && !original.MeshPose,
        "Resetting a SinBaram slot invalidated a copied effect or retained its model");
    for (const auto &effect : cSinEffect2)
        Require(!effect.Flag, "SinEffect2 draw fixture requires an empty pool");
    for (int slot : {3, 4, SIN_MAX_EFFECT2 - 1})
    {
        cSinEffect2[slot] = copied;
        cSinEffect2[slot].Flag = 1;
        cSinEffect2[slot].Time = 17;
        cSinEffect2[slot].AniCount = 30;
    }
    cSinEffect2[3].BoneFlag = 1;
    cSinEffect2[4].Time = 0;
    sinDrawEffect2(0, 0, 0, 0, 0, 0);
    Require(cSinEffect2[SIN_MAX_EFFECT2 - 1].MeshPose->World()[0](0, 3) == 2 &&
        cSinEffect2[3].MeshPose->World()[0](0, 3) == 1 &&
        cSinEffect2[4].MeshPose->World()[0](0, 3) == 1 &&
        cSinEffect2[SIN_MAX_EFFECT2 - 1].Time == 17,
        "SinEffect2 dense queue omitted the last slot, sampled a gated pose or advanced time");
    for (int slot : {3, 4, SIN_MAX_EFFECT2 - 1}) cSinEffect2[slot] = {};
    const auto firstLamp = HoEffectResManager::GetInstance()->GetResMesh(file, {}, HoEffectMeshMaterial::FirstLamp);
    const auto shadow = HoEffectResManager::GetInstance()->GetResMesh(file, {}, HoEffectMeshMaterial::Shadow);
    Require(authored && firstLamp && shadow &&
        authored->model->Data().materials[0].blend == smLib3d::BlendMode::Opaque &&
        firstLamp->model->Data().materials[0].blend == smLib3d::BlendMode::Lamp &&
        firstLamp->model->Data().materials[1].blend == smLib3d::BlendMode::Opaque &&
        shadow->model->Data().materials[1].blend == smLib3d::BlendMode::Shadow &&
        shadow->model->Data().materials[1].emissive.x == 1 &&
        resource->model->Data().materials[1].blend == smLib3d::BlendMode::Lamp,
        "HoEffect material preparation leaked between resources or changed its material selection");
    cASSAMESH first, second;
    first.SetMesh(resource, Priston::Render::BlendMode::Alpha);
    second.SetMesh(resource, Priston::Render::BlendMode::Additive);
    first.Posi.x = 10 * fONE;
    first.AniCount = 30;
    first.Color = {-20, -30, -40, -50};
    Priston::Render::projectedGeometry.Color_R = 1;
    Priston::Render::projectedGeometry.Color_G = 2;
    Priston::Render::projectedGeometry.Color_B = 3;
    Priston::Render::projectedGeometry.Color_A = 4;
    POINT3D camera{};
    first.Draw(&camera, &camera);
    second.Draw(&camera, &camera);
    Require(first.MeshPose->World()[0](0, 3) == 12 && second.MeshPose->World()[0](0, 3) == 0,
        "Assa instances share animation/placement state");
    Require(first.MeshBlend == Priston::Render::BlendMode::Alpha &&
        second.MeshBlend == Priston::Render::BlendMode::Additive,
        "Assa instances share blend state");
    Require(Priston::Render::projectedGeometry.Color_R == 1 && Priston::Render::projectedGeometry.Color_G == 2 &&
        Priston::Render::projectedGeometry.Color_B == 3 && Priston::Render::projectedGeometry.Color_A == 4,
        "Native Assa mesh draw leaked its tint");
    first.SetMesh({}, Priston::Render::BlendMode::Additive);
    Require(!first.MeshPose && second.MeshPose && second.Mesh == resource,
        "Replacing an Assa resource invalidated another instance");
    CloseAssaRes();
    Require(!AssaSearchModel("effect-instances.ase") && second.MeshPose->World()[0](0, 3) == 0,
        "Closing the alias registry retained aliases or invalidated a live effect");
    LoadResFile(search, false);
    Require(AssaSearchModel("EFFECT-INSTANCES.ASE") == resource,
        "Reloading aliases changed case-insensitive lookup or duplicated the shared resource");

    // b_ aliases bind the same file in geometry and skeleton roles.
    const char *boneFile = "b_effect-alias.smd";
    RemoveFile boneCleanup{boneFile};
    smLib3d::Save(boneFile, asset);
    HoEffectResLoadingFlag = FALSE;
    char boneSearch[] = "b_effect-alias.smd";
    LoadResFile(boneSearch, false);
    HoEffectResLoadingFlag = previousLoading;
    std::string geometry, skeleton;
    Require(AssaModelFiles("effect-alias.ase", geometry, skeleton) &&
        geometry == "b_effect-alias.ase" && skeleton == geometry,
        "Bone discovery changed the effect's geometry/skeleton alias");

    // Names beyond the former 64-byte registry fields register whole.
    const std::string longAlias(150, 'x');
    const std::string longFile = "b_" + longAlias + ".smd";
    RemoveFile longCleanup{longFile.c_str()};
    smLib3d::Save(longFile, asset);
    HoEffectResLoadingFlag = FALSE;
    LoadResFile(longFile, false);
    HoEffectResLoadingFlag = previousLoading;
    Require(AssaModelFiles((longAlias + ".ase").c_str(), geometry, skeleton) &&
        geometry == "b_" + longAlias + ".ase" && skeleton == geometry,
        "A long effect file name overflowed or lost its registry alias");
    CloseAssaRes();
    Priston::Render::projectedGeometry.Color_R = Priston::Render::projectedGeometry.Color_G = Priston::Render::projectedGeometry.Color_B = Priston::Render::projectedGeometry.Color_A = 0;

    CheckFalconController(resource);
    CheckFalconController({});
    CheckPetTiming(authoredNormals);
    CheckPetTiming({});
}

void CheckMuspell()
{
    PrepareCombat();
    HoEffectType_MusPel muspell;
    muspell.Init(lpCurPlayer, 60.f, 1.f, MuspellCompanion);
    Require(muspell.IsLive(), "Missing mesh cancelled Muspell");
    for (int tick = 0; tick < 2000 && dmAttackCount == 0; ++tick)
        muspell.Main(1.f / 70.f);
    Require(dmAttackCount == 1, "Missing mesh/skeleton suppressed Muspell attack");
    for (int tick = 0; tick < 20; ++tick) muspell.Main(1.f / 70.f);
    Require(dmAttackCount == 1, "Muspell sent duplicate hits in one attack cycle");
    ownerMotion.State = CHRMOTION_STATE_DEAD;
    for (int tick = 0; tick < 700; ++tick) muspell.Main(1.f / 70.f);
    Require(!muspell.IsLive() && dmAttackCount == 1, "Muspell attacked after owner death");
}

void CheckShieldBuffs()
{
    PrepareCombat();
    sinChar = &lpCurPlayer->smCharInfo;
    sinChar->Life[1] = 100;
    sinSetLife(100);
    const DWORD codes[] = {SKILL_SPARK_SHIELD, SKILL_EXTREME_SHIELD};
    for (int first = 0; first < 2; ++first)
    {
        std::fill(std::begin(ContinueSkill), std::end(ContinueSkill), sSKILL{});
        sSKILL firstSkill{};
        firstSkill.CODE = codes[first];
        firstSkill.Point = 2;
        Require(ContinueSkillUse(&firstSkill, 110) == 1, "First shield was not activated");
        ContinueSkill[0].CheckTime = 140;
        sSKILL secondSkill{};
        secondSkill.CODE = codes[1 - first];
        secondSkill.Point = 10;
        SwitchSkill(&secondSkill);
        Require(!ContinueSkill[0].Flag && !ContinueSkill[0].CheckTime && !ContinueSkill[0].UseTime,
                "Casting a shield did not cancel the incompatible shield");
        Require(ContinueSkillUse(&secondSkill, 210) == 1, "Cancelled shield slot was not reused");
        Require(CheckContinueSkillUse(&firstSkill) && !CheckContinueSkillUse(&secondSkill),
                "Shield replacement left an incorrect active skill");
        ContinueSkill[0].CheckTime = 210 * 70;
        CheckContinueSkill();
        Require(!ContinueSkill[0].Flag && !ContinueSkill[1].Flag,
                "Replacement shield did not expire independently");
    }
    std::fill(std::begin(ContinueSkill), std::end(ContinueSkill), sSKILL{});
}

void CheckSparkShieldEffectIsolation()
{
    PrepareCombat();
    g_NewParticleMgr.Init();
    char script[] = R"(particlesystem "Shield" 1.0 {
      position = XYZ(0,0,0)
      eventsequence "Light" {
        numparticles = 2
        emitrate = 1
        lifetime = 1000
        initial size = 40
        initial color = RGBA(50,200,200,120)
      }
    })";
    char name[] = "Skill3MechanicianSparkShield1";
    Require(g_NewParticleResMgr.AddScript(script, name) != nullptr, "Cannot create shield test particles");
    smLib3d::Asset skeleton;
    skeleton.nodes.resize(1);
    skeleton.nodes[0].name = "Bip01 L Hand";
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    ContinueSkill[0] = {};
    ContinueSkill[0].Flag = TRUE;
    ContinueSkill[0].CODE = SKILL_EXTREME_SHIELD;
    auto remote = std::make_unique<smCHAR>();
    for (smCHAR* actor : {lpCurPlayer, remote.get()})
    {
        g_NewParticleMgr.Init();
        actor->Flag = actor->FlagShow = TRUE;
        actor->OnStageField = -1;
        actor->MotionInfo = &ownerMotion;
        actor->SetModels(model);
        actor->MotionInfo = &ownerMotion;
        actor->HvLeftHand.dwItemCode = sinDS1 | sin01;
        actor->dwDispAppSkill = SKILL_APPMASK_SPARK_SHIELD;
        AssaSkill3SparkShield effect;
        effect.Start(actor, 30);
        Require(g_NewParticleMgr.RunningCount() == 1, "Shield particle did not start");
        effect.Time = 100;
        effect.Main();
        Require(effect.Time == 100, "Local Extreme Shield stopped an active Spark Shield effect");
        actor->dwDispAppSkill = 0;
        effect.Main();
        Require(effect.Time == effect.Max_Time - 140, "Inactive Spark Shield kept its particles");
        actor->BodyPose.reset();
        actor->BodyModel.reset();
        actor->MotionInfo = nullptr;
        g_NewParticleMgr.Init();
    }
    ContinueSkill[0] = {};
    g_NewParticleMgr.Init();
}
}

int RunAnimationSkillTests();
int RunShopPurchaseTests();
int RunParticleResourceTests();
int RunParticleLifetimeTests();
int RunSkillCastVisualTests();
int RunActorInterpolationTests();
int RunRemotePlaybackTests();
int RunWeatherTests();
int RunRainTests();
int RunClassSkillAssetsTests();
int RunChainLightningTests();
int RunExperienceTests();
int RunMorionFieldTests();
int RunMonsterSoundTests();
int RunMonsterParticleTests();
int RunClassIdentityTests();
int RunCharacterRecordTests();
int RunItemOrganizationTests();
int RunArmorModelTests();
int RunArmorContentTests();
int RunWikiRobesTests();
int RunWikiEquipmentTests();
int RunWikiAccessoriesTests();
int RunWikiMeleeWeaponsTests();
int RunWikiRangedWeaponsTests();
int RunWikiMagicWeaponsTests();
int RunWeaponHandednessTests();
int RunEquipmentPlacementTests();
int RunBgmTransitionTests();
int RunAudioMixerTests();
int RunWeatherLightingTests();
int RunLampProjectionTests();
int RunWorldItemTests();
int RunActorModelTests();
int RunSkillInfoTests(const char *dumpPath);
int RunOpeningTests();
int RunLoginReplyTests();
int RunModelLoadingTests();

int RunTransportClientTests();

int main(int argc, char** argv)
{
    initSinCos();
    if (!Priston::Items::InitializeItemTable()) return 1;
    try
    {
        if (argc == 2 && std::string(argv[1]) == "--transport-client")
            return RunTransportClientTests();
        if (argc == 2 && std::string(argv[1]) == "--skill-info")
            return RunSkillInfoTests(nullptr);
        if (argc == 3 && std::string(argv[1]) == "--skill-info-dump")
            return RunSkillInfoTests(argv[2]);
        if (argc == 2 && std::string(argv[1]) == "--opening-loading")
            return RunOpeningTests();
        if (argc == 2 && std::string(argv[1]) == "--login-replies")
            return RunLoginReplyTests();
        if (argc == 2 && std::string(argv[1]) == "--model-loading")
            return RunModelLoadingTests();
        if (argc == 2 && std::string(argv[1]) == "--actor-models")
            return RunActorModelTests();
        if (argc == 2 && std::string(argv[1]) == "--world-items")
            return RunWorldItemTests();
        if (argc == 2 && std::string(argv[1]) == "--bgm-transitions")
            return RunBgmTransitionTests();
        if (argc == 2 && std::string(argv[1]) == "--audio-mixer")
            return RunAudioMixerTests();
        if (argc == 2 && std::string(argv[1]) == "--weather-lighting")
            return RunWeatherLightingTests();
        if (argc == 2 && std::string(argv[1]) == "--lamp-projection")
            return RunLampProjectionTests();
        if (argc == 2 && std::string(argv[1]) == "--item-organization")
            return RunItemOrganizationTests();
        if (argc == 2 && std::string(argv[1]) == "--armor-models")
            return RunArmorModelTests();
        if (argc == 2 && std::string(argv[1]) == "--class-identity")
            return RunClassIdentityTests();
        if (argc == 2 && std::string(argv[1]) == "--character-record")
            return RunCharacterRecordTests();
        if (argc == 2 && std::string(argv[1]) == "--armor-content")
            return RunArmorContentTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-robes")
            return RunWikiRobesTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-equipment")
            return RunWikiEquipmentTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-accessories")
            return RunWikiAccessoriesTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-melee-weapons")
            return RunWikiMeleeWeaponsTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-ranged-weapons")
            return RunWikiRangedWeaponsTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-magic-weapons")
            return RunWikiMagicWeaponsTests();
        if (argc == 2 && std::string(argv[1]) == "--weapon-handedness")
            return RunWeaponHandednessTests();
        if (argc == 2 && std::string(argv[1]) == "--equipment-placement")
            return RunEquipmentPlacementTests();
        if (argc == 2 && std::string(argv[1]) == "--animation-skills")
            return RunAnimationSkillTests();
        if (argc == 2 && std::string(argv[1]) == "--shop-purchases")
            return RunShopPurchaseTests();
        if (argc == 2 && std::string(argv[1]) == "--particle-resources")
            return RunParticleResourceTests();
        if (argc == 2 && std::string(argv[1]) == "--particle-lifetime")
            return RunParticleLifetimeTests();
        if (argc == 2 && std::string(argv[1]) == "--skill-cast-visuals")
            return RunSkillCastVisualTests();
        if (argc == 2 && std::string(argv[1]) == "--actor-interpolation")
            return RunActorInterpolationTests();
        if (argc == 2 && std::string(argv[1]) == "--remote-playback")
            return RunRemotePlaybackTests();
        if (argc == 2 && std::string(argv[1]) == "--weather")
            return RunWeatherTests();
        if (argc == 2 && std::string(argv[1]) == "--rain")
            return RunRainTests();
        if (argc == 2 && std::string(argv[1]) == "--class-skill-assets")
            return RunClassSkillAssetsTests();
        if (argc == 2 && std::string(argv[1]) == "--chain-lightning")
            return RunChainLightningTests();
        if (argc == 2 && std::string(argv[1]) == "--experience")
            return RunExperienceTests();
        if (argc == 2 && std::string(argv[1]) == "--morion-fields")
            return RunMorionFieldTests();
        if (argc == 2 && std::string(argv[1]) == "--monster-sounds")
            return RunMonsterSoundTests();
        if (argc == 2 && std::string(argv[1]) == "--monster-particles")
            return RunMonsterParticleTests();
        if (argc != 1)
        {
            std::cerr << "Unknown test selection: " << argv[1] << '\n';
            return 2;
        }
        auto owner = std::make_unique<smCHAR>();
        lpCurPlayer = owner.get();
        g_NewParticleMgr.Init();
        CheckEffectDepthSorting();
        // The fixture fills slots without GetAssaEffect: they lie below the pool's end.
        cAssaEffectEnd = cASSAEFFECT_MAX;
        CheckEffectDrawQueue(cAssaEffect, DrawAssaEffect, cASSAEFFECT_MAX);
        cAssaEffectEnd = 0;
        CheckAssaPoolOverflow();
        CheckProceduralEffectQueues();
        CheckFalconIsolation();
        CheckHitMarker();
        CheckMagneticSphere();
        CheckDancingSword();
        CheckMuspell();
        CheckBrokenEffectMesh();
        CheckEffectMeshInstances();
        CheckShieldBuffs();
        CheckSparkShieldEffectIsolation();
        std::cout << "Companion skill regressions passed without graphics assets or a server.\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
