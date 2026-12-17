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
#include "core/jobs/JobSystem.h"
#include <list>
#include <future>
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

struct Loading
{
    std::uint64_t id = 0;
    std::shared_future<std::shared_ptr<const CharacterModel>> result;
    // The worker building it, when one does; a waiter helps the job system run it.
    Jobs::JobHandle job;
};
struct ModelCache
{
    // The maps, the shared animation tracks and the retention below; models load and build outside it.
    std::mutex mutex;
    // Metadata decoding uses process-local INI scratch; serialize that boundary.
    std::mutex metadataMutex;
    std::unordered_map<std::string, std::weak_ptr<const CharacterModel>> characters;
    // Character models being built, by key: a second request waits for the first.
    std::unordered_map<std::string, Loading> loading;
    std::uint64_t nextLoad = 0;
    std::unordered_map<std::string, CachedModel> models;
    smLib3d::AnimationTrackCache animationTracks;
#ifdef _W_SERVER
    std::unordered_map<const CharacterModel *, std::shared_ptr<const CharacterModel>> retiredCharacters;
#else
    // Retired character models, most recent first, kept while their estimated bytes fit kRetainedBytes so a
    // respawn finds its model loaded.
    struct Retained
    {
        std::shared_ptr<const CharacterModel> model;
        std::size_t bytes = 0;
    };
    std::list<Retained> retired;
    std::unordered_map<const CharacterModel *, std::list<Retained>::iterator> retiredIndex;
    std::size_t retiredBytes = 0;
    std::size_t retiredBudget = std::size_t{256} << 20;
#endif
    bool forceReimport = false;
    // Clear starts a new generation; a load that began in an older one publishes nothing.
    std::uint64_t generation = 0;
    void Clear()
    {
        characters.clear();
        loading.clear();
        models.clear();
        animationTracks.Clear();
#ifdef _W_SERVER
        retiredCharacters.clear();
#else
        retired.clear();
        retiredIndex.clear();
        retiredBytes = 0;
#endif
        ++generation;
    }
};
ModelCache &Cache()
{
    static ModelCache cache;
    return cache;
}

// Loads outside the cache lock; when another load published the same model meanwhile, that one is used.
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
    smLib3d::LoadOptions options;
    std::uint64_t generation;
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        auto found = cache.models.find(key);
        if (found != cache.models.end())
            if (auto model = found->second.model.lock())
            {
                directory = found->second.directory;
                return model;
            }
        for (auto it = cache.models.begin(); it != cache.models.end();)
            if (it->second.model.expired()) it = cache.models.erase(it); else ++it;
        options.forceReimport = cache.forceReimport;
        generation = cache.generation;
    }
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
    for (const auto &diagnostic : loaded.diagnostics)
        Log::getInstance()->output(LOG_ERROR, "smLib3d: %s", diagnostic.c_str());
    const auto loadedDirectory = std::filesystem::absolute(loaded.output.empty() ? path : loaded.output).parent_path();
    std::lock_guard<std::mutex> lock(cache.mutex);
    auto found = cache.models.find(key);
    if (found != cache.models.end())
        if (auto model = found->second.model.lock())
        {
            directory = found->second.directory;
            return model;
        }
    cache.animationTracks.Share(loaded.asset);
    auto model = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
    directory = loadedDirectory;
    if (generation == cache.generation)
        cache.models[key] = {model, directory};
    return model;
}
int ModelGameInteger(double value)
{
    if (!std::isfinite(value) || value < 0 || value > std::numeric_limits<int>::max())
        throw smLib3d::Error("Model exceeds game coordinate or animation range");
    return static_cast<int>(std::ceil(value));
}


template <class T> std::size_t VectorBytes(const std::vector<T> &values)
{
    return values.size() * sizeof(T);
}

std::size_t EstimateModelBytes(const smLib3d::Model &model)
{
    std::size_t bytes = 0;
    const auto &asset = model.Data();
    for (const auto &mesh : asset.meshes)
    {
        bytes += VectorBytes(mesh.positions) + VectorBytes(mesh.normals) + VectorBytes(mesh.tangents) +
            VectorBytes(mesh.colors) + VectorBytes(mesh.indices) + VectorBytes(mesh.primitives) +
            VectorBytes(mesh.skin) + VectorBytes(mesh.influences) + VectorBytes(mesh.lightingVectors) +
            VectorBytes(mesh.collisionNormals);
        for (const auto &uvs : mesh.uvSets)
            bytes += VectorBytes(uvs);
    }
    for (const auto &clip : asset.animations)
        for (const auto &track : clip.tracks)
            bytes += VectorBytes(track->translations) + VectorBytes(track->rotations) + VectorBytes(track->scales) +
                VectorBytes(track->translationTangents) + VectorBytes(track->rotationTangents) +
                VectorBytes(track->scaleTangents) + VectorBytes(track->matrixRotations);
    return bytes + asset.nodes.size() * sizeof(smLib3d::Node);
}

#ifndef _W_SERVER
// The most recently retired model stays whatever its size.
void TrimRetired(ModelCache &cache)
{
    while (cache.retiredBytes > cache.retiredBudget && cache.retired.size() > 1)
    {
        cache.retiredBytes -= cache.retired.back().bytes;
        cache.retiredIndex.erase(cache.retired.back().model.get());
        cache.retired.pop_back();
    }
}
#endif

std::size_t EstimateCharacterBytes(const CharacterModel &character)
{
    return (character.model ? EstimateModelBytes(*character.model) : 0) +
        (character.talk ? EstimateModelBytes(*character.talk) : 0) + sizeof(CharacterModel);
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
    const auto found = cache.retiredIndex.find(model.get());
    if (found != cache.retiredIndex.end())
    {
        cache.retired.splice(cache.retired.begin(), cache.retired, found->second);
        return;
    }
    const auto bytes = EstimateCharacterBytes(*model);
    cache.retired.push_front({std::move(model), bytes});
    cache.retiredIndex[cache.retired.front().model.get()] = cache.retired.begin();
    cache.retiredBytes += bytes;
    TrimRetired(cache);
#endif
}

void SetRetainedCharacterBudget(std::size_t bytes)
{
#ifdef _W_SERVER
    (void)bytes;
#else
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    cache.retiredBudget = bytes;
    TrimRetired(cache);
#endif
}

std::size_t RetainedCharacterBytes()
{
#ifdef _W_SERVER
    return 0;
#else
    auto &cache = Cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    return cache.retiredBytes;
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
    return LoadCachedModel(Cache(), Platform::NormalizeAssetPath(path),
        skeleton.empty() ? skeleton : Platform::NormalizeAssetPath(skeleton), role, directory, stageLighting);
}

namespace
{
// The paths a character's metadata names: its model, and the skeleton its motions use.
struct CharacterSource
{
    std::shared_ptr<CharacterModel> result;
    std::filesystem::path modelPath, skeleton;
};

// Decodes the INI/INX metadata (game INI scratch: callers serialize it) or takes a direct model path.
CharacterSource DecodeCharacter(const char *name)
{
    CharacterSource source;
    auto &result = source.result;
    result = std::make_shared<CharacterModel>();
    result->name = name;
    const std::filesystem::path requested(Platform::NormalizeAssetPath(name));
    std::string extension = requested.extension().string();
    for (auto &c : extension)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    source.modelPath = requested;
    if (extension == ".ini" || extension == ".inx" || extension == ".inf" || extension == ".in")
    {
        // The metadata ABI retains 64-byte game paths. GLB/SMD direct loads do
        // not pass through this fixed-width boundary.
        if (result->name.size() >= sizeof(result->metadata.szModelFile))
            throw smLib3d::Error("Character metadata path exceeds the INX contract");
        if (!smModelDecode(result->name.data(), &result->metadata))
            throw smLib3d::Error("Cannot decode character metadata: " + result->name);
        source.modelPath = Platform::NormalizeAssetPath(result->metadata.szModelFile);
        if (result->metadata.szMotionFile[0])
            source.skeleton = Platform::NormalizeAssetPath(result->metadata.szMotionFile);
    }
    else if (extension != ".ase" && extension != ".smd" && extension != ".glb")
        throw smLib3d::Error("Unsupported character model extension: " + extension);
    return source;
}

// Loads a decoded character's models and derives its bounds and mesh groups; no game INI state, so any thread.
std::shared_ptr<const CharacterModel> BuildCharacter(ModelCache &cache, CharacterSource source)
{
    auto &result = source.result;
    const auto &modelPath = source.modelPath;
    const auto &skeleton = source.skeleton;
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
    return result;
}

// Builds a character model once: a request while it is built waits for that build (running its job if none ran it).
std::shared_future<std::shared_ptr<const CharacterModel>> RequestCharacter(const char *name, bool worker)
{
    if (!name || !name[0])
        throw smLib3d::Error("Empty character model path");
    auto &cache = Cache();
    const auto key = ModelCacheKey(Platform::NormalizeAssetPath(name));
    auto promise = std::make_shared<std::promise<std::shared_ptr<const CharacterModel>>>();
    std::uint64_t id = 0, generation = 0;
    std::shared_future<std::shared_ptr<const CharacterModel>> pendingResult, result;
    Jobs::JobHandle pendingJob;
    bool waiting = false;
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto found = cache.characters.find(key);
        if (found != cache.characters.end())
            if (auto model = found->second.lock())
            {
                promise->set_value(std::move(model));
                return promise->get_future().share();
            }
        const auto building = cache.loading.find(key);
        if (building != cache.loading.end())
        {
            pendingResult = building->second.result;
            pendingJob = building->second.job;
            waiting = true;
        }
        else
        {
            for (auto it = cache.characters.begin(); it != cache.characters.end();)
                if (it->second.expired()) it = cache.characters.erase(it); else ++it;
            id = ++cache.nextLoad;
            generation = cache.generation;
            result = promise->get_future().share();
            cache.loading[key] = {id, result, {}};
        }
    }
    if (waiting)
    {
        if (!worker)
            Jobs::JobSystem::Instance().Wait(pendingJob);
        return pendingResult;
    }
    const auto finish = [&cache, key, id, generation, promise](std::shared_ptr<const CharacterModel> model,
        std::exception_ptr error) {
        {
            std::lock_guard<std::mutex> lock(cache.mutex);
            const auto pending = cache.loading.find(key);
            if (pending != cache.loading.end() && pending->second.id == id)
                cache.loading.erase(pending);
            if (model && generation == cache.generation)
                cache.characters[key] = model;
        }
        if (error) promise->set_exception(error);
        else promise->set_value(std::move(model));
    };
    CharacterSource source;
    try
    {
        std::lock_guard<std::mutex> lock(cache.metadataMutex);
        source = DecodeCharacter(name);
    }
    catch (...)
    {
        finish(nullptr, std::current_exception());
        return result;
    }
    if (!worker)
    {
        try { finish(BuildCharacter(cache, std::move(source)), nullptr); }
        catch (...) { finish(nullptr, std::current_exception()); }
        return result;
    }
    auto job = Jobs::JobSystem::Instance().Submit([&cache, finish, source = std::move(source)]() mutable {
        try { finish(BuildCharacter(cache, std::move(source)), nullptr); }
        catch (...) { finish(nullptr, std::current_exception()); }
    }, Jobs::Priority::Background);
    std::lock_guard<std::mutex> lock(cache.mutex);
    const auto pending = cache.loading.find(key);
    if (pending != cache.loading.end() && pending->second.id == id)
        pending->second.job = job;
    return result;
}
}

std::shared_ptr<const CharacterModel> LoadCharacterModel(const char *name)
{
    return RequestCharacter(name, false).get();
}

std::shared_future<std::shared_ptr<const CharacterModel>> PreloadCharacterModel(const char *name)
{
    return RequestCharacter(name, true);
}
}
