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
    Require(AssaSearchRes(name, SMMAT_BLEND_LAMP) == nullptr,
        "Corrupt effect mesh was accepted or dereferenced during loading");
    std::remove(path);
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
    auto skeleton = std::make_unique<smPAT3D>();
    auto hand = new smOBJ3D();
    std::strcpy(hand->NodeName, "Bip01 L Hand");
    skeleton->AddObject(hand);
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
        actor->AnimPattern = skeleton.get();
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
        actor->AnimPattern = nullptr;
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

int main(int argc, char** argv)
{
    if (!Priston::Items::InitializeItemTable()) return 1;
    try
    {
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
        initSinCos();
        g_NewParticleMgr.Init();
        CheckFalconIsolation();
        CheckHitMarker();
        CheckMagneticSphere();
        CheckDancingSword();
        CheckMuspell();
        CheckBrokenEffectMesh();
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
