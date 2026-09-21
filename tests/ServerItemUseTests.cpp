#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/items/ItemCatalog.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "presentation/audio/effectsnd.h"
#include "core/CpuFeatures.h"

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
int OpenMonsterFromCristal(DWORD, int, int, int, rsPLAYINFO*);
extern int chrMonsterCnt;
extern smCHAR_INFO* chrMonsterList;
extern smCHAR_MONSTER_INFO* chrMonInfoList;
extern sDEF_ITEMINFO* DefaultItems;
extern int DefaultItemCount;
extern STG_AREA* StageArea;
extern int rsCristalEvent;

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
    smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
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
        Require(chrMonsterList[i].lpMonInfo == &chrMonInfoList[i], "Monster metadata pointers moved");
    Require(InitItems(), "Server item initialization failed");
    std::cerr << "Loaded " << DefaultItemCount << " item definitions.\n";
    std::unordered_set<DWORD> loadedItems;
    for (int i = 0; i < DefaultItemCount; ++i)
    {
        const auto code = DefaultItems[i].Item.CODE;
        Require(Priston::Items::FindItemIndex(code) >= 0, "Server definition has no client catalogue identity");
        sITEMINFO item{};
        Require(CreateDefItem(&item, &DefaultItems[i], 0) && item.CODE == code && CheckItemForm(&item),
            "Item generation or authentication failed: " + std::to_string(code));
        loadedItems.insert(code);
    }
    for (const auto& file : std::filesystem::directory_iterator("GameServer/OpenItem"))
    {
        if (!file.is_regular_file() || lstrcmpi(file.path().extension().string().c_str(), ".txt")) continue;
        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = file.path().string();
        if (DecodeItemInfo(path.data(), definition.get()) && definition->Item.CODE)
            Require(loadedItems.count(definition->Item.CODE) != 0,
                "Registered server item was omitted: " + path);
    }

    auto areas = std::make_unique<STG_AREA[]>(STAGE_AREA_MAX);
    StageArea = areas.get();
    sFIELD field{};
    field.State = FIELD_STATE_FOREST;
    auto stage = std::make_unique<smSTAGE3D>();
    std::string path = Priston::Platform::ResolveCaseInsensitivePath("Field/forest/fore-3.smd");
    Require(stage->LoadFile(path.data()) && stage->nVertex > 0, "Battlefield stage cannot load");
    stage->Head = TRUE;
    auto& area = areas[0];
    area.lpField = &field;
    area.lpStage = stage.get();
    int x = 0, y = 0, z = 0;
    for (int i = 0; i < stage->nVertex && y <= 0; ++i)
    {
        x = stage->Vertex[i].x;
        z = stage->Vertex[i].z;
        y = stage->GetHeight(x, z);
    }
    Require(y > 0, "No valid battlefield floor");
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
    for (auto* monster : area.lpCharMonster)
        if (monster) monster->Close();
    area.lpStage = nullptr;
    StageArea = nullptr;
    std::cout << "Loaded " << chrMonsterCnt << " monsters and generated " << DefaultItemCount
              << " item definitions; 12 standard crystal types spawned, town restriction preserved.\n";
}
}

int main()
{
    try { TestContentAndCrystalSpawn(); return 0; }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
