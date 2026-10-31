#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}

bool CanTakeSpec(const sDEF_ITEMINFO &definition, int job)
{
    const JOB_DATA_CODE *data = GetJobDataCode(job, 0);
    if (!data) return false;
    for (int i = 0; i < definition.JobBitCodeRandomCount; ++i)
        if (definition.dwJobBitCode_Random[i] == data->JobBitCode) return true;
    return data->JobBitCode == definition.Item.JobCodeMask;
}

// No roll of the same item and spec beats the perfect one.
std::string Beaten(const sITEMINFO &perfect, const sITEMINFO &roll)
{
    constexpr float epsilon = 1e-4f;
    if (roll.Damage[0] > perfect.Damage[0] || roll.Damage[1] > perfect.Damage[1]) return "damage";
    if (roll.Attack_Rating > perfect.Attack_Rating) return "attack rating";
    if (roll.Defence > perfect.Defence) return "defence";
    if (roll.Durability[1] > perfect.Durability[1] || roll.Durability[0] > perfect.Durability[0]) return "durability";
    for (int i = 0; i < 8; ++i)
        if (roll.Resistance[i] > perfect.Resistance[i]) return "resistance";
    const float values[][2] = {{roll.fAbsorb, perfect.fAbsorb}, {roll.fBlock_Rating, perfect.fBlock_Rating},
        {roll.fSpeed, perfect.fSpeed}, {roll.fMana_Regen, perfect.fMana_Regen},
        {roll.fLife_Regen, perfect.fLife_Regen}, {roll.fStamina_Regen, perfect.fStamina_Regen},
        {roll.fIncrease_Life, perfect.fIncrease_Life}, {roll.fIncrease_Mana, perfect.fIncrease_Mana},
        {roll.fIncrease_Stamina, perfect.fIncrease_Stamina}, {roll.JobItem.Add_fAbsorb, perfect.JobItem.Add_fAbsorb},
        {roll.JobItem.Add_fSpeed, perfect.JobItem.Add_fSpeed},
        {roll.JobItem.Add_fMagic_Mastery, perfect.JobItem.Add_fMagic_Mastery},
        {roll.JobItem.Per_Life_Regen, perfect.JobItem.Per_Life_Regen},
        {roll.JobItem.Per_Mana_Regen, perfect.JobItem.Per_Mana_Regen}};
    for (const auto &value : values)
        if (value[0] > value[1] + epsilon) return "rolled attribute";
    if (roll.JobItem.Add_Defence > perfect.JobItem.Add_Defence) return "spec defence";
    if (roll.JobItem.Lev_Attack_Rating > 0 && roll.JobItem.Lev_Attack_Rating < perfect.JobItem.Lev_Attack_Rating)
        return "spec attack rating divisor";
    if (roll.Level < perfect.Level || roll.Strength < perfect.Strength || roll.Spirit < perfect.Spirit ||
        roll.Talent < perfect.Talent || roll.Dexterity < perfect.Dexterity || roll.Health < perfect.Health)
        return "requirement";
    return {};
}
} // namespace

int RunPerfectItemTests()
{
    Require(GetSpecJobCode("Archer") == 3 && GetSpecJobCode("as") == 3 && GetSpecJobCode("Sagittarion") == 3 &&
        GetSpecJobCode("MG") == 7 && GetSpecJobCode("mechanician") == 2 && GetSpecJobCode("8") == 8 &&
        GetSpecJobCode("none") == 0 && GetSpecJobCode("") == 0 && GetSpecJobCode("Assassin") == 9 &&
        GetSpecJobCode("Shaman") == 10 && GetSpecJobCode("MartialArtist") == 11 &&
        GetSpecJobCode("ass") == 9 && GetSpecJobCode("SHA") == 10 && GetSpecJobCode("MA") == 11 && GetSpecJobCode("11") == 11 &&
        GetSpecJobCode("12") == -1 && GetSpecJobCode("Soul Master") == 10 && GetSpecJobCode("Paladin2") == -1,
        "spec names resolve to the wrong job codes");

    std::vector<std::unique_ptr<sDEF_ITEMINFO>> definitions;
    for (const auto &file : std::filesystem::directory_iterator("GameServer/OpenItem"))
    {
        if (!file.is_regular_file() || lstrcmpi(file.path().extension().string().c_str(), ".txt")) continue;
        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = file.path().string();
        if (DecodeItemInfo(path.data(), definition.get()) && definition->Item.CODE && !definition->Item.UniqueItem)
            definitions.push_back(std::move(definition));
    }
    Require(definitions.size() > 1000, "the item fixture is missing");

    int perfectItems = 0;
    for (const auto &definition : definitions)
    {
        const std::string code = std::to_string(definition->Item.CODE);
        for (int job = 0; job <= MAX_JOBNUM; ++job)
        {
            sITEMINFO perfect{};
            const bool allowed = job == 0 || CanTakeSpec(*definition, job);
            Require(job == 0 || DefItemTakesSpec(definition.get(), job) == allowed,
                "DefItemTakesSpec disagrees with the spec pool: " + code);
            Require(CreatePerfectItem(&perfect, definition.get(), job) == (allowed ? TRUE : FALSE),
                "a spec was accepted or refused wrongly: " + code);
            if (!allowed) continue;
            ++perfectItems;
            Require(CheckItemForm(&perfect) && perfect.CODE == definition->Item.CODE,
                "a perfect item failed authentication: " + code);
            const DWORD mask = job ? GetJobDataCode(job, 0)->JobBitCode : 0;
            Require(perfect.JobCodeMask == mask, "a perfect item has the wrong spec: " + code);
            for (int roll = 0; roll < 48; ++roll)
            {
                sITEMINFO item{};
                if (!job && (definition->Item.JobCodeMask || definition->JobBitCodeRandomCount)) NotItemSpecial = 1;
                CreateDefItem(&item, definition.get(), job, 0);
                Require(!job || item.JobCodeMask == mask, "an item made for a class lacks its spec: " + code);
                const std::string beaten = Beaten(perfect, item);
                Require(beaten.empty(), "a random roll beat the perfect item's " + beaten + ": " + code);
            }
        }
    }

    // The bow of the archer's request: WS133 (Verthex Bow) with the Archer spec.
    const auto bow = std::find_if(definitions.begin(), definitions.end(), [](const auto &definition) {
        return definition->Item.CODE == (sinWS1 | sin33);
    });
    Require(bow != definitions.end(), "WS133 is missing from the fixture");
    sITEMINFO archer{};
    Require(CreatePerfectItem(&archer, bow->get(), 3) == TRUE, "WS133 refused the Archer spec");
    Require(archer.Damage[0] == 203 && archer.Damage[1] == 226 && archer.Attack_Rating == 273 &&
        archer.Durability[0] == 190 && archer.Durability[1] == 190, "WS133's rolled attributes are not at their top");
    Require(archer.Strength == 63 && archer.Talent == 105 && archer.Dexterity == 272 && archer.Level == 172,
        "WS133's Archer requirements are not at their lowest");
    Require(archer.JobItem.Lev_Attack_Rating == 1, "WS133's spec attack rating is not LV/1");
    // The respec stone (job + 100) never gives the crafter's own spec, and ends when nothing else is in the pool.
    auto robe = std::find_if(definitions.begin(), definitions.end(), [](const auto &definition) {
        return (definition->Item.CODE & sinITEM_MASK2) == sinDA2 && definition->JobBitCodeRandomCount == 3;
    });
    Require(robe != definitions.end(), "no robe with a three-class spec pool");
    sDEF_ITEMINFO pool = **robe;
    std::set<DWORD> respecs;
    for (int roll = 0; roll < 400; ++roll)
    {
        sITEMINFO item{};
        CreateDefItem(&item, &pool, JOBCODE_SHAMAN + 100, 0);
        Require(item.JobCodeMask != JOB_CODE_SHAMAN, "the respec stone kept the crafter's spec");
        respecs.insert(item.JobCodeMask);
    }
    Require(respecs.count(JOB_CODE_PRIEST) && respecs.count(JOB_CODE_MAGICIAN),
        "the respec stone does not draw from the rest of the pool");
    pool.JobBitCodeRandomCount = 1;
    pool.dwJobBitCode_Random[0] = JOB_CODE_SHAMAN;
    for (int roll = 0; roll < 400; ++roll)
    {
        sITEMINFO item{};
        CreateDefItem(&item, &pool, JOBCODE_SHAMAN + 100, 0);
        Require(item.JobCodeMask != JOB_CODE_SHAMAN, "a respec of a one-class pool kept the crafter's spec");
    }

    // The starting kit (rsStartUser_PresentItem) makes each class's weapon and armour with its spec.
    const auto find = [&](DWORD code) {
        const auto found = std::find_if(definitions.begin(), definitions.end(),
            [code](const auto &definition) { return definition->Item.CODE == code; });
        Require(found != definitions.end(), "a starting item is missing from the fixture");
        return found->get();
    };
    const struct { int job; DWORD weapons[3]; } kit[] = {
        {JOBCODE_FIGHTER, {sinWS2 | sin01, sinWA1 | sin01, sinWH1 | sin01}},
        {JOBCODE_MECHANICIAN, {sinWS2 | sin01, sinWA1 | sin01, sinWH1 | sin01}},
        {JOBCODE_PIKEMAN, {sinWS2 | sin01, sinWA1 | sin01, sinWH1 | sin01}},
        {JOBCODE_KNIGHT, {sinWS2 | sin01, sinWA1 | sin01, sinWH1 | sin01}},
        {JOBCODE_ARCHER, {sinWS1 | sin01}}, {JOBCODE_ATALANTA, {sinWT1 | sin01}},
        {JOBCODE_MAGICIAN, {sinWM1 | sin01}}, {JOBCODE_PRIESTESS, {sinWM1 | sin01}},
        {JOBCODE_ASSASSIN, {sinWD1 | sin01}}, {JOBCODE_SHAMAN, {sinWN1 | sin01}},
        {JOBCODE_MARTIALARTIST, {sinWV1 | sin01}}};
    for (const auto &entry : kit)
    {
        const std::string label = "job " + std::to_string(entry.job);
        bool weapon = false;
        for (DWORD code : entry.weapons)
            weapon |= code && DefItemTakesSpec(find(code), entry.job);
        Require(weapon, label + " has no starting weapon that takes its spec");
        Require(DefItemTakesSpec(find(IsRobeJob(entry.job) ? (sinDA2 | sin02) : (sinDA1 | sin02)), entry.job),
            label + "'s starting armour cannot take its spec");
    }

    sITEMINFO knight{};
    Require(CreatePerfectItem(&knight, bow->get(), 6) == FALSE, "WS133 accepted a Knight spec");
    std::cout << perfectItems << " perfect items checked against random rolls\n";
    return 0;
}
