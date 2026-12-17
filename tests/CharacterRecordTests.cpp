#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "persistence/characters/record.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "network/dispatch/netplay.h"

#include "serialization/LegacyRecordData.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

DWORD GetCharInfoCode( smCHAR_INFO *lpCharInfo );
int RecordSkill( RECORD_SKILL *lpRecordSkill );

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

namespace
{
// Slot n of the usable skills is saved at index n-1, for every slot up to tier 5.
void CheckSkillRecord()
{
    for (int slot = 1; slot < SIN_MAX_USE_SKILL; ++slot)
    {
        sinSkill.UseSkill[slot].Point = slot % (SKILL_POINT_MAX + 1);
        sinSkill.UseSkill[slot].UseSkillCount = 100 + slot;
    }
    RECORD_SKILL saved{};
    RecordSkill(&saved);
    for (int slot = 1; slot <= SKILL_SLOT_COUNT; ++slot)
        Require(saved.bSkillPoint[slot - 1] == slot % (SKILL_POINT_MAX + 1) && saved.wSkillMastery[slot - 1] == 100 + slot,
            "skill slot " + std::to_string(slot) + " is not saved at its index");
    for (auto &skill : sinSkill.UseSkill) skill.Point = skill.UseSkillCount = 0;
}

// The server's save check: at most 10 points per skill; the normal pool pays slots 1-12 and the elite pool
// (one point per even level from 60, plus the 106/110/114 quest points) slots 13-20; tier 5 needs ChangeJob 4.
void CheckSkillPointRules()
{
    smCHAR_INFO character{};
    character.JOB_CODE = JOBCODE_MECHANICIAN;
    character.Level = 110;
    character.ChangeJob = 3;
    const auto check = [&](const RECORD_SKILL &skills, DWORD elementaryLog) {
        return CheckSkillPoint(&character, &skills, nullptr, 0, elementaryLog) == TRUE;
    };
    RECORD_SKILL skills{};
    const int elite = (character.Level - 58) / 2;
    for (int point = 0; point < elite + 3; ++point) ++skills.bSkillPoint[ELITE_SKILL_FIRST_SLOT - 1 + point % 4];
    Require(!check(skills, 0), "elite points beyond the level's pool were accepted");
    Require(check(skills, Priston::EliteQuest::CompletedBit(0x10d)), "the level 110 quest's elite points were not counted");
    Require(!check(skills, Priston::EliteQuest::CompletedBit(0x105)), "the level 106 quest gave more than its two points");

    RECORD_SKILL tooHigh{};
    tooHigh.bSkillPoint[0] = SKILL_POINT_MAX + 1;
    Require(!check(tooHigh, 0), "a skill above level 10 was accepted");

    Require(IsSavedChangeJobAllowed(CHANGE_JOB_MAX - 1, 0) && !IsSavedChangeJobAllowed(CHANGE_JOB_MAX, CHANGE_JOB_MAX - 1) &&
        IsSavedChangeJobAllowed(CHANGE_JOB_MAX, CHANGE_JOB_MAX) && !IsSavedChangeJobAllowed(CHANGE_JOB_MAX + 1, CHANGE_JOB_MAX),
        "a client raised itself to tier 5, or a granted tier 5 was refused");

    RECORD_SKILL tier5{};
    tier5.bSkillPoint[TIER5_SKILL_FIRST_SLOT - 1] = 1;
    Require(!check(tier5, 0), "a tier 5 point was accepted before the fifth job tier");
}
}

// A new character's first save: the live data has no record version yet, the saved copy has it. The
// checksum is the saved copy's, so offline tools can validate the file.
// tools/character_record.py computes the same form code and checksum from the same record bytes (its test checks
// these two values): the Python tools that rewrite saves and the server agree on the 476-byte character layout.
void CheckLoadedCharacterPlacement()
{
    smCHAR_INFO character{};
    character.JOB_CODE = JOBCODE_FIGHTER;
    character.Level = FieldLimitLevel_Table[15] - 1;
    sGAME_SAVE_INFO save{};
    save.PlayStageNum = 15;
    save.PosX = 1234 * 256;
    save.PosZ = 5678 * 256;
    SetSaveTotalExp(save, 9876543210LL, 77);
    rsPlaceLoadedCharacter(save, character, false);
    const sFIELD_POSITION town = StartTownPosition(JOBCODE_FIGHTER);
    Require(save.PlayStageNum == START_FIELD_NUM && save.PosX == town.x && save.PosZ == town.z,
        "a character saved in a field its level does not open logs in there");
    Require(GetSaveTotalExp(save) == 9876543210LL && GetSaveTotalSubExp(save) == 77,
        "moving the character changed its masked session experience");

    save.PlayStageNum = 15;
    rsPlaceLoadedCharacter(save, character, true);
    Require(save.PlayStageNum == 15, "an administrator was moved out of a locked field");
    character.Level = FieldLimitLevel_Table[15];
    rsPlaceLoadedCharacter(save, character, false);
    Require(save.PlayStageNum == 15, "a character at the field's level was moved");

    character.JOB_CODE = JOBCODE_PRIESTESS;
    save.PlayStageNum = QUEST_ARENA_FIELD;
    rsPlaceLoadedCharacter(save, character, false);
    Require(save.PlayStageNum == START_FIELD_MORYON, "the quest arena does not send a Morion player to Pillai");
    save.PlayStageNum = rsSOD_FIELD;
    rsPlaceLoadedCharacter(save, character, false);
    Require(save.PlayStageNum == rsSOD_VILLAGE, "SoD does not send its players to the village");
}

void CheckRecordCodesMatchTheTools()
{
    namespace Record = Priston::LegacyRecordData;
    constexpr std::size_t characterStart = 16;
    constexpr std::size_t monsterDefinition = 340;
    std::vector<std::uint8_t> bytes(Record::HeaderSize);
    const std::int32_t size = static_cast<std::int32_t>(Record::HeaderSize);
    std::memcpy(bytes.data(), &size, sizeof(size));
    std::memcpy(bytes.data() + 8, "RECORD", 7);
    for (std::size_t index = 0; index < Record::CharacterInfoSize; ++index)
        bytes[characterStart + index] = static_cast<std::uint8_t>((index * 37 + 11) & 0xFF);
    std::memset(bytes.data() + characterStart + monsterDefinition, 0, 4);
    auto record = std::make_unique<TRANS_RECORD_DATA>();
    Require(Record::Decode(bytes.data(), bytes.size(), *record), "the pattern record does not decode");
    Require(GetCharInfoCode(&record->smCharInfo) == 0xd8c658c0u, "the record checksum differs from the tools'");
    ReformCharForm(&record->smCharInfo);
    Require(record->smCharInfo.RefomCode == 0xfffeeaa2u, "the character form code differs from the tools'");
}

namespace
{
// A record crosses the wire in fragments whose size is the header and the bytes they carry; a fragment that claims
// more bytes than its size holds is refused.
void CheckRecordFragments(const TRANS_RECORD_DATA &record)
{
    std::vector<std::uint8_t> bytes;
    Require(Priston::LegacyRecordData::Encode(record, bytes) && !bytes.empty(), "the record does not encode");
    const int header = static_cast<int>(offsetof(TRANS_RECORD_DATAS, szData));
    const int total = static_cast<int>((bytes.size() + TRANS_RECORD_LEN - 1) / TRANS_RECORD_LEN);
    Require(header == 20, "the fragment header is not five ints");

    auto fragment = std::make_unique<TRANS_RECORD_DATAS>();
    auto fill = [&](int part) {
        const std::size_t offset = static_cast<std::size_t>(part) * TRANS_RECORD_LEN;
        const int length = static_cast<int>(std::min<std::size_t>(TRANS_RECORD_LEN, bytes.size() - offset));
        std::memset(fragment.get(), 0, sizeof(TRANS_RECORD_DATAS));
        fragment->code = smTRANSCODE_RECORDDATA;
        fragment->Count = part;
        fragment->Total = total;
        fragment->TransSize = length;
        fragment->size = header + length;
        std::memcpy(fragment->szData, bytes.data() + offset, length);
    };

    auto receiver = std::make_unique<rsRECORD_DBASE>();
    fill(0);
    fragment->size -= 1;
    Require(!receiver->RecvRecordDataFromServer(fragment.get()), "a fragment shorter than its bytes was accepted");

    int completed = FALSE;
    for (int part = 0; part < total; ++part)
    {
        fill(part);
        completed = receiver->RecvRecordDataFromServer(fragment.get());
    }
    Require(completed && std::strcmp(receiver->TransRecordData.smCharInfo.szName, record.smCharInfo.szName) == 0,
        "the fragments of a record do not assemble it");
}
}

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
    CheckRecordFragments(record);
    CheckCharacterDelete(*recorder);
    CheckSkillRecord();
    CheckSkillPointRules();
    CheckRecordCodesMatchTheTools();
    CheckLoadedCharacterPlacement();
    std::cout << "Character record checks passed\n";
    return 0;
}
