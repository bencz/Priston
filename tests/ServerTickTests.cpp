#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

int Server_AllocMemory();
int Server_RemoveMemory();
int InitMonster();
int InitItems();
int srAutoPlayMain();
int srAutoTransPlay();
smCHAR *srFindCharFromSerial(DWORD dwObjectSerial);
extern STG_AREA *StageArea;
extern int AutoPlayServer;
extern int UserPlayServer;

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

struct Hash
{
    std::uint64_t value = 1469598103934665603ull;
    template <class T> void Add(const T &item)
    {
        const auto *bytes = reinterpret_cast<const unsigned char *>(&item);
        for (std::size_t i = 0; i < sizeof(T); ++i)
            value = (value ^ bytes[i]) * 1099511628211ull;
    }
};

struct Result
{
    std::uint64_t hash = 0;
    int monsters = 0, awake = 0;
    double playMs = 0, transMs = 0, worstTickMs = 0;
};

constexpr int kTicks = 900;
constexpr int kWarmTicks = 300;

// Areas holding the fore-3 field, players spread over the player slots and the areas and walking between the field's
// spawn points, each area's monsters spawning every tick up to a raised limit, and kTicks server ticks of
// srAutoPlayMain and srAutoTransPlay with the server clock advancing 14 ms a tick. The result hashes every monster's and
// player's state the ticks change and the next draws of rand().
Result Run(int players, int areaCount, int monsterLimit)
{
    Require(Server_AllocMemory() && InitMonster() && InitItems(), "server initialization failed");
    struct FreeServer { ~FreeServer() { Server_RemoveMemory(); } } freeServer;
    std::srand(7);
    auto areas = std::make_unique<STG_AREA[]>(STAGE_AREA_MAX);
    StageArea = areas.get();
    sFIELD field{};
    field.State = FIELD_STATE_FOREST;
    struct CloseAreas
    {
        STG_AREA *areas;
        ~CloseAreas()
        {
            for (int index = 0; index < AUTOPLAYER_MAX; ++index)
                if (chrAutoPlayer[index].Flag)
                    chrAutoPlayer[index].Close();
            for (int index = 0; index < STAGE_AREA_MAX; ++index)
            {
                delete areas[index].lpStage;
                areas[index].lpStage = nullptr;
            }
            StageArea = nullptr;
        }
    } closeAreas{areas.get()};
    for (int index = 0; index < areaCount; ++index)
    {
        auto &each = areas[index];
        each.lpField = &field;
        char stagePath[] = "field/forest/fore-3.ase";
        Require(each.LoadStage(stagePath) && each.lpStage, "the fore-3 stage did not load");
        Require(each.rsMonsterList.Counter > 0, "the fore-3 spawn list did not load");
        each.rsMonsterList.LimitMax = monsterLimit;
        each.rsMonsterList.OpenInterval = 0;
        each.rsMonsterList.OpenLimit = 64;
        each.rsMonsterList.dwIntervalTime = 0;
    }
    auto &area = areas[0];

    std::vector<POINT> points;
    for (int index = 0; index < STG_START_POINT_MAX; ++index)
        if (area.StartPoint[index].state)
            points.push_back({area.StartPoint[index].x, area.StartPoint[index].z});
    Require(points.size() >= 8, "the fore-3 spawn points did not load");

    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    auto socket = std::make_unique<smWINSOCK>();
    std::memset(static_cast<void *>(socket.get()), 0, sizeof(smWINSOCK));
    dwPlayServTime = 1000000;
    std::vector<int> slots;
    for (int player = 0; player < players; ++player)
    {
        const int slot = (player * 397 + 11) % CONNECTMAX;
        slots.push_back(slot);
        auto &info = rsPlayInfo[slot];
        info.lpsmSock = socket.get();
        info.dwObjectSerial = 0x100000 + player;
        info.smCharInfo.Life[0] = info.smCharInfo.Life[1] = 1000;
        info.smCharInfo.State = smCHAR_STATE_USER;
        info.smCharInfo.Level = 40;
        info.Position.Area = player % areaCount;
        info.dwLastRecvTime = dwPlayServTime;
    }
    AutoPlayServer = TRUE;
    UserPlayServer = TRUE;

    Result result;
    using Clock = std::chrono::steady_clock;
    for (int tick = 0; tick < kTicks; ++tick)
    {
        dwPlayServTime += 14;
        for (int player = 0; player < players; ++player)
        {
            auto &info = rsPlayInfo[slots[player]];
            const POINT from = points[player % points.size()], to = points[(player * 5 + 3) % points.size()];
            const int step = (tick + player * 13) % 512, along = step < 256 ? step : 511 - step;
            info.Position.x = (from.x + (to.x - from.x) * along / 255) * fONE;
            info.Position.z = (from.y + (to.y - from.y) * along / 255) * fONE;
            info.Position.y = area.lpStage->GetHeight(info.Position.x, info.Position.z);
            info.dwLastRecvTime = dwPlayServTime;
        }
        const auto start = Clock::now();
        srAutoPlayMain();
        const auto middle = Clock::now();
        srAutoTransPlay();
        const auto end = Clock::now();
        if (tick >= kWarmTicks)
        {
            result.playMs += std::chrono::duration<double, std::milli>(middle - start).count();
            result.transMs += std::chrono::duration<double, std::milli>(end - middle).count();
            result.worstTickMs = std::max(result.worstTickMs, std::chrono::duration<double, std::milli>(end - start).count());
        }
    }
    result.playMs /= kTicks - kWarmTicks;
    result.transMs /= kTicks - kWarmTicks;

    Hash hash;
    for (int index = 0; index < AUTOPLAYER_MAX; ++index)
    {
        const smCHAR &monster = chrAutoPlayer[index];
        hash.Add(static_cast<int>(monster.Flag));
        if (!monster.Flag)
            continue;
        ++result.monsters;
        result.awake += monster.NearPlayCount > 0;
        hash.Add(monster.dwObjectSerial);
        hash.Add(monster.pX);
        hash.Add(monster.pY);
        hash.Add(monster.pZ);
        hash.Add(monster.Angle.y);
        hash.Add(monster.frame);
        hash.Add(monster.MotionInfo ? monster.MotionInfo->State : -1);
        hash.Add(monster.smCharInfo.Life[0]);
        hash.Add(monster.NearPlayCount);
        hash.Add(monster.ReopenCount);
        hash.Add(monster.lpTargetPlayInfo ? static_cast<int>(monster.lpTargetPlayInfo - rsPlayInfo) : -1);
        hash.Add(monster.lpTargetChar ? static_cast<int>(monster.lpTargetChar - chrAutoPlayer) : -1);
    }
    for (const int slot : slots)
    {
        hash.Add(rsPlayInfo[slot].LastTransAutoPlayCount);
        hash.Add(rsPlayInfo[slot].SendPlayGroupCount);
        hash.Add(rsPlayInfo[slot].lpChrTarget ? static_cast<int>(rsPlayInfo[slot].lpChrTarget - chrAutoPlayer) : -1);
    }
    for (int index = 0; index < areaCount; ++index)
    {
        hash.Add(areas[index].MonsterCount);
        hash.Add(areas[index].MonsterLastPoint);
    }
    for (int draw = 0; draw < 4; ++draw)
        hash.Add(std::rand());
    result.hash = hash.value;

    // Serial lookups, the second through the cache, find the monster a scan finds, and not once it has left its slot.
    const auto scan = [](DWORD serial) -> smCHAR * {
        for (int index = 0; index < AUTOPLAYER_MAX; ++index)
            if (chrAutoPlayer[index].Flag && chrAutoPlayer[index].dwObjectSerial == serial)
                return &chrAutoPlayer[index];
        return nullptr;
    };
    smCHAR *closed = nullptr;
    for (int index = 0; index < AUTOPLAYER_MAX; ++index)
    {
        if (!chrAutoPlayer[index].Flag)
            continue;
        const DWORD serial = chrAutoPlayer[index].dwObjectSerial;
        Require(srFindCharFromSerial(serial) == scan(serial) && srFindCharFromSerial(serial) == scan(serial),
            "a serial lookup found another monster than the scan");
        closed = &chrAutoPlayer[index];
    }
    Require(closed && !srFindCharFromSerial(0x7fffffff), "a missing serial was found");
    const DWORD closedSerial = closed->dwObjectSerial;
    closed->Close();
    Require(!srFindCharFromSerial(closedSerial), "a monster that left its slot was still found by its serial");
    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    return result;
}
} // namespace

// The server's simulation of one crowded field, pinned to the state it reached before the active-slot lists: the
// monsters' positions, motions, targets and wake counters, the players' broadcast cursors and the rand() sequence.
int RunServerTickTests(bool benchmark)
{
    Priston::InitializeCpuFeatures();
    initSinCos();
    ServerMode = TRUE;
    InitPatterns();
    struct CloseModelCache { ~CloseModelCache() { ClosePatterns(); } } closeModels;
    struct Case
    {
        int players, areas, monsters;
        std::uint64_t expected;
    };
    const Case cases[] = {{8, 1, 90, 0xa09da6e733055e47ull}, {300, 3, 256, 0x9b55ea7e398dd9b9ull}};
    for (const auto &test : cases)
    {
        const Result result = Run(test.players, test.areas, test.monsters);
        std::printf("%d players in %d areas, %d monsters an area: %d monsters (%d awake), hash %016llx", test.players,
            test.areas, test.monsters, result.monsters, result.awake, static_cast<unsigned long long>(result.hash));
        if (benchmark)
            std::printf(", srAutoPlayMain %.3f ms, srAutoTransPlay %.3f ms a tick, worst tick %.3f ms", result.playMs,
                result.transMs, result.worstTickMs);
        std::printf("\n");
        Require(result.monsters > test.areas * test.monsters / 2, "too few monsters spawned");
        Require(result.hash == test.expected, "the simulation's state changed");
    }
    std::puts("The server ticks reach the recorded state.");
    return 0;
}
