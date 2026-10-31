#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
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
    Require(g_NewParticleMgr.GetRunning(0), "the aura's particles did not start");
    constexpr float step = 1.0f / 70.0f;
    while (aura.Time < aura.Max_Time)
    {
        ++aura.Time;
        aura.Main();
        character.pX += fONE;
        g_NewParticleMgr.Main(0.0f, step);
    }
    for (int frame = 0; frame < 70 * 4; ++frame) g_NewParticleMgr.Main(0.0f, step);
    Require(!g_NewParticleMgr.GetRunning(0), "the Alas aura's particles outlived the buff");
}

// A monster's weapon blur outlives no monster: leaving the field closes it mid-swing, and its slot may hold another
// monster by the next frame.
void RequireMotionBlurEndsWithMonster()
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
    CloseAssaRes();
}
}

int RunParticleLifetimeTests()
{
    MaterialScope materials;
    HoNewParticleResMgr resources;
    RequireEnds(resources, "SoulShock", 5.0f);
    RequireAuraEnds();
    RequireMotionBlurEndsWithMonster();
    std::cout << "One-shot skill particles, skill auras and monster blurs end after their time.\n";
    return 0;
}
