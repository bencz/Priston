#include "app/HoLinkHeader.h"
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
}

int RunParticleLifetimeTests()
{
    MaterialScope materials;
    HoNewParticleResMgr resources;
    RequireEnds(resources, "SoulShock", 5.0f);
    std::cout << "One-shot skill particles end after their emissions.\n";
    return 0;
}
