#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "persistence/characters/record.h"
#include "network/dispatch/netplay.h"

#include "serialization/LegacyRecordData.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

DWORD GetCharInfoCode( smCHAR_INFO *lpCharInfo );

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}

bool FileExists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file) fclose(file);
    return file != nullptr;
}

// The server keeps a clan member's character (ClassClan) and deletes any other one of the account.
void CheckCharacterDelete(rsRECORD_DBASE &recorder)
{
    const auto previous = std::filesystem::current_path();
    const auto directory = previous / ("character-delete-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    std::filesystem::current_path(directory);
    struct Restore
    {
        std::filesystem::path previous, directory;
        ~Restore()
        {
            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } restore{previous, directory};
    CreateDataServerDirectory();

    char account[] = "deltest";
    char name[] = "Keeper";
    char recordPath[256], accountPath[256];
    GetUserDataFile(name, recordPath);
    GetUserDataFile(account, accountPath);
    std::string userInfoPath = accountPath;
    userInfoPath.replace(userInfoPath.find("userdata"), 8, "userinfo");
    sPLAY_USER_DATA users{};
    lstrcpy(users.szID, account);
    lstrcpy(users.szCharName[0], name);
    FILE *file = fopen(userInfoPath.c_str(), "wb");
    Require(file != nullptr, "the account list could not be written");
    fwrite(&users, sizeof(users), 1, file);
    fclose(file);

    lstrcpy(recorder.TransRecordData.smCharInfo.szName, name);
    recorder.TransRecordData.smCharInfo.ClassClan = 123456;
    auto record = std::make_unique<TRANS_RECORD_DATA>(recorder.TransRecordData);
    Require(Priston::LegacyRecordData::Save(recordPath, *record, srRECORD_DEFAULT_SIZE), "record save failed");
    Require(recorder.DeleteCharData(account, name) == CHARACTER_DELETE_CLAN_MEMBER && FileExists(recordPath),
        "a clan member's character was deleted");

    record->smCharInfo.ClassClan = 0;
    Require(Priston::LegacyRecordData::Save(recordPath, *record, srRECORD_DEFAULT_SIZE), "record save failed");
    Require(recorder.DeleteCharData(account, name) == CHARACTER_DELETED && !FileExists(recordPath),
        "a character without a clan was not deleted");
    Require(recorder.DeleteCharData(account, name) == CHARACTER_DELETE_FAILED, "a removed character was deleted again");
}
}

// A new character's first save: the live data has no record version yet, the saved copy has it. The
// checksum is the saved copy's, so offline tools can validate the file.
int RunCharacterRecordTests()
{
    auto player = std::make_unique<smCHAR>();
    player->OnStageField = -1;
    lpCurPlayer = player.get();
    struct PlayerScope { ~PlayerScope() { lpCurPlayer = nullptr; } } scope;
    auto recorder = std::make_unique<rsRECORD_DBASE>();
    auto items = std::make_unique<sITEM[]>(INVENTORY_MAXITEM);
    auto items2 = std::make_unique<sITEM[]>(INVENTORY_MAXITEM);
    smCHAR_INFO info{};
    lstrcpy(info.szName, "Shaman");
    info.JOB_CODE = JOBCODE_SHAMAN;
    info.Level = 1;
    info.wVersion[0] = 0;
    recorder->MakeRecordData(&info, items.get(), items2.get());
    TRANS_RECORD_DATA &record = recorder->TransRecordData;
    Require(record.smCharInfo.wVersion[0] == Version_CharInfo, "the saved copy has no record version");
    Require(record.GameSaveInfo.dwChkSum_CharInfo == GetCharInfoCode(&record.smCharInfo),
        "the character checksum does not match the saved character");
    CheckCharacterDelete(*recorder);
    std::cout << "Character record checks passed\n";
    return 0;
}
