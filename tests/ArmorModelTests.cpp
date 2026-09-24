#include "core/AngleTables.h"
#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/actors/playmodel.h"
#include "game/actors/ActorLoadingState.h"
#include "core/CpuFeatures.h"
#include "ArmorFixtures.h"
#include "RobeFixtures.h"
#include "platform/FileSystem.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
void RequireArmor(bool value, const std::string& message)
{
    if (!value) throw std::runtime_error(message);
}

}

int RunArmorModelTests()
{
    const auto clientRoot = std::filesystem::current_path();
    const auto fixtureRoot = std::filesystem::temp_directory_path() /
        ("priston-armor-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    RequireArmor(std::filesystem::create_directory(fixtureRoot), "Cannot create isolated armor fixtures");
    struct FixtureScope
    {
        std::filesystem::path original, copy;
        ~FixtureScope()
        {
            std::error_code error;
            std::filesystem::current_path(original, error);
            std::filesystem::remove_all(copy, error);
        }
    } fixtures{clientRoot, fixtureRoot};
    // The real runtime loader upgrades models and textures in place. Exercise
    // that path only against a copy of the existing character fixture pack.
    const std::filesystem::path characterDirectory = Priston::Platform::NormalizeAssetPath(szArmorDirectory);
    std::filesystem::create_directories((fixtureRoot / characterDirectory).parent_path());
    std::filesystem::copy(clientRoot / characterDirectory, fixtureRoot / characterDirectory,
        std::filesystem::copy_options::recursive);
    std::filesystem::current_path(fixtureRoot);
    Priston::InitializeCpuFeatures();
    initSinCos();
    InitPatterns();
    struct PatternScope { ~PatternScope() { ClosePatterns(); DeleteCriticalSection(&cLoadSection); } } patterns;
    auto actor = std::make_unique<smCHAR>();
    actor->smCharInfo = {};
    actor->MotionInfo = nullptr;
    actor->OnStageField = -1;
    lpCurPlayer = actor.get();
    struct PlayerScope { ~PlayerScope() { lpCurPlayer = nullptr; } } player;
    struct Job { int code, row; DWORD family; const char* head; };
    const Job jobs[] = {
        {JOBCODE_MECHANICIAN, 0, sinDA1, szModel_MechFaceName[0][0]},
        {JOBCODE_FIGHTER, 1, sinDA1, szModel_FighterFaceName[0][0]},
        {JOBCODE_PIKEMAN, 2, sinDA1, szModel_PikeFaceName[0][0]},
        {JOBCODE_ARCHER, 3, sinDA1, szModel_ArcherFaceName[0][0]},
        {JOBCODE_KNIGHT, 4, sinDA1, szModel_KnightFaceName[0][0]},
        {JOBCODE_ATALANTA, 5, sinDA1, szModel_AtalantaFaceName[0][0]},
        {JOBCODE_PRIESTESS, 6, sinDA2, szModel_PristessFaceName[0][0]},
        {JOBCODE_MAGICIAN, 7, sinDA2, szModel_MagicanFaceName[0][0]},
    };
    unsigned requests = 0;
    for (const auto& job : jobs)
    {
        actor->smCharInfo.JOB_CODE = job.code;
        lstrcpy(actor->smCharInfo.szModelName2, job.head);
        std::vector<DWORD> ordinals{sin21, sin22, sin23, sin24, sin25, sin31, sin55};
        if (job.family == sinDA1)
            for (const auto& armor : ArmorFixtures::Added) ordinals.push_back(armor.code & sinITEM_MASK3);
        else
            for (const auto& robe : RobeFixtures::Added) ordinals.push_back(robe.code & sinITEM_MASK3);
        for (int size : {0, 0x1001})
        for (const DWORD ordinal : ordinals)
        for (bool remote : {false, true})
        {
            actor->smCharInfo.SizeLevel = size;
            const DWORD code = job.family | ordinal;
            const int index = GetSinItemNumFromCode(code);
            RequireArmor(index >= 0, "Missing equipment item");
            RequireArmor(SetPlayerArmor(-1) != 0 && actor->BodyModel, "Default body failed");
            actor->wStickItems[smPLAYBUFF_ITEM_BODY] = -2;
            actor->DisplayFlag = TRUE;
            const int slot = (code & sinITEM_MASK3) >> 8;
            const char* file = size ? szArmorNumFile_Comic[job.row][slot] : szArmorNumFile[job.row][slot];
            const std::string expected = std::string(szArmorDirectory) + file;
            const int request = smLoaderEnd;
            const int accepted = remote ? SetChrArmor(actor.get(), index) :
                sinSetCharItem(code, INVENTORY_POS_ARMOR, TRUE);
            const auto& load = smLoader[request & DATALOADER_MASK];
            RequireArmor(accepted && smLoaderEnd == request + 1 && load.Result && actor->BodyModel,
                "Equipment loading failed: " + expected);
            RequireArmor(lstrcmpi(actor->smCharInfo.szModelName, expected.c_str()) == 0,
                "Equipment loaded a different body: " + expected);
            RequireArmor(lstrcmpi(actor->smCharInfo.szModelName2, job.head) == 0, "Equipment replaced the head");
            if (job.family == sinDA1 && ordinal == sin22)
            {
                RequireArmor(expected.find("022.ini") != std::string::npos, "Dragon selected the basic body");
            }
            if (job.family == sinDA1)
                for (const auto& armor : ArmorFixtures::Added) if (armor.code == code)
                {
                    char suffix[16]; std::snprintf(suffix, sizeof(suffix), "%03d.ini", armor.asset);
                    RequireArmor(expected.find(suffix) != std::string::npos, "New armor uses another tier or a costume");
                }
            ++requests;
        }
    }
    actor->Close();
    std::cout << "Armor models: " << requests << " local/remote requests loaded for eight classes, normal/comic and costumes.\n";
    return 0;
}
