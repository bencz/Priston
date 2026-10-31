#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"

#include <iostream>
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
}

int RunParticleLifetimeTests()
{
    MaterialScope materials;
    HoNewParticleResMgr resources;
    RequireEnds(resources, "SoulShock", 5.0f);
    RequireAuraEnds();
    std::cout << "One-shot skill particles and skill auras end after their time.\n";
    return 0;
}
