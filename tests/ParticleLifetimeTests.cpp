#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/AssaUtil.h"
#include "presentation/effects/hoAssaParticleEffect.h"
#include "presentation/effects/controllers/HoEffectManager.h"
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

// Runs an aura's effect ticks and the particle clock together, as MainAssaEffect and the frame do.
void Tick(AssaSkillParticleAura& aura, int frames)
{
    constexpr float step = 1.0f / 70.0f;
    for (int frame = 0; frame < frames && aura.Time < aura.Max_Time; ++frame)
    {
        ++aura.Time;
        aura.Main();
        g_NewParticleMgr.Main(0.0f, step);
    }
}

void Settle()
{
    for (int frame = 0; frame < 70 * 4; ++frame) g_NewParticleMgr.Main(0.0f, 1.0f / 70.0f);
}

// A skill aura follows its character for the buff's time and its particles fade within three seconds of the end, even
// when the script keeps a particle alive for minutes (Alas: lifetime 1000 s with a looping event timer). As the ePT
// aura, it also ends when the character dies or closes, and it stays with the local player when the game moves the
// player to another object.
void RequireAuraEnds()
{
    Require(g_NewParticleResMgr.LoadScript(const_cast<char*>("Effect\\Particle\\Script\\Alas.part")), "cannot load Alas");
    Require(g_NewParticleResMgr.LoadScript(const_cast<char*>("Effect\\Particle\\Script\\Inpes.part")), "cannot load Inpes");
    constexpr DWORD code = 0x1234;
    smMOTIONINFO standing{};
    smMOTIONINFO dead{};
    dead.State = CHRMOTION_STATE_DEAD;
    const auto actor = [&](DWORD serial) {
        smCHAR character{};
        character.Flag = character.FlagShow = TRUE;
        character.dwObjectSerial = serial;
        character.OnStageField = -1;
        character.MotionInfo = &standing;
        return character;
    };

    {
        smCHAR character = actor(7);
        AssaSkillParticleAura aura;
        aura.Start({"Alas"}, &character, AuraTicks(2), code);
        Require(g_NewParticleMgr.RunningCount() == 1, "the aura's particles did not start");
        Require(AssaSkillParticleAura::Find(&character, code) == &aura, "the running aura cannot be found");
        while (aura.Time < aura.Max_Time)
        {
            Tick(aura, 1);
            character.pX += fONE;
        }
        Settle();
        Require(g_NewParticleMgr.RunningCount() == 0, "the Alas aura's particles outlived the buff");
        Require(!AssaSkillParticleAura::Find(&character, code), "an ended aura still counts as running");
    }

    for (const bool dies : {true, false})
    {
        smCHAR character = actor(8);
        AssaSkillParticleAura aura;
        aura.Start({"Alas", "Inpes"}, &character, AuraTicks(240), code);
        Require(g_NewParticleMgr.RunningCount() == 2, "an aura of two scripts did not start both");
        Tick(aura, 70);
        if (dies) character.MotionInfo = &dead;
        else character.Close();
        Tick(aura, AssaSkillParticleAura::FadeTicks + 1);
        Settle();
        Require(aura.Time >= aura.Max_Time && g_NewParticleMgr.RunningCount() == 0,
            dies ? "the aura stayed on a dead character" : "the aura stayed after its character closed");
    }

    smCHAR* previous = lpCurPlayer;
    smCHAR before = actor(9), after{};
    lpCurPlayer = &before;
    {
        AssaSkillParticleAura aura;
        aura.Start({"Alas"}, &before, AuraTicks(240), code);
        after = before;
        after.pX = 50 * fONE;
        lpCurPlayer = &after;
        Tick(aura, 1);
        const bool followed = aura.pChar == &after && aura.Posi.x == after.pX &&
            AssaSkillParticleAura::Find(&after, code) == &aura;
        lpCurPlayer = previous;
        Require(followed, "the local player's aura stayed on the player's previous object");
    }
    lpCurPlayer = previous;
    Settle();
}

// Endless hand and weapon scripts of tier 5 sit on their bone for the ePT object's time and then end; before, they
// were started without an owner and emitted for the rest of the session.
void RequireBoneParticlesEnd()
{
    smLib3d::Asset skeleton;
    skeleton.nodes.resize(2);
    skeleton.nodes[0].name = "Bip weapon01";
    skeleton.nodes[1].name = "Bip01 L Hand";
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    smMOTIONINFO standing{};
    const struct { const char* first; const char* second; AuraAnchor anchor; int ticks; } objects[] = {
        {"Skill5_PikeMan_FinalSpear1", "Skill5_PikeMan_FinalSpear2", AuraAnchor::Weapon, AuraTicks(2)},
        {"Skill5KnightHolyBenedicHand1", "Skill5KnightHolyBenedicHand2", AuraAnchor::LeftHand, AuraTicks(3)},
    };
    for (const auto& object : objects)
    {
        for (const char* name : {object.first, object.second})
        {
            const std::string path = std::string("Effect\\Particle\\Script\\") + name + ".part";
            Require(g_NewParticleResMgr.LoadScript(const_cast<char*>(path.c_str())), "cannot load " + path);
        }
        Require(g_NewParticleResMgr.FindScript(object.first)->Endless, std::string(object.first) + " is not endless");
        smCHAR caster{};
        caster.Flag = caster.FlagShow = TRUE;
        caster.dwObjectSerial = 41;
        caster.OnStageField = -1;
        caster.SetModels(model);
        caster.MotionInfo = &standing;
        AssaSkillParticleAura particles;
        particles.Start({object.first, object.second}, &caster, object.ticks, 0, object.anchor);
        Require(g_NewParticleMgr.RunningCount() == 2, std::string(object.first) + " did not start both scripts");
        Tick(particles, object.ticks);
        Settle();
        Require(particles.Time >= particles.Max_Time && g_NewParticleMgr.RunningCount() == 0,
            std::string(object.first) + " outlived its object");
    }
}

// Holy Valor on a party member ends with the member: its slot may hold another player by the next tick, and the
// aura's particle id must not stay with an effect that keeps running.
void RequireHolyValorEndsWithMember()
{
    Require(g_NewParticleResMgr.LoadScript(const_cast<char*>("Effect\\Particle\\Script\\HolyValor.part")),
        "cannot load HolyValor");
    smMOTIONINFO standing{};
    smCHAR member{};
    member.Flag = member.FlagShow = TRUE;
    member.dwObjectSerial = 51;
    member.OnStageField = -1;
    member.MotionInfo = &standing;
    cASSAChar valor;
    valor.Start(&member, HOLY_VALOR_MEMBER, 70 * 240);
    Require(g_NewParticleMgr.RunningCount() == 1, "Holy Valor did not start its particle");
    for (int tick = 0; tick < 70; ++tick) { ++valor.Time; valor.Main(); }
    member.dwObjectSerial = 52;
    ++valor.Time;
    valor.Main();
    Settle();
    Require(valor.Time >= valor.Max_Time && valor.PartNum == -1 && g_NewParticleMgr.RunningCount() == 0,
        "Holy Valor stayed on the next player in its member's slot");
}

// The older character effects (Third Anima's and Zenith's images, stuns) follow their character and end when it
// closes; Third Anima's also end with the buff, on death.
void RequireSinEffectsEndWithCharacter()
{
    smMOTIONINFO standing{};
    smMOTIONINFO dead{};
    dead.State = CHRMOTION_STATE_DEAD;
    for (const bool dies : {true, false})
    {
        smCHAR holder{};
        holder.Flag = holder.FlagShow = TRUE;
        holder.dwObjectSerial = 61;
        holder.OnStageField = -1;
        holder.MotionInfo = &standing;
        const int index = sinSearchEmptyIndex();
        sinEffectDefaultSet(index, SIN_EFFECT_FACE, &holder);
        cSinEffect2[index].CODE = dies ? SKILL_THIRD_ANIMA : SKILL_ZENITH;
        cSinEffect2[index].Max_Time = 70 * 600;
        sinActiveEffect2();
        Require(cSinEffect2[index].Flag, "a character effect ended while its character stands");
        if (dies) holder.MotionInfo = &dead;
        else holder.Close();
        sinActiveEffect2();
        const bool ended = !cSinEffect2[index].Flag;
        cSinEffect2[index] = {};
        Require(ended, dies ? "Third Anima's images stayed on a dead character" :
            "a character effect stayed after its character closed");
    }
}

// Ending a skill's effects on a character leaves other skills and other characters alone.
void RequireEffectManagerEndsSkill()
{
    struct Probe : HoEffectTypeInterface
    {
        Probe(smCHAR* actor, int code) { m_pAttachChar = actor; SetSkillCode(code); }
        void UpdateView(int, int, int, int, int, int) override {}
        void Main(float) override {}
    };
    smCHAR fighter{}, other{};
    auto* berserker = new Probe(&fighter, SKILL_BERSERKER);
    auto* bloody = new Probe(&fighter, SKILL_BLOODY_BERSERKER);
    auto* elsewhere = new Probe(&other, SKILL_BERSERKER);
    HoEffectManager& manager = *HoEffectManager::GetInstance();
    for (HoEffectTypeInterface* effect : {static_cast<HoEffectTypeInterface*>(berserker), static_cast<HoEffectTypeInterface*>(bloody),
                                          static_cast<HoEffectTypeInterface*>(elsewhere)})
        manager.AddEffect(effect);
    manager.EndSkill(&fighter, SKILL_BERSERKER);
    const bool ended = !berserker->IsLive() && bloody->IsLive() && elsewhere->IsLive();
    bloody->End();
    elsewhere->End();
    manager.Main(0.0f);
    Require(ended, "ending Berserker on one fighter touched another skill or fighter");
}

// A remote player's kept buff refreshes one aura for a few seconds per packet: it never stacks, and it fades soon
// after the packets stop.
void RequireKeptAuraRefresh()
{
    smMOTIONINFO standing{};
    smCHAR remote{};
    remote.Flag = remote.FlagShow = TRUE;
    remote.dwObjectSerial = 31;
    remote.OnStageField = -1;
    remote.MotionInfo = &standing;
    constexpr DWORD code = 0x5678;
    for (int packet = 0; packet < 10; ++packet)
    {
        AssaParticle_CharAura("Alas", &remote, KeptAuraSeconds, code);
        AssaSkillParticleAura* aura = AssaSkillParticleAura::Find(&remote, code);
        Require(aura != nullptr && g_NewParticleMgr.RunningCount() == 1, "a kept buff stacked its aura");
        Tick(*aura, 35);
    }
    AssaSkillParticleAura* aura = AssaSkillParticleAura::Find(&remote, code);
    Tick(*aura, 70 * (KeptAuraSeconds + 2));
    Settle();
    Require(aura->Time >= aura->Max_Time && g_NewParticleMgr.RunningCount() == 0,
        "a kept aura outlived its last packet by more than its refresh");
    for (cASSAEFFECT*& effect : cAssaEffect)
        if (effect == aura) { AssaRetireEffect(effect); effect = nullptr; }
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
    RequireKeptAuraRefresh();
    RequireBoneParticlesEnd();
    RequireHolyValorEndsWithMember();
    RequireEffectManagerEndsSkill();
    RequireSinEffectsEndWithCharacter();
    RequireTrailsEndWithActor();
    std::cout << "One-shot skill particles, skill auras and monster blurs end after their time.\n";
    return 0;
}
