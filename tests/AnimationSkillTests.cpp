#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/skills/AnimationSkillCatalog.h"
#include "smLib3d/ModelIndex.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
struct SkillCase { int catalog; int job; unsigned imported; unsigned play; };
// Exercise the actual model decoder and animation selector for every supported
// class, including the shared body and all three Divine Piercing variants.
const SkillCase cases[] = {
    {1, 2, 12, SKILL_PLAY_SPARK_SHIELD},
    {1, 2, 13, SKILL_PLAY_IMPULSION},
    {1, 2, 14, SKILL_PLAY_COMPULSION},
    {1, 2, 15, SKILL_PLAY_MAGNETIC_SPHERE},
    {1, 2, 16, SKILL_PLAY_METAL_GOLEM},
    {1, 1, 30, SKILL_PLAY_AVANGING_CRASH},
    {1, 1, 33, SKILL_PLAY_DESTROYER},
    {4, 4, 52, SKILL_PLAY_CHAIN_LANCE},
    {4, 4, 56, SKILL_PLAY_SHADOW_MASTER},
    {2, 3, 66, SKILL_PLAY_FALCON},
    {2, 3, 76, SKILL_PLAY_FORCE_OF_NATURE},
    {1, 6, 93, SKILL_PLAY_DIVINE_PIERCING},
    {1, 6, 94, SKILL_PLAY_DIVINE_PIERCING2},
    {1, 6, 95, SKILL_PLAY_DIVINE_PIERCING3},
    {1, 6, 98, SKILL_PLAY_SWORD_OF_JUSTICE},
    {2, 5, 107, SKILL_PLAY_WINDY},
    {2, 5, 118, SKILL_PLAY_VENGEANCE},
    {3, 7, 154, SKILL_PLAY_DANCING_SWORD},
    {3, 7, 158, SKILL_PLAY_METEO},
    {5, 8, 138, SKILL_PLAY_SUMMON_MUSPELL},
    {5, 8, 135, SKILL_PLAY_GLACIAL_SPIKE},
};
}

int RunAnimationSkillTests()
{
    using namespace Priston::Game;
    auto actor = std::make_unique<smCHAR>();
    actor->OnStageField = -1;
    GameMode = 0;
    unsigned selected = 0;
    for (int catalog = 1; catalog <= 7; ++catalog)
    {
        char path[64];
        std::snprintf(path, sizeof(path), "char/tmABCD/M%d%s.inx", catalog, catalog == 6 ? "bip" : "Bip");
        auto raw = std::make_unique<smMODELINFO>();
        auto model = std::make_unique<smMODELINFO>();
        const auto bytes = std::filesystem::file_size(path);
        Require(Priston::ModelIndex::Read(path, bytes, *raw), "Cannot read shipped player INX");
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
                    std::equal(std::begin(before.ItemCodeList), std::end(before.ItemCodeList), std::begin(after.ItemCodeList)), "Conversion changed animation eligibility");
            for (auto index : after.SkillCodeList)
                Require(index < SkillDataCodeCount, "Imported skill escaped the runtime table");
        }
        actor->smMotionInfo = model.get();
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
    smDPAT secondaryPattern{};
    secondary->MotionCount = 2;
    secondary->MotionInfo[0].State = secondary->MotionInfo[1].State = CHRMOTION_STATE_SKILL;
    secondary->MotionInfo[0].SkillCodeList[0] = 1; // Extreme Shield
    secondary->MotionInfo[1].SkillCodeList[0] = 11; // Spark Shield
    actor->smMotionInfo = primary.get();
    actor->smMotionInfo2 = secondary.get();
    actor->lpDinaPattern2 = &secondaryPattern;
    actor->AnimDispMode = 1;
    actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
    actor->AttackSkil = SKILL_PLAY_SPARK_SHIELD | (1 << 8);
    Require(actor->SetMotionFromCode(CHRMOTION_STATE_SKILL) == 1 && actor->action == 1,
            "Secondary model selected an unrelated skill animation");
    actor->AttackSkil = SKILL_PLAY_METAL_GOLEM | (1 << 8);
    Require(!actor->SetMotionFromCode(CHRMOTION_STATE_SKILL), "Missing skill selected a random secondary animation");
    actor->smMotionInfo = actor->smMotionInfo2 = nullptr;
    Require(actor->FindMotionCountFromCode(CHRMOTION_STATE_WALK) == 0, "Missing NPC animation table was dereferenced");
    actor->lpDinaPattern2 = nullptr;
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
    legacy->MotionInfo[1].SkillCodeList[0] = 17; // Unsupported imported skill.
    legacy->MotionInfo[1].SkillCodeList[1] = 12; // Spark Shield must survive it.
    legacy->MotionInfo[1].SkillCodeList[2] = 255;
    legacy->MotionInfo[1].SkillCodeList[3] = 15;
    Require(NormalizeImportedAnimationSkills("CHAR\\tmABCD\\M1BIP.INX", Priston::ModelIndex::LegacyFileSize104, *legacy), "Known imported catalog was not recognized");
    Require(legacy->MotionInfo[1].SkillCodeList[0] == 11 && legacy->MotionInfo[1].SkillCodeList[1] == 14 &&
            legacy->MotionInfo[1].SkillCodeList[2] == 0, "Unsupported entries hid a supported skill");
    std::cout << selected << " skill selections across eight classes passed; seven catalogs bounded.\n";
    return 0;
}
