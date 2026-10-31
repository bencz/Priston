#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/config/fileread.h"
#include "game/actors/playmodel.h"
#include "game/world/playsub.h"
#include "game/quests/ChangeJob3Quest.h"
#include "game/quests/FuryOfPhantomQuest.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <cstring>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

extern int ArmorJobNum[MAX_JOBNUM + 1];

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}
}

int RunClassIdentityTests()
{
    const char *motionNames[MAX_JOBNUM] = {"Fighter", "Mechanician", "Archer", "Pikeman", "Atalanta", "Knight",
        "Magician", "Priest", "Assassin", "Shaman", "MartialArtist"};
    const char *bodies[MAX_JOBNUM] = {"B001.ini", "A001.ini", "D001.ini", "C001.ini", "mB001.ini", "mA001.ini",
        "mD001.ini", "mC001.ini", "e001.ini", "me001.ini", "f001.ini"};
    std::set<DWORD> classBits, motionBits;
    for (int job = 1; job <= MAX_JOBNUM; ++job)
    {
        const std::string label = "job " + std::to_string(job);
        const JOB_DATA_CODE *base = GetJobDataCode(job, 0);
        Require(base && base->JobCode == static_cast<DWORD>(job) && base->JobBitCode && base->LifeFunction &&
            base->Sight, label + " has no base row with its formulas");
        Require(classBits.insert(base->JobBitCode).second, label + " shares a specialisation bit");
        std::set<std::string> names;
        for (int tier = 1; tier < JOB_TIER_MAX; ++tier)
        {
            const JOB_DATA_CODE *row = GetJobDataCode(job, tier);
            Require(row && row != base && row->JobCode == base->JobCode && row->JobBitCode == base->JobBitCode &&
                row->Brood == base->Brood, label + " tier " + std::to_string(tier) + " is not its own class row");
            Require(names.insert(row->szName2).second, label + " repeats a tier name");
        }
        Require(GetJobDataCode(job, JOB_TIER_MAX) == GetJobDataCode(job, JOB_TIER_MAX - 1),
            label + " has a tier past the fifth");
        Require(IsMorionJob(job) == (base->Brood == BROOD_CODE_MORAYION), label + " is on the wrong side");

        Require(std::strcmp(BitMaskJobNames[job - 1].szName, motionNames[job - 1]) == 0 &&
            motionBits.insert(BitMaskJobNames[job - 1].dwBitMask).second, label + " has no motion job bit");

        const int *init = FindNewCharacterInit(job);
        Require(init && init[0] == job && init[1] + init[2] + init[3] + init[4] + init[5] == 99,
            label + " has no starting stats");

        JobFaceTable *faces = GetJobFaceTable(job);
        Require(faces != nullptr, label + " has no faces");
        for (int face = 0; face < FACE_MODEL_MAX; ++face)
            for (int hair = 0; hair < HEAREPOTION_MAX; ++hair)
                Require((*faces)[face][hair] != nullptr || job == JOBCODE_KNIGHT,
                    label + " has an empty face slot");
        Require(std::strcmp(szArmorNumFile[ArmorJobNum[job]][1], bodies[job - 1]) == 0,
            label + " wears another class's body");

        smCHAR_INFO info{};
        info.JOB_CODE = job;
        std::snprintf(info.szModelName, sizeof(info.szModelName), "char\\tmABCD\\%s", bodies[job - 1]);
        lstrcpy(info.szModelName2, (*faces)[0][0]);
        Require(CheckUserModel(&info), label + " fails the login model check");
        lstrcpy(info.szModelName2, (*GetJobFaceTable(job % MAX_JOBNUM + 1))[0][0]);
        Require(!CheckUserModel(&info), label + " accepts another class's face");
    }
    Require(GetJobDataCode(MAX_JOBNUM + 1, 0) == nullptr, "an undefined job has a row");

    const int women[] = {JOBCODE_ARCHER, JOBCODE_ATALANTA, JOBCODE_PRIESTESS, JOBCODE_ASSASSIN, JOBCODE_MARTIALARTIST};
    const int robes[] = {JOBCODE_MAGICIAN, JOBCODE_PRIESTESS, JOBCODE_SHAMAN};
    smCHAR_INFO wearer{};
    smCHAR_INFO *previous = sinChar;
    sinChar = &wearer;
    for (int job = 1; job <= MAX_JOBNUM; ++job)
    {
        const bool woman = std::find(std::begin(women), std::end(women), job) != std::end(women);
        const bool robe = std::find(std::begin(robes), std::end(robes), job) != std::end(robes);
        Require(IsFemaleJob(job) == woman && IsRobeJob(job) == robe, "job " + std::to_string(job) + " has the wrong gender or robe rule");
        wearer.JOB_CODE = job;
        const auto wears = [](DWORD code) {
            sITEM item{};
            item.sItemInfo.CODE = code;
            cInvenTory.CharOnlySetItem(&item);
            return !item.sItemInfo.NotUseFlag;
        };
        Require(wears(sinDA1 | sin10) == !robe && wears(sinDA2 | sin10) == robe && wears(sinOM1 | sin10) == robe,
            "job " + std::to_string(job) + " wears the wrong armour, robe or orb");
        const bool fists = job == JOBCODE_MARTIALARTIST;
        Require(wears(sinWD1 | sin01) == (job == JOBCODE_ASSASSIN) && wears(sinWN1 | sin01) == (job == JOBCODE_SHAMAN) &&
            wears(sinWV1 | sin01) == fists && wears(sinWA1 | sin01) == !fists && wears(sinWS2 | sin05) == !fists,
            "job " + std::to_string(job) + " uses another class's weapons");
        const DWORD body = robe ? sinDA2 : sinDA1;
        Require(wears(body | sin31) == !woman && wears(body | sin33) == woman,
            "job " + std::to_string(job) + " wears the other gender's costume");
    }
    sinChar = previous;

    const struct { int job; DWORD weapons, agesAs; } owners[] = {
        {JOBCODE_ASSASSIN, sinWD1, sinWC1}, {JOBCODE_SHAMAN, sinWN1, sinWM1}, {JOBCODE_MARTIALARTIST, sinWV1, sinWA1}};
    for (const auto& owner : owners)
        Require(ExclusiveWeaponJob(owner.weapons | sin01) == owner.job && ClassWeaponFamily(owner.job) == owner.weapons &&
            AgingFamily(owner.weapons | sin05) == owner.agesAs, "a class weapon family has the wrong owner or aging rule");
    Require(ExclusiveWeaponJob(sinWS2 | sin01) == 0 && AgingFamily(sinWS2 | sin01) == sinWS2 &&
        ClassWeaponFamily(JOBCODE_MECHANICIAN) == 0 && ClassWeaponFamily(JOBCODE_KNIGHT) == sinWS2,
        "an older weapon family changed its owner or aging rule");
    Require(std::strcmp(GetJobDataCode(JOBCODE_ASSASSIN, 4)->szName2, "Shadow Master") == 0 &&
        std::strcmp(GetJobDataCode(JOBCODE_SHAMAN, 4)->szName2, "Soul Master") == 0 &&
        std::strcmp(GetJobDataCode(JOBCODE_MARTIALARTIST, 4)->szName2, "Grand Master") == 0 &&
        std::strcmp(GetJobDataCode(JOBCODE_FIGHTER, 4)->szName2, "Warlord") == 0,
        "fifth tier names differ from the original client");

    const auto inCatalog = [](DWORD code) {
        for (int index = 0; index < MAX_ITEM; ++index)
            if (sItem[index].CODE == code) return true;
        return false;
    };
    namespace Job3 = Priston::ChangeJob3Quest;
    const DWORD rings[] = {sinOR2 | sin02, sinOR2 | sin03, sinOR2 | sin04};
    for (int job = 1; job <= MAX_JOBNUM; ++job)
    {
        const std::string label = "job " + std::to_string(job);
        const DWORD weapon = Job3::Weapon(job);
        sCRAFTITEM_SERVER craft{};
        for (int slot = 0; slot < 3; ++slot) craft.SheltomCode[slot] = sinQT1 | sin06;
        smCHAR_INFO info{};
        info.JOB_CODE = job;
        sinWingItemQuestServer(&craft, &info);
        Require(weapon && inCatalog(weapon) && craft.Result && craft.DesCraftItem.sItemInfo.CODE == weapon &&
            craft.DesCraftItem.sItemInfo.ItemKindCode == ITEM_KIND_QUEST_WEAPON, label + " crafts no tier-3 quest weapon");
        sITEMINFO quest{};
        quest.CODE = weapon;
        SetChangeJob3QuestItem(&quest);
        Require(quest.ItemAgingNum[0] == 1 && quest.ItemAgingNum[1] == 3 * Job3::GroupOfJob(job) &&
            quest.ItemAgingCount[0] > 0, label + "'s quest weapon hunts another group's targets");
        if (Job3::GroupOfJob(job) != Job3::GROUP_MAGIC)
        {
            smCHAR_INFO hunter{};
            hunter.JOB_CODE = job;
            smCHAR_INFO *savedChar = sinChar;
            sinChar = &hunter;
            const sITEM savedSlot = cInvenTory.InvenItem[0];
            const int savedIndex = sInven[0].ItemIndex;
            cInvenTory.InvenItem[0] = sITEM{};
            cInvenTory.InvenItem[0].Flag = 1;
            cInvenTory.InvenItem[0].sItemInfo = quest;
            cInvenTory.InvenItem[0].sItemInfo.ItemKindCode = ITEM_KIND_QUEST_WEAPON;
            sInven[0].ItemIndex = 1;
            const int before = quest.ItemAgingCount[0];
            CheckChangeJob3QuestItem(quest.ItemAgingNum[1] + 1);
            const int after = cInvenTory.InvenItem[0].sItemInfo.ItemAgingCount[0];
            cInvenTory.InvenItem[0] = savedSlot;
            sInven[0].ItemIndex = savedIndex;
            sinChar = savedChar;
            Require(after == before - 1, label + "'s quest weapon did not count a kill of its monster");
        }
        Require(Job3::WeaponNameIndex(job) >= 0 && Quest3ItemName[Job3::WeaponNameIndex(job)] &&
            std::find(std::begin(rings), std::end(rings), Job3::Ring(job)) != std::end(rings),
            label + " has no quest weapon name or job-change ring");
    }
    Require(Job3::GroupOfJob(JOBCODE_SHAMAN) == Job3::GROUP_MAGIC && Job3::GroupOfJob(JOBCODE_ASSASSIN) == Job3::GROUP_MELEE &&
        Job3::GroupOfJob(JOBCODE_MARTIALARTIST) == Job3::GROUP_MELEE && Job3::Ring(JOBCODE_ASSASSIN) == (sinOR2 | sin02) &&
        Job3::Ring(JOBCODE_SHAMAN) == (sinOR2 | sin03), "the new classes' tier-3 rules differ from the ePT client");
    for (int choice = 1; choice <= Priston::FuryOfPhantomQuest::CHOICES; ++choice)
        Require(inCatalog(Priston::FuryOfPhantomQuest::Weapon(choice)) && ha100LVQuestItemName[choice - 1],
            "Fury of Phantom choice " + std::to_string(choice) + " has no weapon or name");
    Require(Priston::FuryOfPhantomQuest::Weapon(Priston::FuryOfPhantomQuest::CHOICES + 1) == 0 &&
        Priston::FuryOfPhantomQuest::Weapon(0) == 0, "Fury of Phantom accepts a choice outside the list");
    std::cout << "Class identity: " << MAX_JOBNUM << " classes with five tiers, race, motion bits, faces, bodies and start stats.\n";
    return 0;
}
