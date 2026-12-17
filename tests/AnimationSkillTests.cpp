#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/skills/AnimationSkillCatalog.h"
#include "game/actors/AnimationItems.h"
#include "assets/models/ModelIndex.h"
#include "WikiMeleeWeaponsFixtures.h"
#include "WikiRangedWeaponsFixtures.h"
#include "WikiMagicWeaponsFixtures.h"

#include <smLib3d/Library.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
struct SkillCase { int catalog; int job; unsigned imported; unsigned play; };
// Independent INX anchors from the original weapon block, not identities
// produced by BindAnimationItems. New entries must not validate themselves
// merely by appearing in an incorrectly rebound filter.
unsigned AuthoredWeaponReference(DWORD family)
{
    switch (family)
    {
    case sinWA1: return 4;   // WA105: two-hand axe
    case sinWC1: return 17;  // WC103: claw
    case sinWH1: return 35;  // WH106: two-hand hammer
    case sinWM1: return 49;  // WM104: two-hand staff
    case sinWP1: return 65;  // WP104: two-hand polearm
    case sinWS1: return 78;  // WS101: bow, not crossbow
    case sinWS2: return 99;  // WS205: two-hand sword
    case sinWT1: return 113; // WT101: javelin
    default: throw std::runtime_error("Missing authored weapon control");
    }
}

bool SharesAuthoredClip(const smMODELINFO& raw, const smMODELINFO& decoded,
    const smMOTIONINFO& selected, unsigned reference)
{
    for (unsigned i = 0; i < raw.MotionCount; ++i)
    {
        const auto& filter = raw.MotionInfo[i];
        const auto& clip = decoded.MotionInfo[i];
        // A long equipment list can occupy multiple records for the same clip.
        if (clip.State == selected.State && clip.MotionFrame == selected.MotionFrame &&
            clip.StartFrame == selected.StartFrame && clip.EndFrame == selected.EndFrame &&
            filter.ItemCodeCount > 0 && filter.ItemCodeCount <= MOTION_TOOL_MAX &&
            std::find(filter.ItemCodeList, filter.ItemCodeList + filter.ItemCodeCount, reference) !=
                filter.ItemCodeList + filter.ItemCodeCount)
            return true;
    }
    return false;
}

// Exercise the actual model decoder and animation selector for every supported
// class, including the shared body and all three Divine Piercing variants.
const SkillCase cases[] = {
    {1, 2, 12, SKILL_PLAY_SPARK_SHIELD},
    {1, 2, 13, SKILL_PLAY_IMPULSION},
    {1, 2, 14, SKILL_PLAY_COMPULSION},
    {1, 2, 15, SKILL_PLAY_MAGNETIC_SPHERE},
    {1, 2, 16, SKILL_PLAY_METAL_GOLEM},
    {1, 2, 17, SKILL_PLAY_LAND_MINING},
    {1, 2, 18, SKILL_PLAY_HYPER_SONIC},
    {1, 2, 19, SKILL_PLAY_ROLLING_SMASH},
    {1, 2, 20, SKILL_PLAY_POWER_ENHANCEMENT},
    {1, 1, 37, SKILL_PLAY_DOWN_HIT},
    {1, 1, 38, SKILL_PLAY_POWER_DASH},
    {1, 1, 39, SKILL_PLAY_MORTAL_BLOW},
    {1, 1, 40, SKILL_PLAY_BLOODY_BERSERKER},
    {1, 1, 30, SKILL_PLAY_AVANGING_CRASH},
    {1, 1, 33, SKILL_PLAY_DESTROYER},
    {4, 4, 52, SKILL_PLAY_CHAIN_LANCE},
    {4, 4, 56, SKILL_PLAY_SHADOW_MASTER},
    {4, 4, 57, SKILL_PLAY_DANCING_REAPER},
    {4, 4, 58, SKILL_PLAY_FINAL_SPEAR},
    {4, 4, 59, SKILL_PLAY_AMPLIFIED},
    {4, 4, 60, SKILL_PLAY_SIDE_SPIN_ATTACK},
    {2, 3, 66, SKILL_PLAY_FALCON},
    {2, 3, 76, SKILL_PLAY_FORCE_OF_NATURE},
    {2, 3, 77, SKILL_PLAY_EVADE_SHOT},
    {2, 3, 78, SKILL_PLAY_THUNDER_ROOP},
    {2, 3, 79, SKILL_PLAY_NATURE_SPLASH},
    {2, 3, 80, SKILL_PLAY_CIRCLE_TRAP},
    {1, 6, 93, SKILL_PLAY_DIVINE_PIERCING},
    {1, 6, 94, SKILL_PLAY_DIVINE_PIERCING2},
    {1, 6, 95, SKILL_PLAY_DIVINE_PIERCING3},
    {1, 6, 98, SKILL_PLAY_SWORD_OF_JUSTICE},
    {1, 6, 99, SKILL_PLAY_SOUL_BREAKER},
    {1, 6, 100, SKILL_PLAY_CRESCENT_MOON},
    {1, 6, 101, SKILL_PLAY_SAINT_BLADE},
    {1, 6, 102, SKILL_PLAY_HOLY_BENEDIC},
    {2, 5, 107, SKILL_PLAY_WINDY},
    {2, 5, 118, SKILL_PLAY_VENGEANCE},
    {2, 5, 119, SKILL_PLAY_TALARIA},
    {2, 5, 120, SKILL_PLAY_GALAXY_COUP},
    {2, 5, 121, SKILL_PLAY_SUMMON_ARCUDA},
    {2, 5, 122, SKILL_PLAY_SNIPPY_FEAR},
    {3, 7, 154, SKILL_PLAY_DANCING_SWORD},
    {3, 7, 158, SKILL_PLAY_METEO},
    {3, 7, 159, SKILL_PLAY_SILRAPHIM},
    {3, 7, 160, SKILL_PLAY_VIS_TENUS},
    {3, 7, 161, SKILL_PLAY_PRIMA_IGNIS},
    {3, 7, 162, SKILL_PLAY_THIRD_ANIMA},
    {5, 8, 138, SKILL_PLAY_SUMMON_MUSPELL},
    {5, 8, 135, SKILL_PLAY_GLACIAL_SPIKE},
    {5, 8, 139, SKILL_PLAY_SPIRIT_IMPACT},
    {5, 8, 140, SKILL_PLAY_PIERCING_ICE},
    {5, 8, 141, SKILL_PLAY_SUMMON_RAMIEL},
    {5, 8, 142, SKILL_PLAY_BLESSING_KRISHNA},
    {6, JOBCODE_ASSASSIN, 163, SKILL_PLAY_STINGER},
    {6, JOBCODE_ASSASSIN, 164, SKILL_PLAY_RUNNING_HIT},
    {6, JOBCODE_ASSASSIN, 166, SKILL_PLAY_WISP},
    {6, JOBCODE_ASSASSIN, 167, SKILL_PLAY_VENOM_TALON},
    {6, JOBCODE_ASSASSIN, 168, SKILL_PLAY_ALAS},
    {6, JOBCODE_ASSASSIN, 169, SKILL_PLAY_SOUL_SHOCK},
    {6, JOBCODE_ASSASSIN, 171, SKILL_PLAY_SORE_SWORD},
    {6, JOBCODE_ASSASSIN, 172, SKILL_PLAY_BEAT_UP},
    {6, JOBCODE_ASSASSIN, 173, SKILL_PLAY_INPES},
    {6, JOBCODE_ASSASSIN, 174, SKILL_PLAY_BLIND},
    {6, JOBCODE_ASSASSIN, 175, SKILL_PLAY_FROST_WIND},
    {6, JOBCODE_ASSASSIN, 177, SKILL_PLAY_POLLUTION},
    {6, JOBCODE_ASSASSIN, 178, SKILL_PLAY_PASTING_SHADOW},
    {7, JOBCODE_SHAMAN, 183, SKILL_PLAY_DARK_BOLT},
    {7, JOBCODE_SHAMAN, 184, SKILL_PLAY_DARK_WAVE},
    {7, JOBCODE_SHAMAN, 185, SKILL_PLAY_CURSE_LAZY},
    {7, JOBCODE_SHAMAN, 187, SKILL_PLAY_SPIRITUAL_FLARE},
    {7, JOBCODE_SHAMAN, 188, SKILL_PLAY_SOUL_MANACLE},
    {7, JOBCODE_SHAMAN, 189, SKILL_PLAY_CHASING_HUNT},
    {7, JOBCODE_SHAMAN, 190, SKILL_PLAY_ADVENT_MIGAL},
    {7, JOBCODE_SHAMAN, 191, SKILL_PLAY_RAIN_MAKER},
    {7, JOBCODE_SHAMAN, 192, SKILL_PLAY_LAND_OF_GHOST},
    {7, JOBCODE_SHAMAN, 193, SKILL_PLAY_HAUNT},
    {7, JOBCODE_SHAMAN, 194, SKILL_PLAY_SCRATCH},
    {7, JOBCODE_SHAMAN, 195, SKILL_PLAY_RECALL_BLOODYKNIGHT},
    {7, JOBCODE_SHAMAN, 196, SKILL_PLAY_JUDGEMENT},
    {7, JOBCODE_SHAMAN, 197, SKILL_PLAY_ADVENT_MIDRANDA},
    {7, JOBCODE_SHAMAN, 198, SKILL_PLAY_MOURNING_OF_PRAY},
    {6, JOBCODE_ASSASSIN, 179, SKILL_PLAY_SHADOW_BOMB},
    {6, JOBCODE_ASSASSIN, 180, SKILL_PLAY_RISING_SLASH},
    {6, JOBCODE_ASSASSIN, 181, SKILL_PLAY_VIOLENT_STAB},
    {6, JOBCODE_ASSASSIN, 182, SKILL_PLAY_STORM},
    {7, JOBCODE_SHAMAN, 199, SKILL_PLAY_CREED},
    {7, JOBCODE_SHAMAN, 200, SKILL_PLAY_PRESS_OF_DEITY},
    {7, JOBCODE_SHAMAN, 201, SKILL_PLAY_GHOSTLY_NAIL},
    {8, JOBCODE_MARTIALARTIST, 220, SKILL_PLAY_HUNTING_HAWK},
    {8, JOBCODE_MARTIALARTIST, 221, SKILL_PLAY_LINE_BREAK},
    {8, JOBCODE_MARTIALARTIST, 222, SKILL_PLAY_HARD_TRAINING},
};
}

// A node's world transform from its chain alone is the full pose's, bit for bit: weapon trails, sockets and the
// effects bound to bones read it.
void NodeTransformsMatchFullPose()
{
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Automatic;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.preferCompiled = true;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    options.contentRoot = std::filesystem::current_path();
    smLib3d::Matrix root;
    const double angle = 0.7;
    root(0, 0) = std::cos(angle); root(0, 2) = std::sin(angle);
    root(2, 0) = -std::sin(angle); root(2, 2) = std::cos(angle);
    root(0, 3) = 1234.5; root(1, 3) = -20.25; root(2, 3) = 777.0;
    unsigned compared = 0;
    std::vector<std::shared_ptr<const smLib3d::Model>> models;
    for (const char *name : {"char/npc/Ahin/Ahin", "char/monster/Acero/Acero"})
    {
        options.skeleton = std::filesystem::path(std::string(name) + ".smb");
        const auto model = std::make_shared<const smLib3d::Model>(
            smLib3d::Load(std::string(name) + ".smd", options).asset);
        models.push_back(model);
        const auto &data = model->Data();
        Require(!data.animations.empty() && data.nodes.size() > 10, "Node transform fixture has no animated skeleton");
        smLib3d::Pose pose(model);
        const double duration = data.animations[0].duration;
        for (const double seconds : {0.0, 0.37, duration * 0.5, duration, duration * 1.3})
            for (const bool loop : {false, true})
                for (const auto rotationEnd : {std::optional<double>{}, std::optional<double>(duration * 0.4)})
                {
                    pose.Evaluate(0, seconds, root, loop, rotationEnd);
                    for (smLib3d::Index node = 0; node < data.nodes.size(); ++node, ++compared)
                    {
                        const auto world = smLib3d::Pose::EvaluateNodeWorld(*model, node, 0, seconds, root, loop,
                            rotationEnd);
                        Require(std::memcmp(world.values.data(), pose.World()[node].values.data(),
                            sizeof(double) * world.values.size()) == 0,
                            "A node's chain evaluation differs from the full pose");
                    }
                }
        const auto still = smLib3d::Pose::EvaluateNodeWorld(*model, data.nodes.size() - 1, smLib3d::NoIndex, 0.0, root);
        pose.Evaluate(smLib3d::NoIndex, 0.0, root);
        Require(std::memcmp(still.values.data(), pose.World().back().values.data(), sizeof(double) * still.values.size()) == 0,
            "A node's rest chain differs from the full pose");
    }
    std::cout << compared << " node transforms matched their full poses bit for bit.\n";

    // A head built on the body's skeleton (its nodes and shared tracks, other meshes) takes the body's evaluation.
    smLib3d::Asset headAsset = models[0]->Data();
    headAsset.meshes.clear();
    const auto head = std::make_shared<const smLib3d::Model>(std::move(headAsset));
    Require(smLib3d::Pose::SameEvaluation(*models[0], *head) && !smLib3d::Pose::SameEvaluation(*models[0], *models[1]),
        "A shared skeleton was not recognized, or another skeleton was");
    smLib3d::Pose body(models[0]), adopted(head), evaluated(head);
    body.Evaluate(0, 0.37, root, false);
    evaluated.Evaluate(0, 0.37, root, false);
    adopted.AdoptEvaluation(body);
    for (std::size_t node = 0; node < adopted.World().size(); ++node)
        Require(adopted.World()[node].values == evaluated.World()[node].values &&
            adopted.SkinMatrices()[node].values == evaluated.SkinMatrices()[node].values &&
            adopted.InverseSkinMatrices()[node].values == evaluated.InverseSkinMatrices()[node].values,
            "An adopted evaluation differs from the head's own");

    // A pose's revision changes with every change of its matrices, to a value no other pose had; a copy keeps it.
    std::vector<std::uint64_t> revisions{body.Revision(), adopted.Revision(), evaluated.Revision()};
    const auto changed = [&](const smLib3d::Pose &pose) {
        const bool fresh = std::find(revisions.begin(), revisions.end(), pose.Revision()) == revisions.end();
        revisions.push_back(pose.Revision());
        return fresh;
    };
    Require(std::set<std::uint64_t>(revisions.begin(), revisions.end()).size() == revisions.size(),
        "Two poses share a revision");
    body.Evaluate(0, 0.5, root, false);
    Require(changed(body), "An evaluation kept the pose's revision");
    body.SetRootTransform(root);
    Require(changed(body), "A root transform kept the pose's revision");
    adopted.AdoptEvaluation(body);
    Require(changed(adopted), "An adopted evaluation kept the pose's revision");
    body.SetNodeWorldTransform(1, body.World()[1]);
    Require(changed(body), "A node constraint kept the pose's revision");
    const smLib3d::Pose other(models[0]);
    body.Blend(other, 0.5);
    Require(changed(body), "A blend kept the pose's revision");
    const smLib3d::Pose copy = body;
    Require(copy.Revision() == body.Revision(), "A copy changed the revision of the same matrices");
}

int RunAnimationSkillTests()
{
    NodeTransformsMatchFullPose();
    using namespace Priston::Game;
    Require(AnimationWeaponCode(0) == 0, "Unarmed animation identity changed");
    const DWORD newTiers[][2] = {
        {sinWA1 | sin32, sinWA1 | sin31}, {sinWC1 | sin31, sinWC1 | sin30},
        {sinWH1 | sin33, sinWH1 | sin32}, {sinWM1 | sin33, sinWM1 | sin32},
        {sinWP1 | sin32, sinWP1 | sin31}, {sinWS1 | sin33, sinWS1 | sin32},
        {sinWS2 | sin35, sinWS2 | sin34}, {sinWT1 | sin32, sinWT1 | sin31},
    };
    for (const auto& tier : newTiers)
        Require(AnimationWeaponCode(tier[0]) == tier[1],
            "New tier did not retain its preceding compatible animation identity");
    for (DWORD code : {sinWC1 | sin05, sinWC1 | sin08, sinWM1 | sin26})
        Require(AnimationWeaponCode(code) == code, "Authored weapon subtype changed");
    Require(AnimationWeaponCode(sinWM1 | sin51) == (sinWM1 | sin20) &&
        AnimationWeaponCode(sinWM1 | sin52) == (sinWM1 | sin22) &&
        AnimationWeaponCode(sinWM1 | sin53) == (sinWM1 | sin23), "Timed weapon model aliases changed");
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    GameMode = 0;
    unsigned selected = 0;
    unsigned normalAttacks = 0;
    unsigned equipmentPoses = 0;
    for (int catalog = 1; catalog <= 8; ++catalog)
    {
        char path[64];
        std::snprintf(path, sizeof(path), "char/tmABCD/M%d%s.inx", catalog, catalog == 6 ? "bip" : "Bip");
        auto raw = std::make_unique<smMODELINFO>();
        auto model = std::make_unique<smMODELINFO>();
        const auto bytes = std::filesystem::file_size(path);
        Require(Priston::ModelIndex::Read(path, bytes, *raw), "Cannot read shipped player INX");
        auto bound = std::make_unique<smMODELINFO>(*raw);
        Require(BindAnimationItems(path, bytes, *bound), "Cannot bind shipped player weapon filters");
        std::replace(std::begin(path), std::end(path), '/', '\\');
        Require(smModelDecode(path, model.get()), "Cannot decode shipped player INX");
        Require(!NormalizeImportedAnimationSkills(path, bytes, *model), "Import conversion is not idempotent");
        Require(raw->MotionCount == model->MotionCount, "Conversion changed motion count");
        for (unsigned i = 0; i < model->MotionCount; ++i)
        {
            const auto& before = raw->MotionInfo[i];
            const auto& after = model->MotionInfo[i];
            Require(std::equal(std::begin(before.EventFrame), std::end(before.EventFrame), std::begin(after.EventFrame)), "Conversion changed skill event timing");
            Require(before.MotionFrame == after.MotionFrame && before.dwJobCodeBit == after.dwJobCodeBit &&
                    before.ItemCodeCount == after.ItemCodeCount && before.MapPosition == after.MapPosition &&
                    std::equal(std::begin(bound->MotionInfo[i].ItemCodeList), std::end(bound->MotionInfo[i].ItemCodeList), std::begin(after.ItemCodeList)), "Decoder did not publish bound animation eligibility");
            for (int j = 0; j < after.ItemCodeCount; ++j)
            {
                Require(after.ItemCodeList[j] == UnarmedMotionItem ||
                    after.ItemCodeList[j] == UnavailableMotionItem ||
                    (after.ItemCodeList[j] < MAX_ITEM && sItem[after.ItemCodeList[j]].CODE),
                    "Weapon reference escaped the runtime catalogue");
                const unsigned reference = before.ItemCodeList[j];
                if (reference == 207 || reference == 223 || reference == 240 || reference == 241 ||
                    (reference >= 257 && reference < WholeFamilyFirstReference) ||
                    (reference >= WholeFamilyFirstReference + 3 * WholeFamilyLength && reference != UnarmedMotionItem))
                    Require(after.ItemCodeList[j] == UnavailableMotionItem,
                        "Unidentified asset reference was assigned a regular item identity");
                if (reference >= WholeFamilyFirstReference && reference < WholeFamilyFirstReference + 3 * WholeFamilyLength)
                {
                    static const char* const newer[] = {"WN1", "WD1", "WV1"};
                    const unsigned offset = reference - WholeFamilyFirstReference;
                    char category[16];
                    std::snprintf(category, sizeof(category), "%s%02u", newer[offset / WholeFamilyLength],
                        offset % WholeFamilyLength + 1);
                    int item = -1;
                    for (int index = 0; index < MAX_ITEM && item < 0; ++index)
                        if (lstrcmpi(category, sItem[index].LastCategory) == 0) item = index;
                    Require(after.ItemCodeList[j] == (item < 0 ? UnavailableMotionItem : item),
                        "A newer-class weapon reference resolved to another item");
                }
            }
            if (catalog <= 7)
                for (auto index : after.SkillCodeList)
                    Require(index < SkillDataCodeCount, "Imported skill escaped the runtime table");
        }
        actor->smMotionInfo = model.get();
        if (catalog == 1)
        {
            actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
            actor->AttackSkil = 0;
            for (std::size_t index = 0; index < MAX_ITEM; ++index)
            {
                const auto code = sItem[index].CODE;
                if ((code & sinITEM_MASK1) != sinITEM_WEAPON || ExclusiveWeaponJob(code)) continue;
                actor->dwActionItemCode = code;
                for (int variation = 0; variation < 16; ++variation)
                {
                    Require(actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK) > 0,
                        "Registered weapon has no Mechanician normal attack");
                    const auto& attack = *actor->MotionInfo;
                    const int expectedItem = GetSinItemNumFromCode(AnimationWeaponCode(code));
                    const bool compatible = std::any_of(attack.ItemCodeList,
                        attack.ItemCodeList + attack.ItemCodeCount, [&](unsigned reference) {
                            return reference < MAX_ITEM && sItem[reference].CODE &&
                                (sItem[reference].CODE & sinITEM_MASK2) == (code & sinITEM_MASK2) &&
                                sItem[reference].Class == sItem[expectedItem].Class &&
                                sItem[reference].WeaponClass == sItem[expectedItem].WeaponClass;
                        });
                    Require(compatible, "Normal attack crossed weapon family or handedness");
                    ++normalAttacks;
                    if ((code & sinITEM_MASK2) == sinWC1)
                    {
                        const int expected = code == (sinWC1 | sin05) || code == (sinWC1 | sin08) ? 65 : 64;
                        if (actor->action != expected)
                            std::cerr << sItem[index].LastCategory << " motion=" << actor->action << " expected=" << expected << '\n';
                        Require(actor->action == expected, "Claw selected another weapon's normal attack");
                    }
                }
            }
            auto altered = std::make_unique<smMODELINFO>(*raw);
            ++altered->MotionInfo[64].ItemCodeList[0];
            auto snapshot = std::make_unique<smMODELINFO>(*altered);
            Require(!BindAnimationItems(path, bytes, *altered) &&
                std::memcmp(altered.get(), snapshot.get(), sizeof(smMODELINFO)) == 0,
                "Unknown player filter layout was silently rebound");
            Require(BindAnimationItems("monster.inx", bytes, *altered) &&
                std::memcmp(altered.get(), snapshot.get(), sizeof(smMODELINFO)) == 0,
                "Unrelated model was rebound");
            altered->MotionCount = MOTION_INFO_MAX + 1;
            Require(!BindAnimationItems(path, bytes, *altered), "Oversized motion array accepted");
            *altered = *raw;
            altered->MotionInfo[64].ItemCodeCount = MOTION_TOOL_MAX + 1;
            Require(!BindAnimationItems(path, bytes, *altered), "Oversized weapon list accepted");
            altered->MotionInfo[64].ItemCodeCount = -2;
            Require(!BindAnimationItems(path, bytes, *altered), "Invalid negative weapon count accepted");
            actor->dwActionItemCode = 0;
            struct ReferenceCase { unsigned reference; const char* category; };
            const ReferenceCase references[] = {
                {15, "WC101"}, {17, "WC103"}, {19, "WC105"}, {22, "WC108"},
                {145, "WC116"}, {153, "WC124"}, {160, "WH117"}, {169, "WH126"},
                {176, "WM117"}, {185, "WM126"}, {208, "WS118"}, {224, "WS219"},
                {233, "WS228"}, {242, "WT117"},
                {144, "WA131"}, {159, "WC130"}, {175, "WH132"}, {191, "WM132"},
                {206, "WP131"}, {222, "WS132"}, {239, "WS234"}, {256, "WT131"},
            };
            for (const auto& reference : references)
            {
                int expectedItem = -1;
                for (int index = 0; index < MAX_ITEM; ++index)
                    if (lstrcmpi(reference.category, sItem[index].LastCategory) == 0)
                    {
                        expectedItem = index;
                        break;
                    }
                Require(expectedItem >= 0, "Reference test item is not registered");
                bool found = false;
                for (unsigned i = 0; i < raw->MotionCount; ++i)
                    for (int j = 0; j < raw->MotionInfo[i].ItemCodeCount; ++j)
                        if (raw->MotionInfo[i].ItemCodeList[j] == reference.reference)
                        {
                            found = true;
                            Require(model->MotionInfo[i].ItemCodeList[j] == expectedItem,
                                "Imported reference resolved to the wrong registered item");
                        }
                Require(found, "Reference test is not exercised by the asset");
            }
        }
        struct WeaponClassCase { int catalog, job; DWORD code; };
        const WeaponClassCase equipped[] = {
            {1, JOBCODE_FIGHTER, sinWA1 | sin01},
            {1, JOBCODE_MECHANICIAN, sinWC1 | sin03},
            {1, JOBCODE_KNIGHT, sinWS2 | sin01},
            {2, JOBCODE_ARCHER, sinWS1 | sin01},
            {2, JOBCODE_ATALANTA, sinWT1 | sin01},
            {4, JOBCODE_PIKEMAN, sinWP1 | sin04},
            {3, JOBCODE_MAGICIAN, sinWM1 | sin01},
            {5, JOBCODE_PRIESTESS, sinWM1 | sin04},
            {6, JOBCODE_ASSASSIN, sinWD1 | sin01},
            {6, JOBCODE_ASSASSIN, sinWD1 | sin29},
            {7, JOBCODE_SHAMAN, sinWN1 | sin01},
            {7, JOBCODE_SHAMAN, sinWN1 | sin29},
            {8, JOBCODE_MARTIALARTIST, sinWV1 | sin01},
            {8, JOBCODE_MARTIALARTIST, sinWV1 | sin28},
        };
        for (const auto& weapon : equipped)
        {
            if (weapon.catalog != catalog) continue;
            actor->smCharInfo.JOB_CODE = weapon.job;
            actor->AttackSkil = 0;
            actor->dwActionItemCode = weapon.code;
            for (int repeat = 0; repeat < 32; ++repeat)
            {
                Require(actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK) > 0,
                    "Supported class has no equipped normal attack");
                const auto& motion = *actor->MotionInfo;
                const int item = GetSinItemNumFromCode(weapon.code);
                Require(std::find(motion.ItemCodeList, motion.ItemCodeList + motion.ItemCodeCount, item) !=
                    motion.ItemCodeList + motion.ItemCodeCount, "Normal attack did not match the equipped weapon");
                ++normalAttacks;
            }
        }
        if (catalog == 5)
        {
            actor->smCharInfo.JOB_CODE = JOBCODE_PRIESTESS;
            actor->dwActionItemCode = sinWM1 | sin33;
            // WM133 must use the same authored two-hand clips as WM104.
            // In particular, raw reference 275 belongs to a one-hand group.
            for (DWORD state : {CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK,
                CHRMOTION_STATE_RUN, CHRMOTION_STATE_ATTACK})
            {
                actor->AttackSkil = 0;
                Require(actor->SetMotionFromCode(state) > 0, "WM133 has no equipment motion");
                Require(SharesAuthoredClip(*raw, *model, *actor->MotionInfo, 49),
                    "WM133 selected a one-hand clip instead of the authored staff clip");
            }
        }
        if (catalog == 3 || catalog == 5)
        {
            actor->smCharInfo.JOB_CODE = catalog == 3 ? JOBCODE_MAGICIAN : JOBCODE_PRIESTESS;
            for (DWORD code : {sinWM1 | sin26, sinWM1 | sin51, sinWM1 | sin52})
                for (DWORD state : {CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK,
                    CHRMOTION_STATE_RUN, CHRMOTION_STATE_ATTACK})
                {
                    actor->dwActionItemCode = code;
                    actor->AttackSkil = 0;
                    Require(actor->SetMotionFromCode(state) > 0, "One-hand wand lost its motion");
                    Require(SharesAuthoredClip(*raw, *model, *actor->MotionInfo, 46),
                        "One-hand wand selected a staff clip");
                }
        }
        // Exercise every added weapon in its class's shipped animation table.
        // Identity is exact when supplied by the INX; the existing selection
        // path may otherwise use only same-family/handedness/attack-mode filters.
        const auto checkAddedWeapons = [&](const auto& additions) {
            for (const auto& addition : additions)
            {
                for (const auto& weapon : equipped)
                {
                    if (weapon.catalog != catalog) continue;
                    const auto family = addition.code & sinITEM_MASK2;
                    const bool sameFamily = family == (weapon.code & sinITEM_MASK2);
                    const bool mechanicHammer = weapon.job == JOBCODE_MECHANICIAN && family == sinWH1;
                    if (!sameFamily && !mechanicHammer) continue;
                    const int item = GetSinItemNumFromCode(addition.code);
                    Require(item >= 0 && item < MAX_ITEM && sItem[item].CODE == addition.code,
                        "New attack fixture is not registered");
                    actor->smCharInfo.JOB_CODE = weapon.job;
                    actor->AttackSkil = 0;
                    actor->dwActionItemCode = addition.code;
                    for (int repeat = 0; repeat < 32; ++repeat)
                    {
                        Require(actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK) > 0,
                            "New weapon has no normal attack for its class");
                        const auto& motion = *actor->MotionInfo;
                        const bool compatible = std::any_of(motion.ItemCodeList,
                            motion.ItemCodeList + motion.ItemCodeCount, [&](unsigned reference) {
                                return reference < MAX_ITEM && sItem[reference].CODE &&
                                    (sItem[reference].CODE & sinITEM_MASK2) == family &&
                                    sItem[reference].Class == sItem[item].Class &&
                                    sItem[reference].WeaponClass == sItem[item].WeaponClass;
                            });
                        if (!compatible)
                            std::cerr << addition.category << " job=" << weapon.job
                                << " motion=" << actor->action << '\n';
                        Require(compatible, "New weapon selected another family's or handedness's attack");
                        const bool authored = SharesAuthoredClip(*raw, *model, motion, AuthoredWeaponReference(family));
                        if (!authored)
                            std::cerr << addition.category << " job=" << weapon.job
                                << " attack motion=" << actor->action << '\n';
                        Require(authored,
                            "New weapon attack differs from the independently authored weapon clip");
                        ++normalAttacks;
                    }
                    for (DWORD state : {CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK, CHRMOTION_STATE_RUN})
                        for (int repeat = 0; repeat < 16; ++repeat)
                        {
                            actor->AttackSkil = 0;
                            Require(actor->SetMotionFromCode(state) > 0, "New weapon has no equipment pose");
                            const bool authored = SharesAuthoredClip(*raw, *model, *actor->MotionInfo,
                                AuthoredWeaponReference(family));
                            if (!authored)
                                std::cerr << addition.category << " job=" << weapon.job
                                    << " state=" << state << " motion=" << actor->action << '\n';
                            Require(authored, "New weapon pose differs from the independently authored weapon clip");
                            ++equipmentPoses;
                        }
                }
            }
        };
        checkAddedWeapons(WikiMeleeWeaponsFixtures::Added);
        checkAddedWeapons(WikiRangedWeaponsFixtures::Added);
        checkAddedWeapons(WikiMagicWeaponsFixtures::Added);
        actor->dwActionItemCode = 0;
        for (const auto& skill : cases)
        {
            if (skill.catalog != catalog) continue;
            actor->smCharInfo.JOB_CODE = skill.job;
            actor->AttackSkil = skill.play | (1 << 8);
            Require(actor->SetMotionFromCode(CHRMOTION_STATE_SKILL) > 0, "Supported skill has no animation");
            const auto& codes = raw->MotionInfo[actor->action].SkillCodeList;
            if (std::find(std::begin(codes), std::end(codes), skill.imported) == std::end(codes))
                std::cerr << "catalog=" << catalog << " job=" << skill.job << " imported=" << skill.imported << " play=" << skill.play << " action=" << actor->action << " actual=" << unsigned(codes[0]) << "," << unsigned(codes[1]) << "\n";
            Require(std::find(std::begin(codes), std::end(codes), skill.imported) != std::end(codes), "Selected another skill's animation");
            Require(actor->MotionInfo->EventFrame[0] > 0, "Selected skill has no effect event");
            if (skill.play == SKILL_PLAY_SPARK_SHIELD)
                Require(actor->MotionInfo->StartFrame == 724 && actor->MotionInfo->EndFrame == 774 && actor->MotionInfo->EventFrame[0] == 5600, "Spark Shield cast/event changed");
            ++selected;
        }
        actor->smMotionInfo = nullptr;
        actor->MotionInfo = nullptr;
    }
    auto primary = std::make_unique<smMODELINFO>();
    auto secondary = std::make_unique<smMODELINFO>();

    secondary->MotionCount = 2;
    secondary->MotionInfo[0].State = secondary->MotionInfo[1].State = CHRMOTION_STATE_SKILL;
    secondary->MotionInfo[0].SkillCodeList[0] = 1; // Extreme Shield
    secondary->MotionInfo[1].SkillCodeList[0] = 11; // Spark Shield
    actor->smMotionInfo = primary.get();
    actor->smMotionInfo2 = secondary.get();
    actor->HeadModel = std::make_shared<Priston::Assets::CharacterModel>();
    actor->AnimDispMode = 1;
    actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
    actor->AttackSkil = SKILL_PLAY_SPARK_SHIELD | (1 << 8);
    Require(actor->SetMotionFromCode(CHRMOTION_STATE_SKILL) == 1 && actor->action == 1,
            "Secondary model selected an unrelated skill animation");
    actor->AttackSkil = SKILL_PLAY_METAL_GOLEM | (1 << 8);
    Require(!actor->SetMotionFromCode(CHRMOTION_STATE_SKILL), "Missing skill selected a random secondary animation");
    actor->AnimDispMode = 0;
    primary->MotionCount = 2;
    primary->MotionInfo[0].State = primary->MotionInfo[1].State = CHRMOTION_STATE_ATTACK;
    primary->MotionInfo[0].ItemCodeCount = primary->MotionInfo[1].ItemCodeCount = 1;
    primary->MotionInfo[0].ItemCodeList[0] = 255; // Valid word index, not the byte-format sentinel.
    primary->MotionInfo[1].ItemCodeList[0] = UnarmedMotionItem;
    actor->dwActionItemCode = 0;
    actor->AttackSkil = 0;
    Require(actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK) > 0 && actor->action == 1,
        "16-bit reference 255 was treated as unarmed");
    primary->MotionInfo[0].ItemCodeList[0] = UnavailableMotionItem;
    actor->dwActionItemCode = sinWC1 | sin03;
    Require(!actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK),
        "Missing equipped filter selected an unarmed or arbitrary attack");
    primary->MotionInfo[0].ItemCodeCount = 0;
    Require(actor->SetMotionFromCode(CHRMOTION_STATE_ATTACK) > 0 && actor->action == 0,
        "Unfiltered actor attack was rejected");
    actor->smMotionInfo = actor->smMotionInfo2 = nullptr;
    Require(actor->FindMotionCountFromCode(CHRMOTION_STATE_WALK) == 0, "Missing NPC animation table was dereferenced");
    actor->HeadModel.reset();
    actor->MotionInfo = nullptr;
    smMOTIONINFO malformed{};
    std::fill(std::begin(malformed.SkillCodeList), std::end(malformed.SkillCodeList), 255);
    Require(!MotionSupportsSkill(malformed, SKILL_PLAY_SPARK_SHIELD), "Out-of-range skill index accepted");
    malformed.SkillCodeList[MOTION_SKIL_MAX - 1] = 11;
    Require(MotionSupportsSkill(malformed, SKILL_PLAY_SPARK_SHIELD), "Full eight-entry list lost its last skill");
    malformed.SkillCodeList[0] = 0;
    Require(!MotionSupportsSkill(malformed, SKILL_PLAY_SPARK_SHIELD), "Search ignored the list terminator");
    auto legacy = std::make_unique<smMODELINFO>();
    legacy->MotionCount = 1;
    legacy->MotionInfo[0].SkillCodeList[0] = 12;
    legacy->MotionInfo[0].SkillCodeList[1] = 15;
    Require(!NormalizeImportedAnimationSkills("M1Bip.inx", Priston::ModelIndex::LegacyFileSize52, *legacy), "Legacy INX was converted");
    Require(!NormalizeImportedAnimationSkills("Monster.inx", Priston::ModelIndex::LegacyFileSize104, *legacy), "Unrelated INX was converted");
    legacy->MotionCount = 2;
    legacy->MotionInfo[1].SkillCodeList[0] = 11; // Unsupported imported skill.
    legacy->MotionInfo[1].SkillCodeList[1] = 12; // Spark Shield must survive it.
    legacy->MotionInfo[1].SkillCodeList[2] = 255;
    legacy->MotionInfo[1].SkillCodeList[3] = 15;
    Require(NormalizeImportedAnimationSkills("CHAR\\tmABCD\\M1BIP.INX", Priston::ModelIndex::LegacyFileSize104, *legacy), "Known imported catalog was not recognized");
    Require(legacy->MotionInfo[1].SkillCodeList[0] == 11 && legacy->MotionInfo[1].SkillCodeList[1] == 14 &&
            legacy->MotionInfo[1].SkillCodeList[2] == 0, "Unsupported entries hid a supported skill");
    std::cout << normalAttacks << " equipped normal attacks, " << equipmentPoses << " equipment poses and " << selected
        << " skill selections across eight supported classes passed; eight weapon catalogs bounded.\n";
    return 0;
}
