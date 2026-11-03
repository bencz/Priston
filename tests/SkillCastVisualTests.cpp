#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "game/skills/morion/shaman/ShamanSkills.h"
#include "game/skills/shared/TierFiveSkills.h"
#include "game/world/field.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/hoAssaParticleEffect.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/Particle.h"
#include "render/scene/ProjectedGeometry.h"

#include <cstdlib>
#include <cstring>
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

void LoadScripts(std::initializer_list<const char*> names)
{
    for (const char* name : names)
    {
        const std::string path = std::string("Effect\\Particle\\Script\\") + name + ".part";
        Require(g_NewParticleResMgr.LoadScript(const_cast<char*>(path.c_str())), "cannot load " + path);
    }
}

// Runs the effect objects and the particle clock until every effect object and particle ended.
void RunEffects()
{
    for (int frame = 0; frame < 70 * 60; ++frame)
    {
        MainAssaEffect();
        g_NewParticleMgr.Main(0.0f, 1.0f / 70.0f);
        bool running = g_NewParticleMgr.RunningCount() != 0;
        for (cASSAEFFECT* effect : cAssaEffect) running = running || effect;
        if (!running) return;
    }
    throw std::runtime_error("skill effects still run after a minute");
}

struct Watcher
{
    smCHAR* previous = lpCurPlayer;
    smCHAR self{};
    Watcher() { lpCurPlayer = &self; }
    ~Watcher() { lpCurPlayer = previous; }
};

smCHAR RemoteCaster(DWORD serial, smMOTIONINFO& motion)
{
    smCHAR caster{};
    caster.Flag = caster.FlagShow = TRUE;
    caster.dwObjectSerial = serial;
    caster.OnStageField = -1;
    caster.MotionInfo = &motion;
    caster.pX = 100 * fONE;
    caster.pY = 20 * fONE;
    caster.pZ = -40 * fONE;
    return caster;
}

int SkillCode(int play, int point)
{
    return play | point << 8;
}

// Amplified's aura lasts three seconds (ePT 0x423132) and Power Enhancement's two scripts sit on the weapon
// (ePT 0x540728), for a caster the watcher sees.
void RequireTierFiveAuras()
{
    LoadScripts({"Skill5PikemanAmplified", "Skill5_Mecanician_PowerEnhance1", "Skill5_Mecanician_PowerEnhance2"});
    Watcher watcher;
    smMOTIONINFO standing{};

    smCHAR pikeman = RemoteCaster(51, standing);
    BeginTierFiveSkill(&pikeman, SkillCode(SKILL_PLAY_AMPLIFIED, 1));
    const AssaSkillParticleAura* amplified = AssaSkillParticleAura::Find(&pikeman, SKILL_AMPLIFIED);
    Require(amplified && amplified->Max_Time == AuraTicks(3), "Amplified's aura does not last three seconds");

    constexpr double weaponHeight = 40;
    smLib3d::Asset skeleton;
    skeleton.nodes.resize(1);
    skeleton.nodes[0].name = "Bip weapon01";
    skeleton.nodes[0].local(1, 3) = weaponHeight;
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    smCHAR mechanician = RemoteCaster(52, standing);
    mechanician.SetModels(model);
    BeginTierFiveSkill(&mechanician, SkillCode(SKILL_PLAY_POWER_ENHANCEMENT, 1));
    const AssaSkillParticleAura* enhancement = AssaSkillParticleAura::Find(&mechanician, SKILL_POWER_ENHANCEMENT);
    Require(enhancement && enhancement->Posi.y > mechanician.pY + int(weaponHeight / 2 * fONE),
        "Power Enhancement's aura starts at the feet, not on the weapon");
    RunEffects();
}

cASSAEFFECT* FindEffect(const char* fileName)
{
    for (cASSAEFFECT* effect : cAssaEffect)
        if (effect && std::strcmp(effect->szFileName, fileName) == 0) return effect;
    return nullptr;
}

// Rolling Smash's tornado plays its three frames of twenty ticks, rising and turning from below the caster
// (ePT 0x59560d); before, it had no frame count and ended on its first tick.
void RequireRollingSmashTornado()
{
    smMOTIONINFO standing{};
    smCHAR caster = RemoteCaster(53, standing);
    AssaParticle_RollingSmashTornado(&caster);
    cASSAEFFECT* tornado = FindEffect("Tornado.ASE");
    Require(tornado && tornado->Posi.y == caster.pY - 70 * fONE, "the tornado does not start below the caster");
    int ticks = 0;
    int height = tornado->Posi.y;
    int turn = tornado->ARotate.y;
    while (FindEffect("Tornado.ASE") == tornado && ticks < 70 * 10)
    {
        height = tornado->Posi.y;
        turn = tornado->ARotate.y;
        MainAssaEffect();
        ++ticks;
    }
    Require(ticks == 3 * 20, "the tornado lived " + std::to_string(ticks) + " ticks, not its three frames");
    Require(height > caster.pY - 70 * fONE && turn < 0, "the tornado neither rose nor turned");
}

// Land Mining's blast and Bloody Berserker's roar play for every player who sees the cast (ePT 0x42ae5c, 0x42a44c):
// the blast lights the caster from above and the roar raises the Fighter's roar.
void RequireCasterBursts()
{
    LoadScripts({"Skill2FighterRoar1"});
    Watcher watcher;
    smMOTIONINFO standing{};
    Priston::Render::ProjectedGeometry& render = Priston::Render::projectedGeometry;

    smCHAR mechanician = RemoteCaster(54, standing);
    mechanician.AttackSkil = SkillCode(SKILL_PLAY_LAND_MINING, 1);
    mechanician.MotionEvent = 1;
    InitDynLight();
    render.ClearLight();
    EventTierFiveSkill(&mechanician);
    DynLightApply();
    bool lit = false;
    for (int light = 0; light < render.nRendLight; ++light)
        lit = lit || (render.smRendLight[light].x == mechanician.pX && render.smRendLight[light].y == mechanician.pY + 1000 &&
            render.smRendLight[light].z == mechanician.pZ);
    render.ClearLight();
    InitDynLight();
    Require(lit, "Land Mining's blast does not light the caster");

    smCHAR knight = RemoteCaster(55, standing);
    knight.AttackSkil = SkillCode(SKILL_PLAY_BLOODY_BERSERKER, 1);
    knight.MotionEvent = 1;
    const int before = g_NewParticleMgr.RunningCount();
    EventTierFiveSkill(&knight);
    Require(g_NewParticleMgr.RunningCount() == before + 1, "Bloody Berserker's roar does not play");
    RunEffects();
}

// Judgement draws its ray from the casting hand to 32 units above the target, the start script at the hand and the
// hit at the target (ePT 0x598e4d); before, it had no ray and the hit sat at the target's chest.
void RequireJudgementRay()
{
    LoadScripts({"JudgementStart", "JudgementHit"});
    Watcher watcher;
    smMOTIONINFO standing{};
    smCHAR target = RemoteCaster(59, standing);
    target.pZ += 150 * fONE;
    smCHAR shaman = RemoteCaster(60, standing);
    shaman.AttackSkil = SkillCode(SKILL_PLAY_JUDGEMENT, 1);
    shaman.chrAttackTarget = &target;
    shaman.MotionEvent = 1;
    const int before = g_NewParticleMgr.RunningCount();
    EventShamanSkill(&shaman);
    const cASSAPARTSHOT* ray = nullptr;
    for (cASSAEFFECT* effect : cAssaEffect)
        if (auto* shot = dynamic_cast<cASSAPARTSHOT*>(effect); shot && shot->EffectType == ASSA_SHOT_JUDGEMENT) ray = shot;
    Require(ray && ray->DesPosi.x == target.pX && ray->DesPosi.y == target.pY + 32 * fONE && ray->DesPosi.z == target.pZ,
        "Judgement draws no ray to the target");
    Require(g_NewParticleMgr.RunningCount() == before + 2, "Judgement does not play its start and hit scripts");
    RunEffects();
}

// Prima Ignis's fire leaves 30 units before the magician and flies on along the facing at five units a tick
// (ePT 0x5961ec); before, it burst at the magician's chest.
void RequirePrimaIgnisFlies()
{
    LoadScripts({"Skill5MagicianPrimaIgnisShot"});
    Watcher watcher;
    smMOTIONINFO standing{};
    smCHAR magician = RemoteCaster(61, standing);
    magician.AttackSkil = SkillCode(SKILL_PLAY_PRIMA_IGNIS, 1);
    magician.MotionEvent = 1;
    EventTierFiveSkill(&magician);
    const AssaMovingParticle* fire = nullptr;
    for (cASSAEFFECT* effect : cAssaEffect)
        if (auto* moving = dynamic_cast<AssaMovingParticle*>(effect)) fire = moving;
    Require(fire != nullptr, "Prima Ignis's fire does not fly");
    const POINT3D ahead = RotateLocation(0, 0, 30 * fONE, 0, magician.Angle.y, 0);
    Require(fire->Posi.x == magician.pX + ahead.x && fire->Posi.z == magician.pZ + ahead.z &&
        fire->Posi.y == magician.pY + 10000, "Prima Ignis's fire does not leave before the magician");
    const POINT3D start = fire->Posi;
    MainAssaEffect();
    const int dx = fire->Posi.x - start.x;
    const int dz = fire->Posi.z - start.z;
    Require(std::abs(dx - ahead.x / 6) <= 1 && std::abs(dz - ahead.z / 6) <= 1 && fire->Posi.y == start.y,
        "Prima Ignis's fire does not fly along the facing");
    RunEffects();
}

// Thunder Roop's lightning arrow leaves the weapon for 28 units above the target and bursts its own script where it
// lands (ePT 0x42b8ce, 0x595868); before, a homing shot left the archer's chest.
void RequireThunderRoopArrow()
{
    LoadScripts({"Skill5ArcherThubderRoopShot2"});
    for (const char* frame : {"Effect\\AssaEffect\\Skill3Texture\\light3_01.bmp", "Effect\\AssaEffect\\Skill3Texture\\light3_02.bmp",
                              "Effect\\AssaEffect\\Skill3Texture\\light3_03.bmp", "Effect\\AssaEffect\\Skill3Texture\\light3_04.bmp"})
        LoadResFile(frame, false);
    Watcher watcher;
    smMOTIONINFO standing{};
    smLib3d::Asset skeleton;
    skeleton.nodes.resize(1);
    skeleton.nodes[0].name = "Bip weapon01";
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    smCHAR target = RemoteCaster(62, standing);
    target.pZ += 100 * fONE;
    smCHAR archer = RemoteCaster(63, standing);
    archer.SetModels(model);
    archer.DisplayFlag = TRUE;
    archer.HvRightHand.Socket = 0;
    archer.AttackSkil = SkillCode(SKILL_PLAY_THUNDER_ROOP, 1);
    archer.chrAttackTarget = &target;
    archer.MotionEvent = 1;
    EventTierFiveSkill(&archer);
    AssaSkill3LightingJavelin* arrow = nullptr;
    for (cASSAEFFECT* effect : cAssaEffect)
        if (auto* javelin = dynamic_cast<AssaSkill3LightingJavelin*>(effect)) arrow = javelin;
    Require(arrow && arrow->DesPosi.x == target.pX && arrow->DesPosi.y == target.pY + 32 * fONE &&
        arrow->DesPosi.z == target.pZ, "Thunder Roop's lightning arrow does not fly for the target");
    const int before = g_NewParticleMgr.RunningCount();
    for (int tick = 0; tick < 70 && arrow->Time < arrow->Max_Time; ++tick)
    {
        ++arrow->Time;
        arrow->Main();
    }
    Require(arrow->Time == arrow->Max_Time && g_NewParticleMgr.RunningCount() == before + 1,
        "Thunder Roop's arrow does not burst its script where it lands");
    RunEffects();
}

// A monster Curse Lazy reached keeps CurseLazy2 for every client while its play data carries the curse (ePT
// 0x41d0bb, 0x4201d8); before, each client guessed the monsters from the cast's radius.
void RequireCurseLazyFromPlayData()
{
    LoadScripts({"CurseLazy2"});
    Watcher watcher;
    smMOTIONINFO standing{};
    smCHAR monster = RemoteCaster(64, standing);
    monster.smCharInfo.State = smCHAR_STATE_ENEMY;
    monster.smCharInfo.Life[0] = monster.smCharInfo.Life[1] = 100;
    monster.PlaySlowCount = monster.PlayCurseLazy = 3 * 17;
    monster.MakeTransPlayData(monster.srTransBuff, 0x10, 4);

    smCHAR seen = RemoteCaster(65, standing);
    seen.smCharInfo.State = smCHAR_STATE_ENEMY;
    seen.smCharInfo.Life[0] = seen.smCharInfo.Life[1] = 100;
    seen.RecvPlayData2(monster.srTransBuff);
    Require(AssaSkillParticleAura::Find(&seen, SKILL_CURSE_LAZY) != nullptr,
        "a cursed monster's play data does not show Curse Lazy");
    RunEffects();

    monster.PlayCurseLazy = 0;
    monster.MakeTransPlayData(monster.srTransBuff, 0x10, 4);
    seen.RecvPlayData2(monster.srTransBuff);
    Require(AssaSkillParticleAura::Find(&seen, SKILL_CURSE_LAZY) == nullptr, "a monster shows Curse Lazy uncursed");
}

// The class-up glow and Hyper Sonic orbit two points either side of the blade, by weapon kind (ePT 0x540b48).
void RequireWeaponOrbitPoints()
{
    smCHAR fighter{};
    WeaponOrbitMotion motion{1500, 500, 2000, 5, 140};
    POINT3D points[2];
    Require(WeaponOrbitPoints(fighter, motion, points) == WeaponOrbitHold::Unarmed, "an empty hand has an orbit");
    fighter.HvLeftHand.dwItemCode = sinDS1 | 0x0100;
    Require(WeaponOrbitPoints(fighter, motion, points) == WeaponOrbitHold::OffHand, "a shield has an orbit");
    fighter.HvRightHand.dwItemCode = sinWS2 | 0x0100;
    fighter.HvRightHand.SizeMax = 4000;
    Require(WeaponOrbitPoints(fighter, motion, points) == WeaponOrbitHold::Held, "a sword has no orbit");
    const int blade = 4000 - int(4000 * 0.2f);
    Require(points[0].x == 0 && points[0].y == blade && points[0].z == motion.Radius && points[1].x == 0 &&
        points[1].y == blade && points[1].z == -motion.Radius, "the orbit does not sit either side of the sword's blade");
}

int RunningEffects(DWORD code)
{
    int count = 0;
    for (cASSAEFFECT* effect : cAssaEffect) count += effect && effect->CODE == code ? 1 : 0;
    return count;
}

// Hyper Sonic's four scripts orbit the weapon (ePT 0x5409e6) and end at once when it leaves the hand or the
// mechanician dies; a recast lets the running glow wind down within two seconds (ePT 0x59467f).
void RequireHyperSonicOrbit()
{
    LoadScripts({"Skill5_Mecanician_HyperSonic1", "Skill5_Mecanician_HyperSonic2"});
    Watcher watcher;
    smMOTIONINFO standing{};
    smMOTIONINFO dead{};
    dead.State = CHRMOTION_STATE_DEAD;
    smCHAR mechanician = RemoteCaster(58, standing);
    mechanician.HvRightHand.dwItemCode = sinWS2 | 0x0100;
    mechanician.HvRightHand.SizeMax = 4000;
    mechanician.AttackSkil = SkillCode(SKILL_PLAY_HYPER_SONIC, 1);
    mechanician.MotionEvent = 1;

    EventTierFiveSkill(&mechanician);
    Require(g_NewParticleMgr.RunningCount() == 4, "Hyper Sonic does not orbit four scripts");
    MainAssaEffect();
    mechanician.HvRightHand.dwItemCode = 0;
    MainAssaEffect();
    Require(RunningEffects(SKILL_HYPER_SONIC) == 0, "Hyper Sonic outlived the weapon leaving the hand");
    RunEffects();

    mechanician.HvRightHand.dwItemCode = sinWS2 | 0x0100;
    EventTierFiveSkill(&mechanician);
    EventTierFiveSkill(&mechanician);
    for (int tick = 0; tick <= 2 * AssaSkillParticleAura::FadeTicks; ++tick) MainAssaEffect();
    Require(RunningEffects(SKILL_HYPER_SONIC) == 1, "a Hyper Sonic recast kept both glows");
    mechanician.MotionInfo = &dead;
    MainAssaEffect();
    Require(RunningEffects(SKILL_HYPER_SONIC) == 0, "Hyper Sonic stayed on a dead mechanician");
    RunEffects();
}

// Each of Dark Wave's two waves carries DarkWave2 with DarkWave1 (ePT 0x596975); before, the first wave flew
// DarkWave1 alone and the second DarkWave2 alone.
void RequireDarkWaveCarries()
{
    LoadScripts({"DarkWave1", "DarkWave2", "DarkWaveHit"});
    Watcher watcher;
    smMOTIONINFO standing{};
    smCHAR target = RemoteCaster(56, standing);
    target.pZ += 200 * fONE;
    smCHAR shaman = RemoteCaster(57, standing);
    shaman.AttackSkil = SkillCode(SKILL_PLAY_DARK_WAVE, 1);
    shaman.chrAttackTarget = &target;
    for (const int event : {1, 2})
    {
        shaman.MotionEvent = event;
        const int before = g_NewParticleMgr.RunningCount();
        EventShamanSkill(&shaman);
        Require(g_NewParticleMgr.RunningCount() == before + 2,
            "Dark Wave's wave " + std::to_string(event) + " does not carry both scripts");
    }
    RunEffects();
}
}

// The snow skies' snow (the "Snow" script) starts once while the field's sky snows, keeps falling past its effect's
// lifetime, and stops when the sky no longer snows, letting its flakes play out.
void RequireFieldSnow()
{
    Require(IsSnowSky(FIELD_BACKIMAGE_DAYSNOW) && IsSnowSky(FIELD_BACKIMAGE_GLOWSNOW) &&
        IsSnowSky(FIELD_BACKIMAGE_NIGHTSNOW) && !IsSnowSky(FIELD_BACKIMAGE_NIGHTIRON1),
        "the snow skies are not the ice fields'");
    LoadScripts({"snow"});
    Watcher watcher;
    const int before = g_NewParticleMgr.RunningCount();
    AssaParticle_FieldSnow(true);
    AssaParticle_FieldSnow(true);
    Require(RunningEffects(NATURE_SNOW) == 1 && g_NewParticleMgr.RunningCount() == before + 1,
        "the snow does not start once");
    for (int tick = 0; tick < 70 * 120; ++tick) MainAssaEffect();
    Require(RunningEffects(NATURE_SNOW) == 1, "the snow stopped while the sky snows");
    AssaParticle_FieldSnow(false);
    MainAssaEffect();
    Require(RunningEffects(NATURE_SNOW) == 0, "the snow kept falling under another sky");
    RunEffects();
}

int RunSkillCastVisualTests()
{
    MaterialScope materials;
    RequireTierFiveAuras();
    RequireRollingSmashTornado();
    RequireCasterBursts();
    RequireDarkWaveCarries();
    RequireJudgementRay();
    RequirePrimaIgnisFlies();
    RequireThunderRoopArrow();
    RequireCurseLazyFromPlayData();
    RequireWeaponOrbitPoints();
    RequireHyperSonicOrbit();
    RequireFieldSnow();
    std::cout << "Tier 5 and Shaman cast visuals and the ice fields' snow match the ePT client.\n";
    return 0;
}
