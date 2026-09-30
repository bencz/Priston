#include "platform/Types.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "assets/models/PatternCache.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
void RequireItem(bool value, const char *message)
{
    if (!value) throw std::runtime_error(message);
}
}

int RunWorldItemTests()
{
    const auto directory = std::filesystem::current_path() /
        ("native-items-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    struct Cleanup
    {
        std::filesystem::path directory, previous = std::filesystem::current_path();
        ~Cleanup()
        {
            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);
            ClosePatterns();
            DeleteCriticalSection(&cLoadSection);
        }
    } cleanup{directory};
    std::filesystem::current_path(directory);
    InitPatterns();
    smLib3d::Asset source;
    source.texturesMigrated = true;
    source.nodes.resize(1);
    source.nodes[0].name = "item";
    source.meshes.resize(1);
    auto &mesh = source.meshes[0];
    mesh.node = 0;
    mesh.positions = {{-2, -1, 0}, {2, 0, 0}, {0, 3, 0}};
    mesh.indices = {0, 1, 2};
    mesh.primitives = {{0, 3, smLib3d::NoIndex}};
    smLib3d::Save("Item.smd", source);

    auto model = Priston::Assets::LoadCharacterModel("Item.smd");
    RequireItem(model == Priston::Assets::LoadCharacterModel("./item.SMD"),
        "Normalized model paths did not share immutable data");
    RequireItem(model->heightFixed == 3 * fONE && model->widthFixed == 2 * fONE,
        "Native model bounds changed game units");
    scITEM first, second;
    RequireItem(AddLoaderItem(&first, const_cast<char *>("Item.smd")) == TRUE &&
        first.DisplayFlag && !first.PatLoading && first.Model == model && first.Pose,
        "Real item loading did not publish a native model and pose");
    second = first;
    smLib3d::Matrix root;
    root(0, 3) = 17;
    second.Pose->SetRootTransform(root);
    RequireItem(first.Pose->World()[0](0, 3) == 0 && second.Pose->World()[0](0, 3) == 17,
        "Copied dropped items shared mutable pose state");
    RequireItem(AddLoaderItem(&first, const_cast<char *>("missing.smd")) == FALSE &&
        first.Model == model && first.DisplayFlag && !first.PatLoading,
        "Failed item load replaced its last valid model or reported success");
    std::ofstream("broken.smd", std::ios::binary) << "invalid asset";
    RequireItem(AddLoaderItem(&first, const_cast<char *>("broken.smd")) == FALSE && first.Model == model,
        "Malformed model was published");
    const std::weak_ptr<const smLib3d::Model> weak = model->model;
    model.reset();
    first.Close();
    RequireItem(!weak.expired() && second.Model && second.Pose,
        "Closing one item invalidated another instance");
    second.Init();
    RequireItem(!weak.expired() && !second.Model && !second.Pose && !second.DisplayFlag,
        "Item initialization lost pending retirement or retained instance state");
    Priston::Assets::ClearModelCache();
    RequireItem(weak.expired(), "The model cache retained retired items after shutdown");
    std::cout << "Native item load, failure and independent ownership regressions passed.\n";
    return 0;
}
