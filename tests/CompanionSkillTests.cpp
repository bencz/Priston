#include "core/AngleTables.h"
#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "game/combat/damage.h"
#include "game/skills/CompanionSkills.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoEffectManager.h"
#include "game/skills/shared/SkillUseState.h"
#include "game/actors/pets/LowLevelPetSystem.h"
#include "game/actors/pets/PCBangPetSystem.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <fstream>
#include <memory>
#include <stdexcept>

void LoadResFile(char *path, bool aseExists);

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
    track.translations = {{0, {0, 0, 0}, {}, {}}, {1, {2, 0, 0}, {}, {}}};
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
    const auto &prepared = resource->model->Data();
    Require(prepared.meshes[0].normals.size() == 3 && prepared.meshes[0].tangents.size() == 3,
        "Priston effect lighting discarded a native PBR mesh's normal/tangent data");
    Require(prepared.meshes[1].normals.empty() && prepared.meshes[1].colors[0].x == 208.0 / 255.0,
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
    CloseAssaRes();
    Priston::Render::projectedGeometry.Color_R = Priston::Render::projectedGeometry.Color_G = Priston::Render::projectedGeometry.Color_B = Priston::Render::projectedGeometry.Color_A = 0;

    // Yame initialization used to clear memory using sizeof(cASSAEFFECT).
    auto yame = std::make_unique<cYAMEFACE>();
    Require(yame->cAssaTrace && yame->Time == 0 && !yame->Mesh,
        "Yame did not initialize its own state after the Assa layout change");
    CheckFalconController(resource);
    CheckFalconController({});
    CheckPetTiming(authoredNormals);
    CheckPetTiming({});
}

void CheckMuspell()
{
    PrepareCombat();
    HoEffectType_MusPel muspell;
    muspell.Init(lpCurPlayer, 60.f, 1.f);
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
        Require(g_NewParticleMgr.GetRunning(0), "Shield particle did not start");
        effect.Time = 100;
        effect.Main();
        Require(effect.Time == 100, "Local Extreme Shield stopped an active Spark Shield effect");
        actor->dwDispAppSkill = 0;
        effect.Main();
        Require(effect.Time == effect.Max_Time - 140, "Inactive Spark Shield kept its particles");
        actor->BodyPose.reset();
        actor->BodyModel.reset();
        actor->MotionInfo = nullptr;
        g_NewParticleMgr.Destroy();
    }
    ContinueSkill[0] = {};
    g_NewParticleMgr.Destroy();
}
}

int RunAnimationSkillTests();
int RunShopPurchaseTests();
int RunParticleResourceTests();
int RunClassSkillAssetsTests();
int RunChainLightningTests();
int RunExperienceTests();
int RunMorionFieldTests();
int RunItemOrganizationTests(bool dump);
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
int RunWeatherLightingTests();
int RunLampProjectionTests();
int RunWorldItemTests();
int RunActorModelTests();
int RunOpeningTests();
int RunModelLoadingTests();

int main(int argc, char** argv)
{
    initSinCos();
    if (!Priston::Items::InitializeItemTable()) return 1;
    try
    {
        if (argc == 2 && std::string(argv[1]) == "--opening-loading")
            return RunOpeningTests();
        if (argc == 2 && std::string(argv[1]) == "--model-loading")
            return RunModelLoadingTests();
        if (argc == 2 && std::string(argv[1]) == "--actor-models")
            return RunActorModelTests();
        if (argc == 2 && std::string(argv[1]) == "--world-items")
            return RunWorldItemTests();
        if (argc == 2 && std::string(argv[1]) == "--bgm-transitions")
            return RunBgmTransitionTests();
        if (argc == 2 && std::string(argv[1]) == "--weather-lighting")
            return RunWeatherLightingTests();
        if (argc == 2 && std::string(argv[1]) == "--lamp-projection")
            return RunLampProjectionTests();
        if (argc == 2 && std::string(argv[1]) == "--item-organization")
            return RunItemOrganizationTests(false);
        if (argc == 2 && std::string(argv[1]) == "--armor-models")
            return RunArmorModelTests();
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
        if (argc == 2 && std::string(argv[1]) == "--class-skill-assets")
            return RunClassSkillAssetsTests();
        if (argc == 2 && std::string(argv[1]) == "--chain-lightning")
            return RunChainLightningTests();
        if (argc == 2 && std::string(argv[1]) == "--experience")
            return RunExperienceTests();
        if (argc == 2 && std::string(argv[1]) == "--morion-fields")
            return RunMorionFieldTests();
        auto owner = std::make_unique<smCHAR>();
        lpCurPlayer = owner.get();
        g_NewParticleMgr.Init();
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
