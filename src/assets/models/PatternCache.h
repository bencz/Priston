#pragma once

#include "assets/models/ModelMetadata.h"
#include <smLib3d/Library.h>
#include <filesystem>
#include <array>
#include <memory>
#include <string>

namespace Priston::Assets
{
// Shared authored data and game metadata. Mutable pose evaluation belongs to actors.
struct CharacterModel
{
    std::string name;
    std::string skeletonKey;
    std::filesystem::path directory;
    std::shared_ptr<const smLib3d::Model> model;
    std::shared_ptr<const smLib3d::Model> talk;
    smLib3d::Index talkClip = 0;
    // NPC motion dispatch updates the shared game motion table on the game
    // thread. This state is independent of the immutable native Model.
    mutable smMODELINFO metadata{};
    smLib3d::Bounds bounds;
    // Default, near and distant INX groups, resolved to native mesh indices.
    std::array<std::vector<smLib3d::Index>, 3> lodMeshes;
    int heightFixed = 0, widthFixed = 0, durationTicks = 0;
    // Rest-pose radius of the main meshes, computed once for portrait framing.
    int portraitHalfWidthFixed = 0;
};

// Resolves game INI/INX or a direct model path, upgrades legacy assets in place,
// and shares validated immutable data. Throws on malformed/missing model data.
// Cache entries never own actors or poses. No GPU work occurs here.
std::shared_ptr<const CharacterModel> LoadCharacterModel(const char *name);
// Explicit game retirement: clients drain batches after 32 pending releases;
// servers preserve the last model reference for reuse by subsequent spawns.
void RetireCharacterModel(std::shared_ptr<const CharacterModel> model);
// Releases cache/preload-independent pins at ClosePatterns. Published consumers
// retain their shared data; object destructors do not re-enter the game cache.
void ClearModelCache();
// The same native asset cache without character metadata. directory receives
// the texture root; paths and optional skeleton use the platform asset resolver.
std::shared_ptr<const smLib3d::Model> LoadModel(const std::filesystem::path &path,
    std::filesystem::path &directory, const std::filesystem::path &skeleton = {},
    smLib3d::ImportRole role = smLib3d::ImportRole::Model,
    const smLib3d::AseStageLighting &stageLighting = {});
void ClearPreloadedModels();
// Startup authoring option. Changing it retires weak cache entries; published
// models remain owned by their consumers and are never modified in place.
void SetModelReimport(bool enabled);
}
