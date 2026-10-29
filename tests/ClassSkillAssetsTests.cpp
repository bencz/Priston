#include "app/HoLinkHeader.h"
#include "assets/textures/ImageDecode.h"
#include "game/skills/AnimationSkillCatalog.h"
#include "app/config/fileread.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "assets/models/ModelIndex.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>

namespace
{
namespace fs = std::filesystem;

// Test fixtures only: candidate resources from the client pack, not skill
// definitions, runtime dispatch, or an alternate class registration system.
struct ParticleFixture
{
    const char* name = nullptr;
    constexpr ParticleFixture() = default;
    constexpr ParticleFixture(const char* name) : name(name) {}
};

struct SkillFixture
{
    const char* name;
    const char* buttonStem;
    // Candidate order does not specify execution order or attachment. Five is
    // the largest bundle in these fixtures, not a limit on gameplay effects.
    std::array<ParticleFixture, 5> particles;
    std::array<const char*, 3> sounds;
};

struct ClassFixture
{
    const char* name;
    const char* animationIndex;
    const char* buttonDirectory;
    const char* soundDirectory;
    const SkillFixture* skills;
    std::size_t skillCount;
    unsigned firstImportedSkill;
    unsigned lastImportedSkill;
};

// Preserve on-disk spellings. Empty bundles mean no candidate is recorded,
// not that the skill has no effect. Each class lists four skills per T1-T5.
constexpr SkillFixture assassinSkills[] = {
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
    {"ShadowBomb", "TS80 J_Bomb", {"ShadowBomb"}, {"ShadowBomb 01.wav"}},
    {"RisingSlash", "TS83 R_Slash", {"RisingSlash1", "RisingSlash2"}, {"RisingSlash 01.wav"}},
    {"ViolentStab", "TS86 V_Stab", {"ViolenceStab1", "ViolenceStab2", "ViolenceStab3"}, {"ViolenceStep 01.wav"}},
    {"Storm", "TS90 Storm", {"Storm"}, {"Storm 01.wav"}},
};

constexpr SkillFixture shamanSkills[] = {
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
    // Haunt1 has "fade so partanglez" without a time; like the original client it compiles at time 0.
    {"Haunt", "MS46 Haunt", {"Haunt1", "Haunt2"}, {"Haunt01.wav", "Haunt02.wav"}},
    {"Scratch", "MS50 Scratch", {"ScratchAura", "Scratch1", "Scratch2"}, {"Scratch01.wav", "Scratch02.wav"}},
    {"RecallBloodyKnight", "MS60 R_Knight", {"RecallBloodyKnight"}, {"BloodyKinght01.wav", "BloodyKinght02.wav"}},
    {"Judgement", "MS63 Judge", {"JudgementStart", "JudgementHit"}, {"Judgement01.wav", "Judgement02.wav"}},
    {"AdventMidranda", "MS66 A_Midranda", {"MidrandaStart", "MidrandaMember", "MidrandaEnd"}, {"AMidranda01.wav", "AMidranda02.wav"}},
    {"MourningOfPray", "MS70 M_pray", {"MourningOfPreyStart", "MourningOfPreyHit"}, {"MOPray01.wav", "MOPray02.wav"}},
    {"Creed", "MS80 Creed", {"CreedStart", "CreedKeep"}, {"Creed01.wav"}},
    {"PressOfDeity", "MS83 P_Deity", {"PressOfDeity1", "PressOfDeity2"}, {"PODeity01.wav"}},
    {"GhostlyNail", "MS86 G_Nail", {"GhostyNail1", "GhostyNail2"}, {"GNail01.wav", "GNail02.wav"}},
    {"HighRegeneration", "MS90 H_Regene", {}, {}},
};

constexpr SkillFixture martialSkills[] = {
    {"LowKick", "TMA10 Lowkick", {"Skill1_MartialArtist_LowKick"}, {"Lowkick 01.wav"}},
    {"StrengthMastery", "TMA12 S_Mastery", {}, {}},
    {"DoubleBackspinBlow", "TMA14 DBBlow", {"Skill1_MartialArtist_D_Backspin_Blow"}, {"DBBlow 01.wav"}},
    {"HyperPunch", "TMA17 H_Straight", {"Skill1_MartialArtist_HyperStraight"}, {"HStraight 01.wav"}},
    {"Rage", "TMA20 Rage Up", {"Skill2_MartialArtist_RageUp_Start", "Skill2_MartialArtist_RageUp_End",
        "Skill2_MartialArtist_RageUp_Keep"}, {"RageUp 01.wav"}},
    {"TwisterKick", "TMA23 Patriot", {"Skill2_MartialArtist_Patriot_Start", "Skill2_MartialArtist_Patriot_Hit"}, {"Patriot 01.wav"}},
    {"ElbowRush", "TMA26 R_Elbow", {"Skill2_MartialArtist_RushElbow_Hit"}, {"RElbow 01.wav"}},
    {"StaminaMastery", "TMA30 S_Mastery", {}, {}},
    {"DeepBreath", "TMA40 I_Bulkup", {"Skill3_MartialArtist_I_Bulk_Up_Start", "Skill3_MartialArtist_I_Bulk_Up_Keep"},
        {"I_Bulkup 01.wav"}},
    {"TigerCannon", "TMA43 T_Cannon", {"Skill3_MartialArtist_TigerCannon_Start", "Skill3_MartialArtist_TigerCannon_Hit"},
        {"TCannon 01.wav"}},
    {"WarCry", "TMA46 War Cry", {"Skill3_MartialArtist_WarCry_Start", "Skill3_MartialArtist_WarCry_Hit",
        "Skill3_MartialArtist_WarCry_Keep"}, {"WarCry 01.wav"}},
    {"LeapSmash", "TMA50 J_Heelkick", {"Skill3_MartialArtist_Jumping_HeelKick1", "Skill3_MartialArtist_Jumping_HeelKick2"},
        {"JHeelkick 01.wav"}},
    {"Barrage", "TMA60 Combination", {"Skill4_MartialArtist_Combination_Jab", "Skill4_MartialArtist_Combination_Uppercut",
        "Skill4_MartialArtist_Combination_Straight"}, {"Combination 01.wav"}},
    {"NervesOfSteel", "TMA63 Steelers", {"Skill4_MartialArtist_Steelers"}, {"Steelers 01.wav"}},
    {"ShoulderCharge", "TMA66 B_Check", {"Skill4_MartialArtist_BodyCheckHit1", "Skill4_MartialArtist_BodyCheckHit2"},
        {"BCheck 01.wav"}},
    {"TyphoonKick", "TMA70 Typhoon", {"Skill4_MartialArtist_TyphoonHit1", "Skill4_MartialArtist_TyphoonHit2"},
        {"Typhoon 01.wav"}},
    {"DefenseMastery", "TMA80 D_Mastery", {}, {}},
    {"HuntingHawk", "TMA83 H_Hawk", {"Skill5_MartialArtist_HuntingHawkHit1", "Skill5_MartialArtist_HuntingHawkHit2",
        "Skill5_MartialArtist_HuntingHawkHit3"}, {"HHawk 01.wav"}},
    {"LineBreak", "TMA86 L_Breaking", {"Skill5_MartialArtist_LineBreakingHit1", "Skill5_MartialArtist_LineBreakingHit2"},
        {"LBreaking 01.wav"}},
    {"HardTraining", "TMA90 H_Training", {"Skill5_MartialArtist_HardTrainingStart", "Skill5_MartialArtist_HardTrainingKeep"},
        {"HTraining 01.wav"}},
};

static_assert(std::size(assassinSkills) == 20 && std::size(shamanSkills) == 20 && std::size(martialSkills) == 20,
    "Test fixtures cover four skills in each of T1-T5");

// Tier 5 of the eight original classes, whose T1-T4 assets predate this test.
struct TierFiveFixture
{
    const char* name;
    const char* buttonDirectory;
    const char* soundDirectory;
    SkillFixture skills[4];
};

constexpr TierFiveFixture tierFive[] = {
    {"Mechanician", "image/Sinimage/skill/Mecha/Button/", "wav/Effects/Skill/Tempskron/", {
        {"LandMining", "TM80 landminning", {"Skill5_Mecanician_LandMining"}, {}},
        {"HyperSonic", "TM83 H_Sonic", {"Skill5_Mecanician_HyperSonic1", "Skill5_Mecanician_HyperSonic2"}, {}},
        {"RollingSmash", "TM86 R_Smash", {"Skill5_Meca_RollingSmash_Hit", "Skill5_Meca_RollingSmash_Down"}, {}},
        {"PowerEnhancement", "TM90 P_Enhence", {"Skill5_Meca_PowerEnhance_Start", "Skill5_Mecanician_PowerEnhance1",
            "Skill5_Mecanician_PowerEnhance2"}, {}}}},
    {"Fighter", "image/Sinimage/skill/Fighter/Button/", "wav/Effects/Skill/Tempskron/", {
        {"DownHit", "TF80 D_Hit", {"Skill5_Fighter_DownHit"}, {}},
        {"PowerDash", "TF83 P_Dash", {}, {}},
        {"MortalBlow", "TF86 M_Blow", {}, {}},
        {"BloodyBerserker", "TF90 B_Berserker", {"Skill5_Fighter_BloodyBerserker"}, {}}}},
    {"Pikeman", "image/Sinimage/skill/Pikeman/Button/", "wav/Effects/Skill/Tempskron/", {
        {"DancingReaper", "TP80 D_Reaper", {"Skill3Hit7"}, {}},
        {"FinalSpear", "TP83 F_Spear", {"Skill5_PikeMan_FinalSpear1", "Skill5_PikeMan_FinalSpear2", "Skill5_PikeMan_FinalSpear3",
            "Skill5_PikeMan_FinalSpear4"}, {}},
        {"Amplified", "TP86 Amplified", {"Skill5PikemanAmplified"}, {}},
        {"SideSpinAttack", "TP90 SS_Attack", {}, {}}}},
    {"Archer", "image/Sinimage/skill/Archer/Button/", "wav/Effects/Skill/Tempskron/", {
        {"EvadeShot", "TA80 E_Shot", {"Skill5_Acher_EvadeShot2", "Skill5_Acher_EvadeShot3", "Skill5_Acher_Evade_ShotEffect",
            "Skill5_Acher_EvadeShot4"}, {}},
        {"ThunderRoop", "TA83 S_Rope", {"Skill5ArcherThubderRoopShot2"}, {}},
        {"NatureSplash", "TA86 N_Splash", {"EvilMaple"}, {}},
        {"CircleTrap", "TA90 C_Trap", {"Skill5ArcherCircleTrap1", "Skill5ArcherCircleTrapHit"}, {}}}},
    {"Knight", "image/Sinimage/skill/Knight/Button/", "wav/Effects/Skill/Morion/", {
        {"SoulBreaker", "MN80 S_Breaker", {}, {}},
        {"CrescentMoon", "MN83 C_Moon", {"Skill5_Knight_CrescentMoon1", "Skill5_Knight_CrescentMoon2"}, {}},
        {"SaintBlade", "MN86 S_Blade", {"Skill5_Knight_SaintBlade1", "Skill5_Knight_SaintBlade2"}, {}},
        {"HolyBenedic", "MN90 H_Benedic", {"Skill5KnightHolyBenedicHand1", "Skill5KnightHolyBenedicHand2",
            "Skill5_Knight_HolyBenedic", "Skill5_Knight_HolyBenedic2"}, {}}}},
    {"Atalanta", "image/Sinimage/skill/Atalanta/Button/", "wav/Effects/Skill/Morion/", {
        {"Talaria", "MA80 Talaria", {"Skill5_Atalanta_Talaria_StartEffect", "Skill5_Atalanta_Talaria_EndEffect",
            "Skill5_Atalanta_Talaria_KeepEffect"}, {}},
        {"GalaxyCoup", "MA83 G_Coup", {"Skill5_Atalanta_Galaxy_CoupEffect", "Skill5AtalantaGalaxyCoup"}, {}},
        {"SummonArcuda", "MA86 S_Arcuda", {"Skill5_Atalanta_SummonArcuda_Effect"}, {}},
        {"SnippyFear", "MA90 S_Fear", {"Skill5AtalantaSnippyFearShot"}, {}}}},
    {"Priestess", "image/Sinimage/skill/Priestess/Button/", "wav/Effects/Skill/Morion/", {
        {"SpiritImpact", "MP80 S_Impact", {}, {}},
        {"PiercingIce", "MP83 P_Ice", {"Skill5PriestessPiercingIce1", "Skill5PriestessPiercingIce2", "Skill5PriestessPiercingIceHit"}, {}},
        {"SummonRamiel", "MP86 S_Ramiel", {"Skill5PriestessRamiel", "Skill5PriestessRamielStart", "Skill5PriestessRamielEnd",
            "Skill5PriestessRamielHand", "Skill5PriestessRamielHit1"}, {}},
        {"BlessingKrishna", "MP90 B_Krishna", {"S5_Pr_BlessingKrishna", "S5_Pr_BlessingKrishna_Effect"}, {}}}},
    {"Magician", "image/Sinimage/skill/Magician/Button/", "wav/Effects/Skill/Morion/", {
        {"Silraphim", "MM80 Silraphim", {}, {}},
        {"VisTenus", "MM83 V_Tenus", {}, {}},
        {"PrimaIgnis", "MM86 P_Ignis", {"Skill5MagicianPrimaIgnisShot"}, {}},
        {"ThirdAnima", "MM90 T_Anima", {}, {}}}},
};

constexpr ClassFixture classes[] = {
    {"Assassin", "char/tmABCD/M6bip.inx", "image/Sinimage/skill/Assassin/Button/",
        "wav/Effects/Skill/Tempskron/", assassinSkills, std::size(assassinSkills), 163, 182},
    {"Shaman", "char/tmABCD/M7Bip.inx", "image/Sinimage/skill/Shaman/Button/",
        "wav/Effects/Skill/Morion/", shamanSkills, std::size(shamanSkills), 183, 202},
    {"Martial Artist", "char/tmABCD/M8Bip.inx", "image/Sinimage/skill/Martial/Button/",
        "wav/Effects/Skill/Tempskron/", martialSkills, std::size(martialSkills), 203, 222},
};

void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    Require(file.is_open(), "Cannot read " + path.string());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::string Upper(std::string value)
{
    for (char& c : value) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return value;
}

void DecodeImage(const fs::path& path)
{
    Priston::Render::DecodedImage image;
    Require(Priston::Render::DecodeImageFile(path.string().c_str(), &image),
        "Image decoder rejected " + path.string());
    Require(image.width > 0 && image.height > 0 && !image.rgba.empty(),
        "Empty decoded image: " + path.string());
}

// SetTexture discards the directory in a script's TEXTURE property. Resolve the
// same basename under Effect/Particle, including on a case-sensitive test host.
fs::path FindParticleTexture(std::string reference)
{
    std::replace(reference.begin(), reference.end(), '\\', '/');
    const auto name = Upper(fs::path(reference).filename().string());
    for (const auto& file : fs::directory_iterator("Effect/Particle"))
        if (file.is_regular_file() && Upper(file.path().filename().string()) == name)
            return file.path();
    throw std::runtime_error("Missing particle texture: " + reference);
}

void CheckParticle(ParticleFixture asset, std::set<std::string>& textures)
{
    const auto* name = asset.name;
    std::cout << "Validating particle " << name << std::endl;
    std::string path = std::string("Effect\\Particle\\Script\\") + name + ".part";
    std::string hostPath = path;
    std::replace(hostPath.begin(), hostPath.end(), '\\', '/');
    const auto original = ReadFile(hostPath);
    std::string key(name);
    Require(g_NewParticleResMgr.LoadScript(path.data()), "Cannot load " + path);
    auto* script = g_NewParticleResMgr.FindScript(key.data());
    Require(script != nullptr, "Particle resource was not registered: " + key);
    Require(g_NewParticleResMgr.LoadScript(path.data()) &&
        g_NewParticleResMgr.FindScript(key.data()) == script,
        "Repeated particle load replaced its cached script: " + key);

    // Guard against successful loads with missing or truncated cached tokens by
    // comparing the actual cached tokens with a complete-file tokenizer.
    // Match its text-mode CRLF translation; keep original bytes for the
    // separate read-only check below.
    std::ifstream textInput(hostPath);
    const std::string scriptText{std::istreambuf_iterator<char>(textInput), std::istreambuf_iterator<char>()};
    HoNewParticleEmitterTokenizer complete;
    complete.Tokenize(scriptText.c_str());
    const auto& tokens = script->emitterTokenizer.TokenVector;
    Require(tokens.size() == complete.TokenVector.size(), "Particle token count mismatch: " + key +
        " loaded=" + std::to_string(tokens.size()) + " complete=" + std::to_string(complete.TokenVector.size()));
    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        Require(tokens[i].Type == complete.TokenVector[i].Type &&
            tokens[i].StrValue == complete.TokenVector[i].StrValue, "Cached token mismatch: " + key);
        if (tokens[i].Type != KeywordTexture) continue;
        Require(i + 2 < tokens.size() && tokens[i + 1].Type == Equals && tokens[i + 2].Type == Quote,
            "Malformed texture reference: " + key);
        const auto& quoted = tokens[i + 2].StrValue;
        Require(quoted.size() >= 2, "Empty texture token: " + key);
        auto texture = FindParticleTexture(quoted.substr(1, quoted.size() - 2));
        if (textures.insert(texture.string()).second) DecodeImage(texture);
    }

    struct EmitterScope
    {
        HoNewParticleEmitter emitter;
        ~EmitterScope() { emitter.init(); }
    } scope;
    const bool compiled = scope.emitter.AddScript(script);
    Require(ReadFile(hostPath) == original, "Particle compilation modified an asset: " + key);
    Require(compiled, "Emitter compiler rejected " + key);
    scope.emitter.SetPos({0, 0, 0});
    scope.emitter.Start();
    // Exercise initial event evaluation and shutdown; do not invent skill cast
    // duration or attach anything to the player's gameplay state.
    constexpr float step = 1.0f / 70.0f;
    for (int frame = 0; frame < 8; ++frame) scope.emitter.Main(frame * step, step);
    scope.emitter.FastStop();
    for (int frame = 8; frame < 708 && scope.emitter.IsRunning(); ++frame)
        scope.emitter.Main(frame * step, step);
    Require(!scope.emitter.IsRunning(), "Particle did not stop: " + key);
    Require(ReadFile(hostPath) == original, "Particle validation modified an asset: " + key);
}

void CheckAnimation(const ClassFixture& assets)
{
    const auto original = ReadFile(assets.animationIndex);
    auto model = std::make_unique<smMODELINFO>();
    Require(Priston::ModelIndex::Read(assets.animationIndex, original.size(), *model),
        std::string("Cannot read animation index: ") + assets.animationIndex);
    unsigned references = 0;
    for (unsigned i = 0; i < model->MotionCount; ++i)
        for (auto code : model->MotionInfo[i].SkillCodeList)
            if (code >= assets.firstImportedSkill && code <= assets.lastImportedSkill) ++references;
    Require(references != 0, std::string("Missing imported skill references: ") + assets.name);
    // Every T1-T5 animation binds to its class skill. Normalizing must not
    // change the INX file.
    auto normalized = std::make_unique<smMODELINFO>(*model);
    Require(Priston::Game::NormalizeImportedAnimationSkills(assets.animationIndex, original.size(), *normalized),
        "Imported animation catalog was not recognized");
    for (unsigned i = 0; i < model->MotionCount; ++i)
    {
        unsigned expected = 0, bound = 0;
        for (auto code : model->MotionInfo[i].SkillCodeList)
            if (code >= assets.firstImportedSkill && code <= assets.lastImportedSkill) ++expected;
        for (auto code : normalized->MotionInfo[i].SkillCodeList)
            if (code)
            {
                Require(code < SkillDataCodeCount && SkillDataCode[code].szSkillName[0],
                    "Class animation bound to an unknown skill");
                ++bound;
            }
        Require(bound == expected, "Class animation bindings do not match its skills");
    }
    Require(ReadFile(assets.animationIndex) == original, "Animation validation modified the INX");
}
}

int RunClassSkillAssetsTests()
{
    std::cout << "Initializing class asset validation" << std::endl;
    struct MaterialScope
    {
        Priston::Render::EffectMaterialGroup* previous = smMaterialGroup;
        Priston::Render::EffectMaterialGroup group{512};
        MaterialScope() { smMaterialGroup = &group; g_NewParticleResMgr.init(); }
        ~MaterialScope() { g_NewParticleResMgr.init(); smMaterialGroup = previous; }
    } materials;

    // Keep the former cache capacity occupied before registering the new
    // classes. New scripts must not evict resources or invalidate their pointers.
    constexpr unsigned previousCapacity = 320;
    auto baselineScript = ReadFile("Effect/Particle/Script/water.part");
    std::array<HoNewParticleScriptRes*, previousCapacity> baseline{};
    for (unsigned i = 0; i < baseline.size(); ++i)
    {
        auto name = "existing-" + std::to_string(i);
        baseline[i] = g_NewParticleResMgr.AddScript(baselineScript.data(), name.data());
        Require(baseline[i] != nullptr, "Cannot prepare the existing script-cache population");
    }
    std::set<std::string> particles, textures, sounds;
    unsigned buttons = 0;
    auto checkSkill = [&](const char* buttonDirectory, const char* soundDirectory, const SkillFixture& skill) {
        for (const auto suffix : {".bmp", "_.bmp"})
        {
            DecodeImage(std::string(buttonDirectory) + skill.buttonStem + suffix);
            ++buttons;
        }
        for (const auto particle : skill.particles)
            if (particle.name && particles.insert(particle.name).second)
                CheckParticle(particle, textures);
        for (const auto name : skill.sounds)
        {
            if (!name) continue;
            const std::string path = std::string(soundDirectory) + name;
            const auto bytes = ReadFile(path);
            Require(bytes.size() >= 12 && (bytes.compare(0, 4, "RIFF") == 0 || bytes.compare(0, 4, "JODO") == 0) &&
                bytes.compare(8, 4, "WAVE") == 0, "Invalid WAVE header: " + path);
            sounds.insert(path);
        }
    };
    for (const auto& assets : classes)
    {
        Require(assets.skillCount == 20, "T1-T5 asset set is incomplete");
        std::set<std::string> names, stems;
        for (std::size_t i = 0; i < assets.skillCount; ++i)
        {
            const auto& skill = assets.skills[i];
            Require(names.insert(skill.name).second && stems.insert(skill.buttonStem).second,
                "Duplicate class skill or button mapping");
            checkSkill(assets.buttonDirectory, assets.soundDirectory, skill);
        }
        CheckAnimation(assets);
    }
    for (const auto& assets : tierFive)
        for (const auto& skill : assets.skills)
            checkSkill(assets.buttonDirectory, assets.soundDirectory, skill);

    for (unsigned i = 0; i < baseline.size(); ++i)
    {
        auto name = "existing-" + std::to_string(i);
        Require(g_NewParticleResMgr.FindScript(name.data()) == baseline[i],
            "Additional particle loads invalidated an existing script pointer");
    }
    std::cout << "Class presentation: " << buttons << " buttons, " << particles.size()
        << " particle scripts, " << textures.size() << " textures, " << sounds.size()
        << " sound headers.\n";
    return 0;
}
