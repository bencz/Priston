#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "presentation/audio/effectsnd.h"
#include "core/CpuFeatures.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>

int Server_AllocMemory();
int Server_RemoveMemory();
int InitMonster();
int InitItems();
int ConvertMonsterNames();
int OpenMonsterFromCristal(DWORD, int, int, int, rsPLAYINFO*);
extern int chrMonsterCnt;
extern smCHAR_INFO* chrMonsterList;
extern smCHAR_MONSTER_INFO* chrMonInfoList;
extern sDEF_ITEMINFO* DefaultItems;
extern int DefaultItemCount;
extern STG_AREA* StageArea;
extern int rsCristalEvent;
int rsCheckTotalExpMoney(rsPLAYINFO* lpPlayInfo, TRANS_TOTAL_EXPMONEY* TransTotalExpMoney);

namespace
{
void Require(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}
void TestContentAndCrystalSpawn()
{
    Priston::InitializeCpuFeatures();
    initSinCos();
    ServerMode = TRUE;
    InitPatterns();
    struct CloseModelCache { ~CloseModelCache() { ClosePatterns(); } } closeModels;
    std::size_t files = 0;
    for (const auto& file : std::filesystem::directory_iterator("GameServer/Monster"))
        if (file.is_regular_file() && lstrcmpi(file.path().extension().string().c_str(), ".inf") == 0) ++files;
    Require(files > 400, "Fixture must expose the truncated monster catalogue");
    Require(Server_AllocMemory() && InitMonster(), "Monster initialization failed");
    struct FreeServerStorage { ~FreeServerStorage() { Server_RemoveMemory(); } } freeStorage;
    Require(chrMonsterCnt == static_cast<int>(files), "Monster definition count: loaded " +
        std::to_string(chrMonsterCnt) + ", expected " + std::to_string(files));
    std::cerr << "Loaded all " << chrMonsterCnt << " monster definitions.\n";
    for (int i = 0; i < chrMonsterCnt; ++i)
        Require(rsMonsterInfo(chrMonsterList[i]) == &chrMonInfoList[i], "A monster definition does not name its own metadata");
    // Catalogue values against their storage: gold ranges above 32767 (up to
    // 37500), life at most 32767 and per-kill experience above INT32_MAX.
    int widestGold = 0;
    std::int64_t largestExp = 0;
    for (int i = 0; i < chrMonsterCnt; ++i)
    {
        const auto& info = chrMonInfoList[i];
        for (int item = 0; item < info.FallItemCount; ++item)
            if (info.FallItems[item].dwItemCode == (sinGG1 | sin01))
            {
                Require(info.FallItems[item].sPrice[0] >= 0 &&
                    info.FallItems[item].sPrice[0] <= info.FallItems[item].sPrice[1], "A gold drop range wrapped");
                widestGold = std::max(widestGold, info.FallItems[item].sPrice[1]);
            }
        Require(chrMonsterList[i].Life[1] >= 1 && chrMonsterList[i].Life[0] == chrMonsterList[i].Life[1],
            "A monster's life wrapped on load");
        largestExp = std::max(largestExp, info.GetExp);
    }
    Require(widestGold == 40000, "The widest gold drop range is not the catalogue's 40000: " + std::to_string(widestGold));
    Require(largestExp == 3050000000LL, "The largest kill experience is not the catalogue's 3,050,000,000");
    Require(InitItems(), "Server item initialization failed");
    std::cerr << "Loaded " << DefaultItemCount << " item definitions.\n";
    std::unordered_set<DWORD> loadedItems;
    for (int i = 0; i < DefaultItemCount; ++i)
    {
        const auto code = DefaultItems[i].Item.CODE;
        Require(code && GetSinItemNumFromCode(code) >= 0, "Server definition has no client catalogue identity");
        sITEMINFO item{};
        Require(CreateDefItem(&item, &DefaultItems[i], 0) && item.CODE == code && CheckItemForm(&item),
            "Item generation or authentication failed: " + std::to_string(code));
        loadedItems.insert(code);
    }
    int expectedDefinitions = 0;
    for (const auto& file : std::filesystem::directory_iterator("GameServer/OpenItem"))
    {
        if (!file.is_regular_file() || lstrcmpi(file.path().extension().string().c_str(), ".txt")) continue;
        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = file.path().string();
        if (DecodeItemInfo(path.data(), definition.get()) && definition->Item.CODE)
        {
            ++expectedDefinitions;
            Require(loadedItems.count(definition->Item.CODE) != 0,
                "Registered server item was omitted: " + path);
        }
    }
    Require(DefaultItemCount == expectedDefinitions,
        "Server truncated registered item variants: loaded " + std::to_string(DefaultItemCount) +
        ", expected " + std::to_string(expectedDefinitions));

    auto areas = std::make_unique<STG_AREA[]>(STAGE_AREA_MAX);
    StageArea = areas.get();
    sFIELD field{};
    field.State = FIELD_STATE_FOREST;
    const auto path = Priston::Platform::NormalizeAssetPath("Field/forest/fore-3.smd");
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Stage;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    auto model = std::make_shared<const smLib3d::Model>(smLib3d::Load(path, options).asset);
    auto stage = std::make_unique<Priston::World::Stage>(model, std::filesystem::path(path).parent_path());
    auto& area = areas[0];
    area.lpField = &field;
    area.lpStage = stage.get();
    int x = 0, y = 0, z = 0;
    smLib3d::Pose rest(model);
    std::vector<smLib3d::Vec3> positions;
    for (smLib3d::Index mesh = 0; mesh < model->Data().meshes.size() && y <= 0; ++mesh)
    {
        rest.Skin(mesh, positions);
        for (const auto &position : positions)
        {
            x = Priston::WorldToFixed(position.x); z = Priston::WorldToFixed(position.z);
            y = stage->GetHeight(x, z);
            if (y > 0) break;
        }
    }
    Require(y > 0, "No valid battlefield floor");

    // Ground items leave at their time: gold first, then the rest, and the slot scan shrinks with them.
    {
        psITEM gold{};
        gold.state = TRUE;
        gold.ItemInfo.CODE = sinGG1 | sin01;
        psITEM sword{};
        sword.state = TRUE;
        sword.ItemInfo.CODE = sinWS1 | sin01;
        STG_ITEMS* const goldOnGround = area.AddItem(&gold, x >> FLOATNS, y >> FLOATNS, z >> FLOATNS);
        STG_ITEMS* const swordOnGround = area.AddItem(&sword, x >> FLOATNS, y >> FLOATNS, z >> FLOATNS);
        Require(goldOnGround && swordOnGround && area.ItemSlotsUsed == 2, "items were not placed on the ground");
        area.ExpireItems(goldOnGround->dwLoseTime);
        Require(goldOnGround->state && swordOnGround->state, "an item left before its time");
        area.ExpireItems(goldOnGround->dwLoseTime + 1);
        Require(!goldOnGround->state && swordOnGround->state && area.ItemSlotsUsed == 2, "gold did not leave at its time");
        area.ExpireItems(swordOnGround->dwLoseTime + 1);
        Require(!swordOnGround->state && area.ItemSlotsUsed == 0 && !area.FindItem(swordOnGround->x, swordOnGround->y, swordOnGround->z),
            "an item outlived its time");
    }
    area.StartPoint[0].state = TRUE;
    area.StartPoint[0].x = x / fONE;
    area.StartPoint[0].z = z / fONE;
    rsCristalEvent = 0;
    std::cerr << "Requesting Hopy crystal at " << x << ',' << y << ',' << z << '\n';
    Require(OpenMonsterFromCristal(sinGP1 | sin01, x, y, z, nullptr) == TRUE,
        "Hopy crystal did not spawn its monster");
    Require(area.MonsterCount == 1 && area.lpCharMonster[0] && area.lpCharMonster[0]->Flag &&
        area.lpCharMonster[0]->smCharInfo.dwCharSoundCode == snCHAR_SOUND_HOPT,
        "Hopy crystal spawned the wrong monster or an inactive actor");
    field.State = FIELD_STATE_VILLAGE;
    Require(OpenMonsterFromCristal(sinGP1 | sin01, x, y, z, nullptr) == FALSE && area.MonsterCount == 1,
        "Crystal use bypassed the town restriction");
    field.State = FIELD_STATE_FOREST;
    const DWORD crystals[] = {sin02, sin03, sin04, sin05, sin06, sin07, sin08, sin09, sin11, sin12, sin13};
    for (const auto crystal : crystals)
    {
        const int previous = area.MonsterCount;
        Require(OpenMonsterFromCristal(sinGP1 | crystal, x, y, z, nullptr) == TRUE &&
            area.MonsterCount == previous + 1,
            "Standard crystal spawn failed: " + std::to_string(sinGP1 | crystal));
    }

    // Kill-triggered summons, with the names the running server holds.
    ConvertMonsterNames();
    for (const auto& summon : srOpenKidMonster)
        Require(rsFindCatalogueMonster(summon.szParentMonName) && rsFindCatalogueMonster(summon.szChildMonName),
            "A kid-monster summon names a monster outside the catalogue");
    for (const auto& summon : srOpenSODCrystalGuardMonster)
        Require(rsFindCatalogueMonster(summon.szParentMonName) && rsFindCatalogueMonster(summon.szChildMonName),
            "A crystal tower guard names a monster outside the catalogue");
    auto killerInfo = std::make_unique<rsPLAYINFO>();
    ZeroMemory(killerInfo.get(), sizeof(rsPLAYINFO));
    rsPLAYINFO& killer = *killerInfo;
    const auto kill = [&](STG_AREA& in, const char* name, int atX, int atZ)
    {
        auto monster = std::make_unique<smCHAR>();
        std::memcpy(&monster->smCharInfo, rsFindCatalogueMonster(name), sizeof(smCHAR_INFO));
        monster->pX = atX;
        monster->pY = y;
        monster->pZ = atZ;
        monster->lpExt1 = &in;
        const int before = in.MonsterCount;
        const int opened = rsOpenKilledMonsterSummons(monster.get(), &killer);
        Require(in.MonsterCount == before + opened, "Summons were reported but not opened");
        return opened;
    };
    Require(kill(area, "Wanted Morif", x, z) == 3, "The Wanted Morif did not call its three Mini Morifs");
    Require(kill(area, "fire crystal", x, z) == 0, "A crystal tower outside Bless Castle called guards");
    auto& castle = areas[rsCASTLE_FIELD];
    castle.lpField = &field;
    castle.lpStage = stage.get();
    castle.StartPoint[0] = area.StartPoint[0];
    const int gateX = 34560 * fONE, gateZ = -25785 * fONE;
    Require(kill(castle, "fire crystal", gateX, gateZ) == 10, "A Bless Castle crystal tower did not call its guards");
    Require(kill(castle, "castledoor", gateX, gateZ) == 6, "The Bless Castle gate did not call its soldiers");
    Require(kill(castle, "Mini morif", gateX, gateZ) == 0, "A monster that summons nothing called others");
    for (auto* monster : castle.lpCharMonster)
        if (monster) monster->Close();
    castle.lpStage = nullptr;

    for (auto* monster : area.lpCharMonster)
        if (monster) monster->Close();
    area.lpStage = nullptr;
    StageArea = nullptr;
    std::cout << "Loaded " << chrMonsterCnt << " monsters and generated " << DefaultItemCount
              << " item definitions; 12 standard crystal types spawned, town restriction preserved.\n";
}
}

int RunExpTotalsTests()
{
    // The client report is compared with the server total it had acknowledged,
    // not with awards still in flight; claiming more than was sent is still flagged.
    constexpr std::int64_t award = 3000000000LL;
    constexpr DWORD monsterSerial = 0x7001;
    auto player = std::make_unique<rsPLAYINFO>();
    ZeroMemory(player.get(), sizeof(rsPLAYINFO));
    player->smCharInfo.Level = CHAR_LEVEL_MAX - 1;
    player->spEXP_Out = award * 2;
    TRANS_TOTAL_EXPMONEY report{};
    report.size = sizeof(report);
    report.code = smTRANSCODE_CHECK_EXPMONEY;
    report.sServerExp.Counter = 1;
    report.sServerExp.InputExp = award;
    report.sServerExp.Total1 = GetAddExpProtectCode(award, monsterSerial);
    report.sServerExp.Total2 = report.sServerExp.Total1 ^ award;
    dwPlayServTime = 1000;
    rsCheckTotalExpMoney(player.get(), &report);
    Require(player->dwHopeDisconnectTime == 0, "An EXP award still in flight disconnected the player");
    report.sServerExp.InputExp = 0;
    rsCheckTotalExpMoney(player.get(), &report);
    Require(player->dwHopeDisconnectTime == 0, "An award the client could not apply disconnected the player");
    report.sServerExp.InputExp = award * 3;
    rsCheckTotalExpMoney(player.get(), &report);
    Require(player->dwHopeDisconnectTime != 0, "Client EXP above the server total was accepted");
    std::cout << "64-bit EXP totals: in-flight and unapplied awards accepted, inflated client total flagged.\n";
    return 0;
}

int RunItemOrganizationTests();
int RunWikiRobesTests();
int RunWikiEquipmentTests();
int RunWikiAccessoriesTests();
int RunWikiMeleeWeaponsTests();
int RunWikiRangedWeaponsTests();
int RunWikiMagicWeaponsTests();
int RunModelLoadingTests();
int RunActorNameTests();
int RunBlessCastleStateTests();
int RunPerfectItemTests();
int RunServerSessionTests();
int RunAssassinSkillServerTests();
int RunShamanSkillServerTests();
int RunSkillLevelServerTests();
int RunChangeJob5QuestTests();
int RunEliteQuestTests();
int RunDropTableTests();
int RunMartialArtistSkillServerTests();
int RunTierFiveSkillServerTests();
int RunCombatRulesTests();
int RunServerTickTests(bool benchmark);
int RunTransportServerTests();
int RunLoginVerificationTests();

int main(int argc, char** argv)
{
    if (!Priston::Items::InitializeItemTable()) return 1;
    try {
        if (argc == 2 && std::string(argv[1]) == "--transport-server")
            return RunTransportServerTests();
        if (argc == 2 && std::string(argv[1]) == "--login-verification")
            return RunLoginVerificationTests();
        if (argc >= 2 && std::string(argv[1]) == "--server-tick")
            return RunServerTickTests(argc == 3 && std::string(argv[2]) == "--benchmark");
        if (argc == 2 && std::string(argv[1]) == "--shaman-skills")
            return RunShamanSkillServerTests();
        if (argc == 2 && std::string(argv[1]) == "--skill-levels")
            return RunSkillLevelServerTests();
        if (argc == 2 && std::string(argv[1]) == "--changejob5-quest")
            return RunChangeJob5QuestTests();
        if (argc == 2 && std::string(argv[1]) == "--elite-quest")
            return RunEliteQuestTests();
        if (argc == 2 && std::string(argv[1]) == "--martial-artist-skills")
            return RunMartialArtistSkillServerTests();
        if (argc == 2 && std::string(argv[1]) == "--tier-five-skills")
            return RunTierFiveSkillServerTests();
        if (argc == 2 && std::string(argv[1]) == "--assassin-skills")
            return RunAssassinSkillServerTests();
        if (argc == 2 && std::string(argv[1]) == "--sessions")
            return RunServerSessionTests();
        if (argc == 2 && std::string(argv[1]) == "--drop-tables")
            return RunDropTableTests();
        if (argc == 2 && std::string(argv[1]) == "--exp-totals")
            return RunExpTotalsTests();
        if (argc == 2 && std::string(argv[1]) == "--model-loading")
            return RunModelLoadingTests();
        if (argc == 2 && std::string(argv[1]) == "--actor-names")
            return RunActorNameTests();
        if (argc == 2 && std::string(argv[1]) == "--bless-castle-state")
            return RunBlessCastleStateTests();
        if (argc == 2 && std::string(argv[1]) == "--perfect-items")
            return RunPerfectItemTests();
        if (argc == 2 && std::string(argv[1]) == "--combat-rules")
            return RunCombatRulesTests();
        if (argc == 2 && std::string(argv[1]) == "--item-organization")
            return RunItemOrganizationTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-robes")
            return RunWikiRobesTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-equipment")
            return RunWikiEquipmentTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-accessories")
            return RunWikiAccessoriesTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-melee-weapons")
            return RunWikiMeleeWeaponsTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-ranged-weapons")
            return RunWikiRangedWeaponsTests();
        if (argc == 2 && std::string(argv[1]) == "--wiki-magic-weapons")
            return RunWikiMagicWeaponsTests();
        TestContentAndCrystalSpawn(); return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
