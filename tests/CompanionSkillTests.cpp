#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "game/combat/damage.h"
#include "game/skills/CompanionSkills.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoEffectManager.h"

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
}

int RunAnimationSkillTests();
int RunShopPurchaseTests();
int RunParticleResourceTests();

int main(int argc, char** argv)
{
    try
    {
        if (argc == 2 && std::string(argv[1]) == "--animation-skills")
            return RunAnimationSkillTests();
        if (argc == 2 && std::string(argv[1]) == "--shop-purchases")
            return RunShopPurchaseTests();
        if (argc == 2 && std::string(argv[1]) == "--particle-resources")
            return RunParticleResourceTests();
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
        std::cout << "Companion skill regressions passed without graphics assets or a server.\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
