#include "presentation/effects/MonsterParticles.h"

#include "app/sinLinkHeader.h"
#include "core/AngleTables.h"
#include "core/GameMath.h"
#include "presentation/audio/effectsnd.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoEffect.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoNewEffectFunction.h"
#include "presentation/effects/hoAssaParticleEffect.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace MonsterParticles
{
namespace
{
// The code the body scripts of a monster carry, so they start once per monster.
constexpr int BodyCode = 1414;

constexpr Moment Begin = Moment::SkillBegin;
constexpr Moment Skill = Moment::SkillEvent;
constexpr Moment Attack = Moment::AttackEvent;
constexpr Place Self = Place::Self;
constexpr Place Target = Place::Target;

// Scripts the monsters' own helpers start rather than the table.
constexpr const char *HelperScripts[] = {"CrystalWrathSkill", "AragonianFlameWave", "DMysteryParticle1",
                                         "DMysteryParticle2", "DMysterySkill", "MonsterNajanHit",
                                         "MonsterNajanHitEffect"};

// ePT 0x59f238: the sword trail on Draxos's blade for a second.
void DraxosSwordTrail(smCHAR *monster)
{
    const int slot = GetAssaEffect();
    auto *blur = new cAssaMotionBlur;
    blur->Start(monster, const_cast<char *>("Bip01 Wapon01"), const_cast<char *>("Bip01 Wapon02"), 70);
    blur->SetScale(1.5f);
    cAssaEffect[slot] = blur;
}

// ePT 0x596ccb and 0x59707a: five flame waves fanned about the facing, falling by drop per tick.
void AragonianFlameWave(smCHAR *monster, float drop)
{
    const POINT3D ahead = RotateLocation(0, 0, 30 * fONE, 0, monster->Angle.y, 0);
    const POINT3D from = {monster->pX + ahead.x, monster->pY + 74000, monster->pZ + ahead.z};
    for (const int yaw : {-341, -227, 0, 341, 227})
    {
        const POINT3D step = RotateLocation(0, 0, 30 * fONE, 0, (monster->Angle.y + yaw) & ANGCLIP, 0);
        const int slot = GetAssaEffect();
        auto *wave = new AssaMovingParticle;
        wave->Start(from, {float(step.x) / 6.f, 0.f, float(step.z) / 6.f}, {0.f, drop, 0.f}, "AragonianFlameWave");
        cAssaEffect[slot] = wave;
    }
}

// ePT 0x597429: a spark from above Grangium homing on the target.
void GrangiumSpark(smCHAR *monster, smCHAR *target)
{
    POINT3D from = {monster->pX, monster->pY + 20000, monster->pZ};
    POINT3D to = {target->pX, target->pY + 5000, target->pZ};
    const int slot = GetAssaEffect();
    auto *shot = new cASSAPARTSHOT;
    shot->Start(&from, &to, ASSA_SHOT_SPARK2);
    cAssaEffect[slot] = shot;
}

void PlayHelpers(smCHAR *actor, Moment when, smCHAR *target)
{
    const DWORD sound = actor->smCharInfo.dwCharSoundCode;
    const char key = actor->MotionInfo->KeyCode;
    if (sound == snCHAR_SOUND_DRAXOS && ((when == Moment::SkillBegin && key == 'J') ||
                                         (when == Moment::AttackBegin && key == 'H')))
        DraxosSwordTrail(actor);
    if (!target)
        return;
    if (sound == snCHAR_SOUND_WLORD && key == 'J' && (when == Moment::SkillBegin || when == Moment::SkillEvent))
        actor->LastSkillParam = when == Moment::SkillEvent;
    if (sound == snCHAR_SOUND_CRYSTALWRATH && when == Moment::SkillEvent && key == 'J')
        g_NewParticleMgr.StartOneShot("CrystalWrathSkill", POINT3D{target->pX, target->pY, target->pZ});
    if (sound == snCHAR_SOUND_ARAGONIAN && when == Moment::SkillEvent && key == 'J')
    {
        AragonianFlameWave(actor, -4608.f);
        AragonianFlameWave(actor, -2304.f);
    }
    if (sound == snCHAR_SOUND_GRANGIUM && when == Moment::AttackEvent && key == 'H')
        GrangiumSpark(actor, target);
}
} // namespace

const std::vector<Script> &Scripts()
{
    static const std::vector<Script> scripts = {
        {snCHAR_SOUND_ACERO, Begin, 'J', 0, Self, false, "AceroStart"},
        {snCHAR_SOUND_CHALYBS, Begin, 'J', 0, Self, false, "ChalybsStart"},
        {snCHAR_SOUND_GREEDY, Begin, 'K', 0, Self, false, "GreedyStart"},
        {snCHAR_SOUND_NAJAN, Begin, 'J', 0, Target, true, "MonsterNajanSkill1"},
        {snCHAR_SOUND_WLORD, Begin, 'J', 0, Self, true, "WLordSkill1"},
        {snCHAR_SOUND_DEY, Begin, 'J', 0, Self, true, "DeyStart"},
        {snCHAR_SOUND_GURKOB, Begin, 'J', 0, Self, true, "GurkobStart"},
        {snCHAR_SOUND_SATHLA, Begin, 'J', 0, Self, true, "ShathlaStart"},
        {snCHAR_SOUND_YAGDITHA, Begin, 'J', 0, Self, true, "YagdithaStart"},
        {snCHAR_SOUND_LAVAARCHER, Begin, 'J', 0, Self, true, "LavaArcherStart"},
        {snCHAR_SOUND_LAVAGIANT, Begin, 'J', 0, Self, true, "LavaGiantStart"},
        {snCHAR_SOUND_FLAMEMAIDEN, Begin, 'J', 0, Self, true, "FlamemaidenStart"},
        {snCHAR_SOUND_QUARTZBAT, Begin, 'J', 0, Self, true, "QuartzBatStart"},
        {snCHAR_SOUND_CRYSTALWRATH, Begin, 'J', 0, Self, true, "CrystalWrathStart"},
        {snCHAR_SOUND_ARAGONIAN, Begin, 'J', 0, Self, true, "AragonianStart"},
        {snCHAR_SOUND_ARAGONIAN, Begin, 'K', 0, Self, true, "AragonianStart"},

        {snCHAR_SOUND_ITECHNICIAN, Skill, 'J', 0, Target, true, "ItechnicianSkill"},
        {snCHAR_SOUND_LTECHNICIAN, Skill, 'J', 0, Target, true, "LtechnicianSkill"},
        {snCHAR_SOUND_LENGINEER, Skill, 'J', 0, Target, true, "LengineerSkill"},
        {snCHAR_SOUND_ISOLDIER, Skill, 'J', 0, Target, true, "IsoldierSkill"},
        {snCHAR_SOUND_LGUARDIAN, Skill, 'J', 0, Target, true, "LguardianSkill"},
        {snCHAR_SOUND_IELITE, Skill, 'J', 0, Target, true, "IeliteSkill"},
        {snCHAR_SOUND_LIZARD_BIGMAMA, Skill, 0, 0, Target, true, "LizardBigmamaSkill"},
        {snCHAR_SOUND_LIZARD_COMMANDER, Skill, 0, 0, Target, true, "LizardCommanderSkill"},
        {snCHAR_SOUND_LIZARD_DOCTOR, Skill, 0, 0, Target, true, "LizardDoctorSkill"},
        {snCHAR_SOUND_LIZARD_ELDER, Skill, 0, 0, Target, true, "LizardElderSkill"},
        {snCHAR_SOUND_LIZARD_PAPA, Skill, 0, 0, Target, true, "LizardPapaSkill"},
        {snCHAR_SOUND_LIZARD_SOLDIER, Skill, 0, 0, Target, true, "LizardSoldierSkill"},
        {snCHAR_SOUND_NIHIL, Skill, 'J', 0, Target, true, "NihilSkill"},
        {snCHAR_SOUND_ACERO, Skill, 'J', 0, Target, true, "AceroSkill"},
        {snCHAR_SOUND_CHALYBS, Skill, 'J', 0, Target, true, "ChalybsSkill"},
        {snCHAR_SOUND_GREEDY, Skill, 'K', 0, Target, true, "GreedySkill"},
        {snCHAR_SOUND_RGUARD, Skill, 'J', 0, Target, true, "RGuardSkill"},
        {snCHAR_SOUND_IGNIS, Skill, 'J', 0, Target, true, "MonsterIgnisSkill"},
        {snCHAR_SOUND_NAJAN, Skill, 'J', 2, Target, true, "MonsterNajanSkill2"},
        {snCHAR_SOUND_CRIOS, Skill, 'J', 0, Target, true, "CriosSkill"},
        {snCHAR_SOUND_WLORD, Skill, 'J', 0, Target, true, "WLordSkill2"},
        {snCHAR_SOUND_MIDRANDA, Skill, 'K', 0, Target, true, "MonsterMidrandaSkill"},
        {snCHAR_SOUND_DRAXOS, Skill, 'J', 1, Target, true, "DraxosSkill1"},
        {snCHAR_SOUND_DRAXOS, Skill, 'J', 2, Target, true, "DraxosSkill2"},
        {snCHAR_SOUND_DEY, Skill, 'J', 0, Target, true, "DeySkill"},
        {snCHAR_SOUND_ARHDYRA, Skill, 'J', 0, Target, true, "ArhdyraSkill"},
        {snCHAR_SOUND_SATHLA, Skill, 'J', 0, Target, true, "ShathlaSkill"},
        {snCHAR_SOUND_FAUGN, Skill, 'J', 0, Target, true, "FaugnSkill"},
        {snCHAR_SOUND_KOON, Skill, 'J', 0, Target, true, "KoonSkill"},
        {snCHAR_SOUND_YAGDITHA, Skill, 'J', 0, Target, true, "YagdithaSkill"},
        {snCHAR_SOUND_IGNICULUS, Skill, 'J', 0, Target, true, "IgniculusSkill"},
        {snCHAR_SOUND_LAVAARMOR, Skill, 'J', 0, Target, true, "LavaArmorSkill"},
        {snCHAR_SOUND_LAVAARCHER, Skill, 'J', 0, Target, true, "LavaArcherSkill"},
        {snCHAR_SOUND_LAVAGOLEM, Skill, 'J', 0, Target, true, "LavaGolemSkill"},
        {snCHAR_SOUND_LAVAGIANT, Skill, 'J', 0, Target, true, "LavaGiantSkill"},
        {snCHAR_SOUND_INSEC, Skill, 'J', 0, Target, true, "InsecSkill"},
        {snCHAR_SOUND_FLAMO, Skill, 'J', 0, Target, true, "FlamoSkill"},
        {snCHAR_SOUND_FLAMEMAIDEN, Skill, 'J', 0, Target, true, "FlamemaidenSkill"},
        {snCHAR_SOUND_AMESYST, Skill, 'J', 0, Target, true, "AmesystSkill"},
        {snCHAR_SOUND_QUARTZBAT, Skill, 'J', 0, Target, true, "QuartzBatSkill"},
        {snCHAR_SOUND_QUARTZSAURUS, Skill, 'J', 0, Target, true, "QuartzSaurusSkill"},
        {snCHAR_SOUND_KORPION, Skill, 'J', 0, Target, true, "KolpionSkill"},
        {snCHAR_SOUND_AMONK, Skill, 'J', 0, Target, true, "AmonkSkill"},
        {snCHAR_SOUND_UNDEADSLAVE, Skill, 'J', 0, Target, true, "UndeadSlaveSkill"},
        {snCHAR_SOUND_ARAGONIAN, Skill, 'J', 0, Target, true, "AragonianSkill1"},
        {snCHAR_SOUND_ARAGONIAN, Skill, 'K', 0, Target, true, "AragonianSkill2"},
        {snCHAR_SOUND_TEES, Skill, 'J', 0, Target, true, "TeesSkill"},
        {snCHAR_SOUND_TOOS, Skill, 'J', 0, Target, true, "ToosSkill"},
        {snCHAR_SOUND_RAEDA, Skill, 'J', 0, Target, true, "RaedaSkill"},
        {snCHAR_SOUND_ROBLANKO, Skill, 'J', 0, Target, true, "RoblankoSkill"},
        {snCHAR_SOUND_OBLANKO, Skill, 'J', 0, Target, true, "OblankoSkill"},
        {snCHAR_SOUND_SYLERS, Skill, 'J', 0, Target, true, "SylersSkill"},
        {snCHAR_SOUND_DEIUS, Skill, 'J', 0, Target, true, "DeiusSkill"},

        {snCHAR_SOUND_LGUARDIAN, Attack, 'H', 0, Target, true, "Skill3Hit4"},
        {snCHAR_SOUND_IELITE, Attack, 'H', 0, Target, true, "IeliteHit"},
        {snCHAR_SOUND_DRAXOS, Attack, 'H', 0, Target, true, "DraxosHit"},
        {snCHAR_SOUND_LIZARD_COMMANDER, Attack, 0, 0, Target, true, "LizardCommanderHit"},
        {snCHAR_SOUND_LIZARD_ELDER, Attack, 0, 0, Target, true, "LizardElderHit"},
        {snCHAR_SOUND_NIHIL, Attack, 'H', 0, Target, true, "NihilHit"},
        {snCHAR_SOUND_ACERO, Attack, 'H', 0, Target, true, "SoreSword"},
        {snCHAR_SOUND_CHALYBS, Attack, 'H', 0, Target, true, "ChalybsHit"},
        {snCHAR_SOUND_GREEDY, Attack, 'H', 0, Target, true, "GreedyHit1"},
        {snCHAR_SOUND_GREEDY, Attack, 'J', 0, Target, true, "GreedyHit2"},
        {snCHAR_SOUND_RGUARD, Attack, 'H', 0, Target, true, "RGuardHit"},
        {snCHAR_SOUND_IGNIS, Attack, 'H', 0, Target, true, "MonsterIgnisHit"},
        {snCHAR_SOUND_CRIOS, Attack, 'H', 0, Target, true, "CriosHit"},
        {snCHAR_SOUND_MIDRANDA, Attack, 'H', 0, Target, true, "MonsterMidrandaHit2"},
        {snCHAR_SOUND_MIDRANDA, Attack, 'J', 0, Target, true, "MonsterMidrandaHit1"},
        {snCHAR_SOUND_DEY, Attack, 'H', 0, Target, true, "DeyHit"},
        {snCHAR_SOUND_GURKOB, Attack, 'H', 0, Target, true, "GurkobHit"},
        {snCHAR_SOUND_ARHDYRA, Attack, 'H', 0, Target, true, "ArhdyraHit"},
        {snCHAR_SOUND_SATHLA, Attack, 'H', 0, Target, true, "ShathlaHit"},
        {snCHAR_SOUND_FAUGN, Attack, 'H', 0, Target, true, "FaugnHit"},
        {snCHAR_SOUND_KOON, Attack, 'H', 0, Target, true, "KoonHit"},
        {snCHAR_SOUND_YAGDITHA, Attack, 'H', 0, Target, true, "YagdithaHit1"},
        {snCHAR_SOUND_YAGDITHA, Attack, 'K', 0, Target, true, "YagdithaHit2"},
        {snCHAR_SOUND_IGNICULUS, Attack, 'H', 0, Target, true, "IgniculusHit"},
        {snCHAR_SOUND_LAVAARMOR, Attack, 'H', 0, Target, true, "LavaArmorHit"},
        {snCHAR_SOUND_LAVAARCHER, Attack, 'H', 0, Target, true, "LavaArcherHit"},
        {snCHAR_SOUND_LAVAGOLEM, Attack, 'H', 0, Target, true, "LavaGolemHit"},
        {snCHAR_SOUND_LAVAGIANT, Attack, 'H', 0, Target, true, "LavaGiantHit"},
        {snCHAR_SOUND_INSEC, Attack, 'H', 0, Target, true, "InsecHit"},
        {snCHAR_SOUND_FLAMO, Attack, 'H', 0, Target, true, "FlamoHit1"},
        {snCHAR_SOUND_FLAMEMAIDEN, Attack, 'H', 0, Target, true, "FlamemaidenHit"},
        {snCHAR_SOUND_AMESYST, Attack, 'H', 0, Target, true, "AmesystHit"},
        {snCHAR_SOUND_QUARTZBAT, Attack, 'H', 0, Target, true, "QuartzBatHit"},
        {snCHAR_SOUND_QUARTZSAURUS, Attack, 'H', 0, Target, true, "QuartzSaurusHit"},
        {snCHAR_SOUND_KORPION, Attack, 'H', 0, Target, true, "KolpionHit"},
        {snCHAR_SOUND_AMONK, Attack, 'H', 0, Target, true, "AmonkHit"},
        {snCHAR_SOUND_UNDEADSLAVE, Attack, 'H', 0, Target, true, "UndeadSlaveHit"},
        {snCHAR_SOUND_CRYSTALWRATH, Attack, 'H', 0, Target, true, "CrystalWrathHit"},
        {snCHAR_SOUND_ARAGONIAN, Attack, 'H', 0, Target, true, "AragonianHit1"},
        {snCHAR_SOUND_ARAGONIAN, Attack, 'I', 0, Target, true, "AragonianHit2"},
        {snCHAR_SOUND_TEES, Attack, 'H', 0, Target, true, "TeesHit"},
        {snCHAR_SOUND_TOOS, Attack, 'H', 0, Target, true, "ToosHit"},
        {snCHAR_SOUND_RAEDA, Attack, 'H', 0, Target, true, "RaedaHit"},
        {snCHAR_SOUND_GRANGIUM, Attack, 'H', 0, Target, true, "GrangiumHit"},
        {snCHAR_SOUND_ROBLANKO, Attack, 'H', 0, Target, true, "RoblankoHit"},
        {snCHAR_SOUND_OBLANKO, Attack, 'H', 1, Target, true, "OblankoHit1"},
        {snCHAR_SOUND_OBLANKO, Attack, 'H', 2, Target, true, "OblankoHit2"},
        {snCHAR_SOUND_SYLERS, Attack, 'H', 0, Target, true, "SylersHit"},
        {snCHAR_SOUND_DEIUS, Attack, 'H', 0, Target, true, "DeiusHit1"},
        {snCHAR_SOUND_DEIUS, Attack, 'I', 0, Target, true, "DeiusHit2"},
    };
    return scripts;
}

const std::vector<BodyScript> &BodyScripts()
{
    static const std::vector<BodyScript> bodies = {
        {snCHAR_SOUND_DRAXOS, "Bip01 Spine", "DraxosBody"},
        {snCHAR_SOUND_GREEDY, "Bip01 L Finger1", "GreedyBody"},
        {snCHAR_SOUND_GREEDY, "Bip01 R Finger1", "GreedyBody"},
        {snCHAR_SOUND_MIDRANDA, "Bip01 L UpperArm", "MonsterMidrandaUpperArm"},
        {snCHAR_SOUND_MIDRANDA, "Bip01 R UpperArm", "MonsterMidrandaUpperArm"},
        {snCHAR_SOUND_MIDRANDA, "Bip01 Pelvis", "MonsterMidrandaPelvis"},
        {snCHAR_SOUND_MIDRANDA, "Bip01 L Finger1", "MonsterMidrandaHand"},
        {snCHAR_SOUND_MIDRANDA, "Bip01 R Finger1", "MonsterMidrandaHand"},
        {snCHAR_SOUND_FAUGN, "Bip01 Faugn01", "FaugnBody"},
        {snCHAR_SOUND_ARHDYRA, "Bip01 Spine", "ArhdyraBody"},
        {snCHAR_SOUND_YAGDITHA, "Bip01 Spine", "YagdithaBody"},
        {snCHAR_SOUND_IGNICULUS, "Bip001 Spine", "IgniculusBody"},
        {snCHAR_SOUND_INSEC, "Bip001 Spine01", "InsecBody"},
        {snCHAR_SOUND_FLAMEMAIDEN, "Bip001 Spine", "FlamemaidenBody"},
        {snCHAR_SOUND_CRYSTALWRATH, "Bip01 Spine", "CrystalWrathBody"},
        {snCHAR_SOUND_GRANGIUM, "Bip01_Pe", "GrangiumBody"},
        {snCHAR_SOUND_SYLERS, "Bip01 Pelvis", "SylersBody"},
        {snCHAR_SOUND_DEIUS, "Bip01 Pelvis", "DeiusBody"},
    };
    return bodies;
}

const std::vector<DeathScript> &DeathScripts()
{
    static const std::vector<DeathScript> deaths = {
        {snCHAR_SOUND_WLORD, 'L', "WLordDead"},
    };
    return deaths;
}

std::vector<const Script *> Matching(DWORD sound, Moment when, char key, int event, bool hasTarget)
{
    std::vector<const Script *> found;
    for (const Script &script : Scripts())
        if (script.Sound == sound && script.When == when && (!script.Key || script.Key == key) &&
            (!script.Event || script.Event == event) && (hasTarget || !script.NeedsTarget))
            found.push_back(&script);
    return found;
}

bool StrikesWhenSummoned(DWORD sound, Moment when)
{
    if (when == Moment::AttackBegin)
        return false;
    if (sound == snCHAR_SOUND_DRAXOS || sound == snCHAR_SOUND_GREEDY)
        return true;
    return sound == snCHAR_SOUND_MIDRANDA && when != Moment::SkillBegin;
}

void LoadScripts()
{
    std::vector<std::string> names;
    for (const Script &script : Scripts())
        names.push_back(script.Name);
    for (const BodyScript &body : BodyScripts())
        names.push_back(body.Name);
    for (const DeathScript &death : DeathScripts())
        names.push_back(death.Name);
    names.insert(names.end(), std::begin(HelperScripts), std::end(HelperScripts));
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    for (const std::string &name : names)
    {
        std::string path = "Effect\\Particle\\Script\\" + name + ".part";
        g_NewParticleResMgr.LoadScript(path.data());
    }
}

void Play(smCHAR *actor, Moment when)
{
    if (!actor || !actor->MotionInfo)
        return;
    smCHAR *target = actor->chrAttackTarget;
    const DWORD sound = actor->smCharInfo.dwCharSoundCode;
    if (actor->smCharInfo.Brood == smCHAR_MONSTER_USER)
    {
        if (StrikesWhenSummoned(sound, when) && target)
        {
            GetMoveLocation(0, 0, 70 * fONE, 0, actor->Angle.y, 0);
            StartEffectMonster(actor->pX + GeoResult_X, actor->pY + 42 * fONE, actor->pZ + GeoResult_Z, MONSTER_HULK_HIT1);
        }
        if (StrikesWhenSummoned(sound, when) || sound == snCHAR_SOUND_DRAXOS)
            return;
    }
    for (const Script *script : Matching(sound, when, actor->MotionInfo->KeyCode, actor->MotionEvent, target != nullptr))
        AssaParticle_CharParticle(script->Name, script->Where == Place::Target ? target : actor);
    PlayHelpers(actor, when, target);
}

void StartBody(smCHAR *actor)
{
    if (!actor || !actor->BodyModel || actor->smCharInfo.Brood == smCHAR_MONSTER_USER ||
        GetAssaCodeEffect(actor, BodyCode))
        return;
    for (const BodyScript &body : BodyScripts())
    {
        if (body.Sound != actor->smCharInfo.dwCharSoundCode)
            continue;
        const int slot = GetAssaEffect();
        auto *particle = new cAssaTraceCharMeshParticle;
        particle->Start(actor, const_cast<char *>(body.Bone), const_cast<char *>(body.Name));
        cAssaEffect[slot] = particle;
        cAssaEffect[slot]->CODE = BodyCode;
    }
}

void PlayDeath(smCHAR *actor)
{
    if (!actor || !actor->MotionInfo || actor->smCharInfo.Life[0] > 0 || actor->MotionEvent)
        return;
    for (const DeathScript &death : DeathScripts())
        if (death.Sound == actor->smCharInfo.dwCharSoundCode && death.Key == actor->MotionInfo->KeyCode)
        {
            AssaParticle_CharParticle(death.Name, actor);
            actor->MotionEvent++;
            return;
        }
}
} // namespace MonsterParticles
