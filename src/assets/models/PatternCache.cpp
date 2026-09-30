#include "platform/Types.h"
#include "core/GameUnits.h"
#include "assets/models/PatternCache.h"
#include "assets/models/ModelIndex.h"
#include "core/diagnostics/Log.h"
#include "platform/FileSystem.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <unordered_map>

namespace Priston::Assets
{
namespace
{
std::string ModelCacheKey(const std::filesystem::path &path)
{
    auto key = std::filesystem::absolute(path).lexically_normal().generic_u8string();
    for (auto &c : key)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return key;
}

struct CachedModel
{
    std::weak_ptr<const smLib3d::Model> model;
    std::filesystem::path directory;
};

struct ModelCache
{
    // Metadata decoding uses process-local INI scratch; serialize that boundary.
    std::mutex mutex;
    std::unordered_map<std::string, std::weak_ptr<const CharacterModel>> characters;
    std::unordered_map<std::string, CachedModel> models;
    smLib3d::AnimationTrackCache animationTracks;
#ifdef _W_SERVER
    std::unordered_map<const CharacterModel *, std::shared_ptr<const CharacterModel>> retiredCharacters;
#else
    // The game drains pending retirements after the thirty-third release.
    std::array<std::shared_ptr<const CharacterModel>, 33> retiredCharacters;
    std::size_t retirementCount = 0;
#endif
    bool forceReimport = false;

    void Clear()
    {
        characters.clear();
        models.clear();
        animationTracks.Clear();
#ifdef _W_SERVER
        retiredCharacters.clear();
#else
        retiredCharacters.fill(nullptr);
        retirementCount = 0;
#endif
    }
};

ModelCache &Cache()
{
    static ModelCache cache;
    return cache;
}

std::shared_ptr<const smLib3d::Model> LoadCachedModel(ModelCache &cache,
    const std::filesystem::path &path, const std::filesystem::path &skeleton,
    smLib3d::ImportRole role, std::filesystem::path &directory,
    const smLib3d::AseStageLighting &stageLighting = {})
{
    auto key = ModelCacheKey(path) + "|" +
        (skeleton.empty() ? std::string{} : ModelCacheKey(skeleton)) + "|" +
        std::to_string(static_cast<unsigned>(role));
    if (role == smLib3d::ImportRole::Stage)
        for (const auto value : {stageLighting.direction[0], stageLighting.direction[1],
            stageLighting.direction[2], stageLighting.brightness, stageLighting.contrast})
            key += "|" + std::to_string(value);
    auto found = cache.models.find(key);
    if (found != cache.models.end())
        if (auto model = found->second.model.lock())
        {
            directory = found->second.directory;
            return model;
        }
    for (auto it = cache.models.begin(); it != cache.models.end();)
        if (it->second.model.expired()) it = cache.models.erase(it); else ++it;
    smLib3d::LoadOptions options;
    options.role = role;
    options.skeleton = skeleton;
    options.stageLighting = stageLighting;
    options.contentRoot = std::filesystem::current_path();
    options.migration = smLib3d::MigrationPolicy::Upgrade;
    options.keepSourceBackup = false;
    options.preferCompiled = true;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
#ifdef _W_SERVER
    // Server model/terrain loading needs geometry and animation, not image
    // conversion, repeated searches for textures absent from server content,
    // or the images a GLB embeds.
    options.migrateTextures = false;
    options.keepEmbeddedImages = false;
#endif
    options.forceReimport = cache.forceReimport;
    if (role == smLib3d::ImportRole::Model)
        options.loadSkeleton = [&](const std::filesystem::path &dependency) {
            std::filesystem::path dependencyDirectory;
            auto path = Platform::NormalizeAssetPath(dependency);
            auto extension = path.extension().string();
            for (auto &c : extension) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (extension == ".ase" || extension == ".glb") path.replace_extension(".smb");
            return LoadCachedModel(cache, path, {},
                smLib3d::ImportRole::Skeleton, dependencyDirectory);
        };
    auto loaded = smLib3d::Load(path, options);
    cache.animationTracks.Share(loaded.asset);
    for (const auto &diagnostic : loaded.diagnostics)
        Log::getInstance()->output(LOG_ERROR, "smLib3d: %s", diagnostic.c_str());
    directory = std::filesystem::absolute(loaded.output.empty() ? path : loaded.output).parent_path();
    auto model = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
    cache.models[key] = {model, directory};
    return model;
}

int ModelGameInteger(double value)
{
    if (!std::isfinite(value) || value < 0 || value > std::numeric_limits<int>::max())
        throw smLib3d::Error("Model exceeds game coordinate or animation range");
    return static_cast<int>(std::ceil(value));
}
}

void SetModelReimport(bool enabled)
{
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    if (cache.forceReimport == enabled) return;
    cache.forceReimport = enabled;
    cache.Clear();
}

void RetireCharacterModel(std::shared_ptr<const CharacterModel> model)
{
    if (!model) return;
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
#ifdef _W_SERVER
    // Keep the last game reference for subsequent spawns. Other actors,
    // preloads or an earlier retirement already keep shared models available.
    if (model.use_count() == 1)
        cache.retiredCharacters.emplace(model.get(), std::move(model));
#else
    cache.retiredCharacters[cache.retirementCount++] = std::move(model);
    if (cache.retirementCount == cache.retiredCharacters.size())
    {
        cache.retiredCharacters.fill(nullptr);
        cache.retirementCount = 0;
    }
#endif
}

void ClearModelCache()
{
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    cache.Clear();
}

std::shared_ptr<const smLib3d::Model> LoadModel(const std::filesystem::path &path,
    std::filesystem::path &directory, const std::filesystem::path &skeleton, smLib3d::ImportRole role,
    const smLib3d::AseStageLighting &stageLighting)
{
    if (path.empty()) throw smLib3d::Error("Empty model path");
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    return LoadCachedModel(cache, Platform::NormalizeAssetPath(path),
        skeleton.empty() ? skeleton : Platform::NormalizeAssetPath(skeleton), role, directory, stageLighting);
}

std::shared_ptr<const CharacterModel> LoadCharacterModel(const char *name)
{
    if (!name || !name[0])
        throw smLib3d::Error("Empty character model path");
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const std::filesystem::path requested(Platform::NormalizeAssetPath(name));
    const auto key = ModelCacheKey(requested);
    const auto found = cache.characters.find(key);
    if (found != cache.characters.end())
        if (auto model = found->second.lock()) return model;
    for (auto it = cache.characters.begin(); it != cache.characters.end();)
        if (it->second.expired()) it = cache.characters.erase(it); else ++it;

    auto result = std::make_shared<CharacterModel>();
    result->name = name;
    std::string extension = requested.extension().string();
    for (auto &c : extension)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    std::filesystem::path modelPath = requested, skeleton;
    if (extension == ".ini" || extension == ".inx" || extension == ".inf" || extension == ".in")
    {
        // The metadata ABI retains 64-byte game paths. GLB/SMD direct loads do
        // not pass through this fixed-width boundary.
        if (result->name.size() >= sizeof(result->metadata.szModelFile))
            throw smLib3d::Error("Character metadata path exceeds the INX contract");
        if (!smModelDecode(result->name.data(), &result->metadata))
            throw smLib3d::Error("Cannot decode character metadata: " + result->name);
        modelPath = Platform::NormalizeAssetPath(result->metadata.szModelFile);
        if (result->metadata.szMotionFile[0])
            skeleton = Platform::NormalizeAssetPath(result->metadata.szMotionFile);
    }
    else if (extension != ".ase" && extension != ".smd" && extension != ".glb")
        throw smLib3d::Error("Unsupported character model extension: " + extension);
    result->skeletonKey = skeleton.empty() ? std::string{} : ModelCacheKey(skeleton);
    result->model = LoadCachedModel(cache, modelPath, skeleton, smLib3d::ImportRole::Model, result->directory);
    if (result->metadata.szTalkMotionFile[0])
    {
        std::filesystem::path directory;
        result->talk = LoadCachedModel(cache, Platform::NormalizeAssetPath(result->metadata.szTalkMotionFile),
            {}, smLib3d::ImportRole::Talk, directory);
        const auto &clips = result->talk->Data().animations;
        if (clips.size() == 2 && clips[0].name == "source" && clips[1].name == "talk")
            result->talkClip = 1;
    }
    if (result->metadata.MotionCount > MOTION_INFO_MAX || result->metadata.TalkMotionCount > TALK_MOTION_INFO_MAX)
        throw smLib3d::Error("Character metadata exceeds motion table bounds" );
    const auto &asset = result->model->Data();
    // INX frame lists number source files from one. SMD ranges use seconds;
    // game metadata uses 30 frames/s and the runtime clock uses 4800 ticks/s.
    for (std::uint32_t motion = 0; motion < result->metadata.MotionCount; ++motion)
    {
        auto &info = result->metadata.MotionInfo[motion];
        if (asset.sourceMotionRanges.empty() || info.MotionFrame <= 0) continue;
        const auto index = static_cast<std::size_t>(info.MotionFrame - 1);
        if (index >= asset.sourceMotionRanges.size())
            throw smLib3d::Error("INX motion references an absent source timeline: " + result->name);
        const auto start = ModelGameInteger(std::round(asset.sourceMotionRanges[index].x * 30.0));
        if (start > std::numeric_limits<int>::max() / 160 ||
            info.StartFrame > std::numeric_limits<int>::max() / 160u - start ||
            info.EndFrame > std::numeric_limits<int>::max() / 160u - start)
            throw smLib3d::Error("INX motion exceeds game animation tick range");
        info.StartFrame += start;
        info.EndFrame += start;
    }
    smLib3d::Pose pose(result->model);
    std::vector<smLib3d::Vec3> positions;
    std::size_t maximumFaces = 0;
    for (const auto &mesh : asset.meshes)
        maximumFaces = std::max(maximumFaces, mesh.indices.size() / 3);
    const auto minimumFaces = std::max(std::size_t(32), maximumFaces / 4);
    double portraitHalfWidth = 0;
    for (smLib3d::Index mesh = 0; mesh < asset.meshes.size(); ++mesh)
    {
        pose.Skin(mesh, positions);
        const bool portraitMesh = asset.meshes[mesh].indices.size() / 3 >= minimumFaces;
        for (const auto &position : positions)
        {
            result->bounds.Include(position);
            if (portraitMesh)
                portraitHalfWidth = std::max({portraitHalfWidth, std::abs(position.x), std::abs(position.z)});
        }
    }
    const auto &dimensions = asset.authoredBounds.empty ? result->bounds : asset.authoredBounds;
    if (!dimensions.empty)
    {
        const auto &low = dimensions.minimum;
        const auto &high = dimensions.maximum;
        // Game collision uses radii measured from the authored origin, not
        // the full AABB extent. Y is vertical in native assets.
        const double width = std::max({std::abs(low.x), std::abs(high.x), std::abs(low.z), std::abs(high.z)});
        result->heightFixed = ModelGameInteger(std::max(std::abs(low.y), std::abs(high.y)) * fONE);
        result->widthFixed = ModelGameInteger(width * fONE);
    }
    result->portraitHalfWidthFixed = portraitHalfWidth > 0 ?
        ModelGameInteger(portraitHalfWidth * fONE) : result->widthFixed;
    if (!asset.animations.empty())
        result->durationTicks = ModelGameInteger(asset.animations.front().duration * 4800.0);
    const _MODELGROUP *groups[] = {&result->metadata.DefaultModel,
        &result->metadata.HighModel, &result->metadata.LowModel};
    for (std::size_t group = 0; group < result->lodMeshes.size(); ++group)
    {
        if (groups[group]->ModelNameCnt < 0 || groups[group]->ModelNameCnt > 4)
            throw smLib3d::Error("INX mesh group exceeds its name table");
        for (smLib3d::Index mesh = 0; mesh < asset.meshes.size(); ++mesh)
        {
            bool selected = groups[group]->ModelNameCnt == 0;
            for (int name = 0; name < groups[group]->ModelNameCnt; ++name)
                selected |= ModelIndex::MatchesGroupName(*groups[group], name, asset.meshes[mesh].name.c_str());
            if (selected) result->lodMeshes[group].push_back(mesh);
        }
    }
    cache.characters[key] = result;
    return result;
}
}
