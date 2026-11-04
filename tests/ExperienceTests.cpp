#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/playsub.h"
#include "game/actors/progression/Experience.h"
#include "serialization/LegacyRecordData.h"
#include "persistence/characters/record.h"
#include "Server/database/AccountRepository.h"
#include "Server/database/GameDatabase.h"
#include "network/dispatch/netplay.h"
#include "network/transport/smwsock.h"

#include <climits>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

extern CRITICAL_SECTION cSendingSection;
extern CRITICAL_SECTION cSection;
extern sSERVER_EXP sServerExp[3];
int InitPacketSendQue();
int ClosePacketSendQue();

namespace
{
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

void CheckTable()
{
    Require(CHAR_LEVEL_MAX == 285 && GetNextExp(119) == 1484134441788ULL &&
            GetNextExp(120) == 1632547885967ULL && GetNextExp(149) == 25897258895868ULL &&
            GetNextExp(284) == 9223372036854775807ULL, "Supplied level thresholds changed");
    for (int level = 1; level <= CHAR_LEVEL_MAX; ++level)
    {
        const auto lower = GetNextExp(level - 1), upper = GetNextExp(level);
        Require(upper > lower, "Thresholds are not increasing");
        Require(GetLevelFromExp(lower) == level && GetLevelFromExp(upper - 1) == level,
                "Level lookup failed at an experience boundary");
        Require(CheckLevelExp(level, lower) && CheckLevelExp(level, upper - 1) &&
                !CheckLevelExp(level, upper), "Level validation differs from lookup");
    }
    Require(GetNextExp(-1) == 0 && GetNextExp(286) == 0 &&
            !CheckLevelExp(0, 0) && !CheckLevelExp(286, 0), "Invalid level indexed the table");
    Require(GetNextExpField(285) == INT_MAX, "Legacy next-experience hint wrapped");
}

void CheckWordsAndRecords()
{
    using Priston::Experience::Maximum;
    const std::uint64_t values[] = {0, 2147483648ULL, 4294967295ULL, 4294967296ULL,
        9223372036854775807ULL, 9223372036854775808ULL, Maximum - 1, Maximum};
    auto source = std::make_unique<TRANS_RECORD_DATA>();
    source->size = static_cast<int>(offsetof(TRANS_RECORD_DATA, Data));
    std::memcpy(source->szHeader, "RECORD", 7);
    for (auto experience : values)
    {
        SetExp64(&source->smCharInfo, experience);
        Require(GetExp64(&source->smCharInfo) == experience, "Split XP words lost unsigned bits");
        source->smCharInfo.Level = 285;
        std::vector<std::uint8_t> bytes;
        Require(Priston::LegacyRecordData::Encode(*source, bytes), "Cannot encode experience record");
        auto restored = std::make_unique<TRANS_RECORD_DATA>();
        Require(Priston::LegacyRecordData::Decode(bytes.data(), bytes.size(), *restored),
                "Cannot decode experience record");
        Require(GetExp64(&restored->smCharInfo) == experience && restored->smCharInfo.Level == 285,
                "Save/load truncated XP or a level above 255");
        SetExp64(&lpCurPlayer->smCharInfo, experience);
        CodeXorCharInfo_Exp();
        Require(GetXorExp64(&lpCurPlayer->smCharInfo) == experience, "XOR XP decoding changed bits");
        Require(CodeXorCharInfo_Exp() == experience, "XOR XP round-trip changed bits");
    }
}

void CheckArithmetic()
{
    using namespace Priston::Experience;
    Require(Add(Maximum - 10, 20) == Maximum && Subtract(10, 20) == 0,
            "XP arithmetic wrapped");
    Require(Subtract(105, 10, 100) == 100 && Percent(Maximum, 100) == Maximum &&
            Percent(Maximum, 200) == Maximum, "XP floor or multiplier overflowed");
    Require(EventExperience(1000, 500) == 5000 && EventExperience(1000, 100) == 1000 &&
            EventExperience(1000, 150) == 1500 && EventExperience(1000, 0) == 1000 &&
            EventExperience(1000, -50) == 1000 && EventExperience(Maximum, 500) == Maximum,
            "the experience event is not a percent of the kill");
    Require(Progress(Maximum - 5, Maximum - 10, Maximum) == 0.5 &&
            Progress(1, 5, 10) == 0.0 && Progress(Maximum, 1, 10) == 1.0,
            "XP progress lost precision before subtracting thresholds");
    auto& actor = *lpCurPlayer;
    sinChar = &actor.smCharInfo;
    actor.smCharInfo.Level = 285;
    actor.smCharInfo.ChangeJob = 3;
    actor.OnStageField = -1;
    const auto set = [&](std::uint64_t value) {
        SetExp64(sinChar, value);
        CodeXorCharInfo_Exp();
        ReformCharForm();
    };
    set(9223372036854775807ULL);
    Require(AddExp(10) && GetXorExp64(sinChar) == 9223372036854775817ULL,
            "XP gain crossed into negative signed range");
    set(Maximum - 5);
    Require(AddExp(INT_MAX) && GetXorExp64(sinChar) == Maximum - 1 && sinChar->Level == 285,
            "Maximum-level gain wrapped or advanced past the cap");
    set(GetNextExp(284) + 1);
    Require(AddExp(INT_MIN) && GetXorExp64(sinChar) == GetNextExp(284),
            "Negative XP delta underflowed the level floor");
    set(GetNextExp(284) + 1);
    Require(!CheckFieldContExp(), "Insufficient restart XP was accepted");
    ContGameExp(&actor);
    Require(GetXorExp64(sinChar) == GetNextExp(284), "Restart penalty wrapped XP");
    set(GetNextExp(284) + 1);
    DeadPlayerExp(&actor);
    Require(GetXorExp64(sinChar) == GetNextExp(284), "Death penalty wrapped XP");
    Require(cCharStatus.sinGetNowExp() == GetNextExp(284) / 1000000 &&
            cCharStatus.sinGetNextExp() == Maximum / 1000000, "XP display narrowed to 32 bits");
}

void CheckDatabaseMigration()
{
    using namespace Priston::Database;
    // Never open the user's configured database in this regression.
    if (std::string(BackendName()) != "sqlite") return;
    auto connection = Open(":memory:");
    InitializeSchema(*connection);
    connection->Execute("INSERT INTO priston_schema (component, version) VALUES ('server_runtime', 1)");
    connection->Execute("CREATE TABLE character_events (event_code INTEGER, account_id TEXT, character_name TEXT, ip TEXT, product_code TEXT, race_name TEXT, job_code INTEGER, occupation INTEGER, experience BIGINT, level INTEGER, money BIGINT, guid TEXT, block_seconds INTEGER, occurred_at BIGINT)");
    const std::string insert = "INSERT INTO character_events VALUES (1, 'test', 'test', '', '', '', 2, 2, $1, 285, 100, '', 0, 0)";
    connection->Execute(insert, {"9223372036854775807"});
    InitializeServerSchema(*connection);
    connection->Execute(insert, {"18446744073709551615"});
    InitializeServerSchema(*connection);
    const auto result = connection->Execute("SELECT experience, money FROM character_events ORDER BY experience");
    Require(result.rows.size() == 2 && result.rows[0][0] == Value("18446744073709551615") &&
            result.rows[1][0] == Value("9223372036854775807") && result.rows[1][1] == Value("100"),
            "XP schema migration lost data or rounded uint64 values");
}

void CheckLevelUpPacket()
{
    // Exercise the real level-up path and transport without a server/thread.
    InitializeCriticalSection(&cSendingSection);
    InitPacketSendQue();
    smWINSOCK socket;
    socket.sock = 1;
    socket.acc_sin = {};
    socket.hSendThread = nullptr;
    socket.PacketSendQueCnt = 0;
    socket.EncPacketSendCount = 0;
    socket.bEncXor = 0;
    socket.smSendState = {};
    socket.smSendState.Sucess = TRUE;
    smWsockServer = &socket;
    sinChar->Level = 284;
    sinChar->ChangeJob = 3;
    SetExp64(sinChar, GetNextExp(284) - 1);
    CodeXorCharInfo_Exp();
    Require(AddExp(1) && sinChar->Level == 285 && GetXorExp64(sinChar) == GetNextExp(284),
            "Real XP gain failed to enter level 285");
    Require(socket.smSendState.NewData, "Level-up was not sent to the server");
    BYTE decoded[smSOCKBUFF_SIZE]{};
    DecodePacket2(reinterpret_cast<BYTE*>(socket.smSendState.Buff), decoded, socket.bEncXor);
    smTRANS_COMMAND packet{};
    std::memcpy(&packet, decoded, sizeof(packet));
    Require(packet.code == smTRANSCODE_UPDATE_CINFO && packet.LParam == 285,
            "Level-up packet narrowed a level above 255");
    ClearPacketSendQue(&socket);
    smWsockServer = nullptr;
    socket.sock = 0;
    ClosePacketSendQue();
    DeleteCriticalSection(&cSendingSection);
}

void CheckMonsterExpPacket()
{
    // A monster award above INT_MAX through the real encoded receive path must
    // add exactly the awarded EXP and keep the character checksum valid.
    constexpr std::int64_t award = 3000000000LL;
    constexpr DWORD monsterSerial = 0x7001;
    auto& monster = chrOtherPlayer[0];
    monster.Flag = TRUE;
    monster.dwObjectSerial = monsterSerial;
    monster.RecvExp = 0;
    monster.smCharInfo.StatePoint = 100;

    sinChar->Level = 250;
    sinChar->ChangeJob = 3;
    const std::uint64_t start = GetNextExp(249);
    Require(start + award < GetNextExp(250), "Award must stay inside level 250");
    SetExp64(sinChar, start);
    CodeXorCharInfo_Exp();
    ReformCharForm();
    std::memset(sServerExp, 0, sizeof(sServerExp));
    DisconnectFlag = 0;

    TRANS_ADD_EXP packet{};
    packet.size = sizeof(packet);
    packet.code = smTRANSCODE_ADDEXP;
    packet.dwObjectSerial = monsterSerial;
    packet.Exp = award;
    packet.Protect = GetAddExpProtectCode(award, monsterSerial);
    packet.ExpOutCode = packet.Protect ^ award;

    smWINSOCK socket;
    socket.EncPacketRecvCount = 0;
    socket.EncRecvPacketCnt = 0;
    smWsockServer = &socket;
    auto received = std::make_unique<smTHREADSOCK>();
    received->smMySock = &socket;
    EncodePacket(smTRANSCODE_ENCODE_PACKET | 0x1234, 1, reinterpret_cast<BYTE*>(&packet),
                 reinterpret_cast<BYTE*>(received->Buff));
    received->RecvLen = reinterpret_cast<int*>(received->Buff)[0];
    received->BuffCnt = received->RecvLen;

    InitializeCriticalSection(&cSection);
    RecvPlayData(received.get());
    DeleteCriticalSection(&cSection);
    smWsockServer = nullptr;
    monster.Flag = FALSE;

    Require(GetXorExp64(sinChar) == start + award, "Monster EXP above INT_MAX was truncated");
    Require(monster.RecvExp == award && sServerExp[0].InputExp == award,
            "Received EXP totals narrowed the award");
    Require(CheckCharForm(sinChar) && DisconnectFlag == 0,
            "EXP award tripped the character checksum trap");
}
}

int RunExperienceTests()
{
    auto actor = std::make_unique<smCHAR>();
    lpCurPlayer = actor.get();
    CodeXorExp = 0x13579bdf;
    CodeXorExp_High = 0x2468ace0;
    CheckTable();
    CheckWordsAndRecords();
    CheckArithmetic();
    CheckLevelUpPacket();
    CheckMonsterExpPacket();
    CheckDatabaseMigration();
    std::cout << "285-level XP boundaries, unsigned saves, gains, penalties and database migration passed.\n";
    return 0;
}
