#include "presentation/effects/ClassSkillAssets.h"

#include <iterator>

namespace Priston::Presentation
{
namespace
{
// Keep the on-disk spellings (Stingger, Infes, SoulShork, BloodyKinght, etc.).
// An empty component list means no candidate is recorded, not "no effect".
constexpr ClassSkillAssets assassinSkills[] = {
    {"Stinger", "TA10 Stingger", {"Stingger"}, {"Stinger 01.wav"}},
    {"RunningHit", "TA12 R_Hit", {"RunningHit"}, {"RunningHit 01.wav"}},
    {"DualWieldMastery", "TA14 D_Mastery", {}, {}},
    {"Wisp", "TA17 Wisp", {"Wisp1", "Wisp2"}, {"Wisp 01.wav"}},
    {"VenomThorn", "TA20 V_Throne", {"VenomThrone"}, {"VenomThorn 01.wav"}},
    {"Alas", "TA23 Alas", {"Alas"}, {"Alas 01.wav"}},
    {"SoulShock", "TA26 S_Shock", {"SoulShock"}, {"SoulShork 01.wav"}},
    {"AttackMastery", "TA30 A_Mastery", {}, {}},
    {"SoreSword", "TA40 S_Sword", {"SoreSword"}, {"SoreSword 01.wav"}},
    {"BeatUp", "TA43 B_Up", {"BeatUp"}, {"BeatUp 01.wav"}},
    {"Inpes", "TA46 Inpes", {"Inpes"}, {"Infes 01.wav"}},
    {"Blind", "TA50 Blind", {"Blind"}, {"Blind 01.wav"}},
    {"FrostWind", "TA60 F_Wind", {"FrostWindBegin", "FrostWindAttack"}, {"FrostWind 01.wav"}},
    {"FatalMastery", "TA63 F_Mastery", {}, {}},
    {"Polluted", "TA66 Polluted", {"PollutedBegin", "PollutedAttack"}, {"Polluted 01.wav"}},
    {"PastingShadow", "TA70 P_Shadow", {"PastingShadowBegin", "PastingShadowAttack"}, {"FastingShadow 01.wav"}},
};

constexpr ClassSkillAssets shamanSkills[] = {
    {"DarkBolt", "MS10 Darkbolt", {"DarkBolt", "DarkBoltHit"}, {"Darkbolt01.wav", "Darkbolt02.wav"}},
    {"DarkWave", "MS12 Darkwave", {"DarkWave1", "DarkWave2", "DarkWaveHit"}, {"Darkwave01.wav", "Darkwave02.wav", "Darkwave03.wav"}},
    {"CurseLazy", "MS14 Curselazy", {"CurseLazy1", "CurseLazy2"}, {"Curselazy01.wav", "Curselazy02.wav"}},
    {"InnerPeace", "MS17 I_peace", {}, {}},
    {"SpiritualFlare", "MS20 S_Flare", {"SpiritualFlare"}, {"SFlare01.wav", "SFlare02.wav"}},
    {"SoulManacle", "MS23 S_Manacle", {"SoulManacle"}, {"SManacle01.wav", "SManacle02.wav"}},
    {"ChasingHunt", "MS26 C_Hunt", {"ChasingHunt"}, {"CHunt01.wav", "CHunt02.wav"}},
    {"AdventMigal", "MS30 A_Migal", {"MigalStart", "MigalMember", "MigalEnd"}, {"AMichal01.wav", "AMichal02.wav"}},
    {"RainMaker", "MS40 R_Maker", {"RainMaker1", "RainMaker2"}, {"Rainmaker01.wav", "Rainmaker02.wav"}},
    {"LandOfGhost", "MS43 L_Ghost", {"LandOfGhost1", "LandOfGhost2"}, {"LOGhost01.wav", "LOGhost02.wav"}},
    // Haunt1 contains "fade so partanglez" without at/initial/final timing.
    {"Haunt", "MS46 Haunt", {ClassParticleAsset{"Haunt1", ParticleAssetStatus::InvalidEventTiming}, "Haunt2"}, {"Haunt01.wav", "Haunt02.wav"}},
    {"Scratch", "MS50 Scratch", {"ScratchAura", "Scratch1", "Scratch2"}, {"Scratch01.wav", "Scratch02.wav"}},
    {"RecallBloodyKnight", "MS60 R_Knight", {"RecallBloodyKnight"}, {"BloodyKinght01.wav", "BloodyKinght02.wav"}},
    {"Judgement", "MS63 Judge", {"JudgementStart", "JudgementHit"}, {"Judgement01.wav", "Judgement02.wav"}},
    {"AdventMidranda", "MS66 A_Midranda", {"MidrandaStart", "MidrandaMember", "MidrandaEnd"}, {"AMidranda01.wav", "AMidranda02.wav"}},
    {"MourningOfPray", "MS70 M_pray", {"MourningOfPreyStart", "MourningOfPreyHit"}, {"MOPray01.wav", "MOPray02.wav"}},
};

static_assert(std::size(assassinSkills) == 16 && std::size(shamanSkills) == 16,
    "Presentation catalog covers exactly four skills in each of T1-T4");

constexpr ClassPresentationAssets assassin{
    "Assassin", "char/tmABCD/M6bip.inx", "image/Sinimage/skill/Assassin/Button/",
    "wav/Effects/Skill/Tempskron/", assassinSkills, std::size(assassinSkills)};
constexpr ClassPresentationAssets shaman{
    "Shaman", "char/tmABCD/M7Bip.inx", "image/Sinimage/skill/Shaman/Button/",
    "wav/Effects/Skill/Morion/", shamanSkills, std::size(shamanSkills)};
}

const ClassPresentationAssets* FindClassPresentationAssets(ClassAssetSet set) noexcept
{
    switch (set)
    {
    case ClassAssetSet::Assassin: return &assassin;
    case ClassAssetSet::Shaman: return &shaman;
    }
    return nullptr;
}

const ClassSkillAssets* FindClassSkillAssets(ClassAssetSet set, std::string_view name) noexcept
{
    if (const auto* assets = FindClassPresentationAssets(set))
        for (std::size_t i = 0; i < assets->skillCount; ++i)
            if (name == assets->skills[i].name) return &assets->skills[i];
    return nullptr;
}
}
