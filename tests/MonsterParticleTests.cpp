#include "app/HoLinkHeader.h"
#include "presentation/audio/effectsnd.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/MonsterParticles.h"

#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace
{
using MonsterParticles::Moment;
using MonsterParticles::Place;

void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

std::vector<std::string> Names(DWORD sound, Moment when, char key, int event, bool hasTarget)
{
    std::vector<std::string> names;
    for (const MonsterParticles::Script *script : MonsterParticles::Matching(sound, when, key, event, hasTarget))
        names.push_back(script->Name);
    return names;
}
} // namespace

int RunMonsterParticleTests()
{
    struct MaterialScope
    {
        Priston::Render::EffectMaterialGroup *previous = smMaterialGroup;
        Priston::Render::EffectMaterialGroup group{512};
        MaterialScope() { smMaterialGroup = &group; g_NewParticleResMgr.init(); }
        ~MaterialScope() { g_NewParticleResMgr.init(); smMaterialGroup = previous; }
    } materials;

    // Every script the monsters name is a client file that loads.
    MonsterParticles::LoadScripts();
    std::set<std::string> named;
    for (const auto &script : MonsterParticles::Scripts())
        named.insert(script.Name);
    for (const auto &body : MonsterParticles::BodyScripts())
        named.insert(body.Name);
    for (const auto &death : MonsterParticles::DeathScripts())
        named.insert(death.Name);
    for (const char *helper : {"CrystalWrathSkill", "AragonianFlameWave", "DMysteryParticle1", "DMysteryParticle2",
                               "DMysterySkill", "MonsterNajanHit", "MonsterNajanHitEffect"})
        named.insert(helper);
    for (const std::string &name : named)
        Require(g_NewParticleResMgr.FindScript(name.c_str()) != nullptr, name + " does not load");

    // No two rules answer the same motion.
    std::set<std::tuple<DWORD, Moment, char, int>> rules;
    for (const auto &script : MonsterParticles::Scripts())
        Require(rules.insert({script.Sound, script.When, script.Key, script.Event}).second,
            std::string("two rules for ") + script.Name);

    Require(Names(snCHAR_SOUND_DEY, Moment::SkillBegin, 'J', 0, true) == std::vector<std::string>{"DeyStart"} &&
                MonsterParticles::Matching(snCHAR_SOUND_DEY, Moment::SkillBegin, 'J', 0, true)[0]->Where == Place::Self,
        "Dey's skill does not begin on itself");
    Require(Names(snCHAR_SOUND_DEY, Moment::SkillBegin, 'J', 0, false).empty(), "Dey's start played without a target");
    Require(Names(snCHAR_SOUND_ACERO, Moment::SkillBegin, 'J', 0, false) == std::vector<std::string>{"AceroStart"},
        "Acero's start waits for a target");
    Require(Names(snCHAR_SOUND_TOOS, Moment::SkillEvent, 'J', 1, true) == std::vector<std::string>{"ToosSkill"} &&
                MonsterParticles::Matching(snCHAR_SOUND_TOOS, Moment::SkillEvent, 'J', 1, true)[0]->Where == Place::Target,
        "Toos's skill does not land on the target");
    Require(Names(snCHAR_SOUND_TOOS, Moment::AttackEvent, 'H', 1, true) == std::vector<std::string>{"ToosHit"},
        "Toos's attack has no hit");
    Require(Names(snCHAR_SOUND_TOOS, Moment::AttackEvent, 'G', 1, true).empty(), "Toos hits on another motion");
    Require(Names(snCHAR_SOUND_OBLANKO, Moment::AttackEvent, 'H', 1, true) == std::vector<std::string>{"OblankoHit1"} &&
                Names(snCHAR_SOUND_OBLANKO, Moment::AttackEvent, 'H', 2, true) ==
                    std::vector<std::string>{"OblankoHit2"} &&
                Names(snCHAR_SOUND_OBLANKO, Moment::AttackEvent, 'H', 3, true).empty(),
        "Oblanko's hits do not follow the motion's events");
    Require(Names(snCHAR_SOUND_MIDRANDA, Moment::AttackEvent, 'J', 1, true) ==
                    std::vector<std::string>{"MonsterMidrandaHit1"} &&
                Names(snCHAR_SOUND_MIDRANDA, Moment::AttackEvent, 'H', 1, true) ==
                    std::vector<std::string>{"MonsterMidrandaHit2"},
        "Midranda's hits are not keyed by motion");
    Require(Names(snCHAR_SOUND_LIZARD_DOCTOR, Moment::SkillEvent, 'Q', 1, true) ==
                std::vector<std::string>{"LizardDoctorSkill"},
        "a lizard's skill waits for one motion");
    Require(Names(snCHAR_SOUND_GREEDY, Moment::SkillBegin, 'K', 0, false) == std::vector<std::string>{"GreedyStart"} &&
                Names(snCHAR_SOUND_GREEDY, Moment::SkillBegin, 'J', 0, true).empty(),
        "Greedy starts on the wrong motion");

    Require(MonsterParticles::StrikesWhenSummoned(snCHAR_SOUND_DRAXOS, Moment::SkillBegin) &&
                !MonsterParticles::StrikesWhenSummoned(snCHAR_SOUND_DRAXOS, Moment::AttackBegin) &&
                MonsterParticles::StrikesWhenSummoned(snCHAR_SOUND_MIDRANDA, Moment::AttackEvent) &&
                !MonsterParticles::StrikesWhenSummoned(snCHAR_SOUND_MIDRANDA, Moment::SkillBegin) &&
                !MonsterParticles::StrikesWhenSummoned(snCHAR_SOUND_DEY, Moment::AttackEvent),
        "summoned monsters strike on the wrong moments");

    std::set<DWORD> bodies;
    for (const auto &body : MonsterParticles::BodyScripts())
        bodies.insert(body.Sound);
    Require(bodies.count(snCHAR_SOUND_DEIUS) && bodies.count(snCHAR_SOUND_IGNICULUS) && !bodies.count(snCHAR_SOUND_DEY),
        "the body scripts are not those of the ePT monsters");

    std::cout << "Monster particles: " << named.size() << " scripts load for " << rules.size() << " rules.\n";
    return 0;
}
