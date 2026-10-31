#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/AssaUtil.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

struct MaterialScope
{
    Priston::Render::EffectMaterialGroup* previous = smMaterialGroup;
    Priston::Render::EffectMaterialGroup group{200};
    MaterialScope() { smMaterialGroup = &group; }
    ~MaterialScope() { smMaterialGroup = previous; }
};

// A one-shot skill particle ends once its sequences have emitted and every particle died.
void RequireEnds(HoNewParticleResMgr& resources, const char* name, float seconds)
{
    std::string path = std::string("Effect\\Particle\\Script\\") + name + ".part";
    Require(resources.LoadScript(path.data()), std::string("cannot load ") + path);
    HoNewParticleScriptRes* script = resources.FindScript(const_cast<char*>(name));
    Require(script != nullptr, std::string("no script ") + name);

    HoNewParticleMgr manager;
    const int id = manager.Start(script, POINT3D{0, 0, 0}, 0.0f);
    Require(id >= 0 && manager.GetRunning(id), std::string(name) + " did not start");
    constexpr float step = 1.0f / 70.0f;
    for (float time = 0.0f; time < seconds; time += step) manager.Main(time, step);
    Require(!manager.GetRunning(id), std::string(name) + " still runs after " + std::to_string(seconds) + " s");
}

// Particle ids carry a generation: a stopped emitter's id never reaches the emitter that reuses its slot, the pool
// holds the ePT client's 300 emitters, and an endless script started with no owner ends by itself.
void RequireParticleIdsAndBudget(HoNewParticleResMgr& resources)
{
    char endlessScript[] = R"(particlesystem "Glow" 1.0 {
      position = XYZ(0,0,0)
      eventsequence "Light" {
        numparticles = 2
        emitrate = 20
        lifetime = 1000
        initial size = 20
        initial color = RGBA(255,255,50,50)
      }
    })";
    char onceScript[] = R"(particlesystem "Spark" 1.0 {
      position = XYZ(0,0,0)
      eventsequence "Light" {
        numparticles = 4
        loops = 1
        emitrate = 40
        lifetime = 0.5
        initial size = 20
        initial color = RGBA(255,255,50,50)
      }
    })";
    char endlessName[] = "TestEndlessGlow";
    char onceName[] = "TestOneShotSpark";
    HoNewParticleScriptRes* endless = resources.AddScript(endlessScript, endlessName);
    HoNewParticleScriptRes* once = resources.AddScript(onceScript, onceName);
    Require(endless && once && endless->Endless && !once->Endless, "a script without a loop count is not endless");

    constexpr float step = 1.0f / 70.0f;
    const auto run = [step](HoNewParticleMgr& manager, float seconds) {
        for (float time = 0.0f; time < seconds; time += step) manager.Main(time, step);
    };
    HoNewParticleMgr manager;
    const int first = manager.Start(once, POINT3D{});
    run(manager, 3.0f);
    const int second = manager.Start(endless, POINT3D{});
    Require(first >= 0 && second >= 0 && second != first && !manager.GetRunning(first) && manager.GetRunning(second),
        "a reused slot kept the id of its previous emitter");
    manager.SetFastStop(first);
    run(manager, 5.0f);
    Require(manager.GetRunning(second), "a stale id stopped the emitter that reused its slot");

    while (manager.RunningCount() < HoNewParticleMgr::Capacity)
        Require(manager.Start(endless, POINT3D{}) >= 0, "the pool refused an emitter below its capacity");
    Require(manager.Start(endless, POINT3D{}) == -1, "the pool grew past its capacity");
    manager.Init();
    Require(manager.RunningCount() == 0 && !manager.GetRunning(second), "Init kept an emitter running");
    const int third = manager.Start(endless, POINT3D{});
    Require(third != second && !manager.GetRunning(second), "an id from before Init names a new emitter");
    manager.Init();

    manager.StartOneShot(endless, POINT3D{});
    Require(manager.RunningCount() == 1, "the one-shot endless particle did not start");
    run(manager, 10.0f);
    Require(manager.RunningCount() == 0, "an endless particle started with no owner emits forever");
}

// A skill aura follows its character for the buff's time and its particles fade within three seconds of the end, even
// when the script keeps a particle alive for minutes (Alas: lifetime 1000 s with a looping event timer).
void RequireAuraEnds()
{
    Require(g_NewParticleResMgr.LoadScript(const_cast<char*>("Effect\\Particle\\Script\\Alas.part")), "cannot load Alas");
    smCHAR character{};
    character.Flag = TRUE;
    character.dwObjectSerial = 7;
    constexpr int seconds = 2;
    AssaSkillParticleAura aura;
    aura.Start("Alas", &character, seconds, 0x1234);
    Require(g_NewParticleMgr.RunningCount() == 1, "the aura's particles did not start");
    constexpr float step = 1.0f / 70.0f;
    while (aura.Time < aura.Max_Time)
    {
        ++aura.Time;
        aura.Main();
        character.pX += fONE;
        g_NewParticleMgr.Main(0.0f, step);
    }
    for (int frame = 0; frame < 70 * 4; ++frame) g_NewParticleMgr.Main(0.0f, step);
    Require(g_NewParticleMgr.RunningCount() == 0, "the Alas aura's particles outlived the buff");
}

// A trail outlives no actor: leaving the field closes a monster or player mid-swing, and its slot may hold another
// actor by the next frame.
void RequireTrailsEndWithActor()
{
    smLib3d::Asset skeleton;
    skeleton.nodes.resize(2);
    skeleton.nodes[0].name = "Bip01 R Hand";
    skeleton.nodes[1].name = "bip01 weapon";
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    smMOTIONINFO motion{};
    LoadResFile("Effect\\AssaEffect\\m_DoomG-01.bmp", false);
    for (const bool reused : {false, true})
    {
        smCHAR monster{};
        monster.Flag = monster.FlagShow = TRUE;
        monster.dwObjectSerial = 11;
        monster.SetModels(model);
        monster.MotionInfo = &motion;
        cAssaMotionBlur blur;
        blur.Start(&monster, const_cast<char*>("Bip01 R Hand"), const_cast<char*>("bip01 weapon"), 80);
        ++blur.Time;
        blur.Main();
        Require(blur.Time < blur.Max_Time, "the blur ended while its monster swings");
        monster.Close();
        if (reused)
        {
            monster.Flag = TRUE;
            monster.dwObjectSerial = 12;
            monster.MotionInfo = &motion;
        }
        POINT3D camera{}, angle{};
        blur.Draw(&camera, &angle);
        ++blur.Time;
        blur.Main();
        Require(blur.Time == blur.Max_Time, reused ? "the blur trails the slot's next monster" :
            "the blur outlived its monster's field");
    }

    // A skill's weapon trail on another player: the same close mid-trail, now through the right-hand weapon.
    LoadResFile("Effect\\AssaEffect\\Skill3Texture\\ft3_boneCrash.bmp", false);
    smCHAR fighter{};
    fighter.Flag = fighter.FlagShow = TRUE;
    fighter.dwObjectSerial = 21;
    fighter.SetModels(model);
    fighter.MotionInfo = &motion;
    AssaSkillWeaponMotionBlur trail;
    trail.Start(&fighter, 140);
    ++trail.Time;
    trail.Main();
    Require(trail.Time < trail.Max_Time, "the weapon trail did not start");
    fighter.Close();
    Require(!fighter.FlagShow, "a closed actor still asks to be drawn");
    POINT3D camera{}, angle{};
    trail.Draw(&camera, &angle);
    ++trail.Time;
    trail.Main();
    Require(trail.Time == trail.Max_Time, "the weapon trail outlived its player");

    // The local player's trail follows lpCurPlayer when the game moves the player to another object.
    smCHAR* previous = lpCurPlayer;
    smCHAR before{}, after{};
    before.Flag = TRUE;
    before.SetModels(model);
    before.MotionInfo = &motion;
    lpCurPlayer = &before;
    AssaSkillWeaponMotionBlur own;
    own.Start(&before, 140);
    after = before;
    lpCurPlayer = &after;
    ++own.Time;
    own.Main();
    const bool followed = own.Time < own.Max_Time && own.pChar == &after;
    lpCurPlayer = previous;
    Require(followed, "the local player's trail stayed on the player's previous object");
    CloseAssaRes();
}
}

int RunParticleLifetimeTests()
{
    MaterialScope materials;
    HoNewParticleResMgr resources;
    RequireEnds(resources, "SoulShock", 5.0f);
    RequireParticleIdsAndBudget(resources);
    RequireAuraEnds();
    RequireTrailsEndWithActor();
    std::cout << "One-shot skill particles, skill auras and monster blurs end after their time.\n";
    return 0;
}
