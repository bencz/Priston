#include "app/HoLinkHeader.h"
#include "assets/textures/ImageDecode.h"
#include "game/skills/AnimationSkillCatalog.h"
#include "presentation/effects/ClassSkillAssets.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "smLib3d/ModelIndex.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>

namespace
{
namespace fs = std::filesystem;
using namespace Priston::Presentation;

void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    Require(file.is_open(), "Cannot read " + path.string());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::string Upper(std::string value)
{
    for (char& c : value) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return value;
}

void DecodeImage(const fs::path& path)
{
    Priston::Render::DecodedImage image;
    Require(Priston::Render::DecodeImageFile(path.string().c_str(), &image),
        "Image decoder rejected " + path.string());
    Require(image.width > 0 && image.height > 0 && !image.rgba.empty(),
        "Empty decoded image: " + path.string());
}

// SetTexture discards the directory in a script's TEXTURE property. Resolve the
// same basename under Effect/Particle, including on a case-sensitive test host.
fs::path FindParticleTexture(std::string reference)
{
    std::replace(reference.begin(), reference.end(), '\\', '/');
    const auto name = Upper(fs::path(reference).filename().string());
    for (const auto& file : fs::directory_iterator("Effect/Particle"))
        if (file.is_regular_file() && Upper(file.path().filename().string()) == name)
            return file.path();
    throw std::runtime_error("Missing particle texture: " + reference);
}

void CheckParticle(ClassParticleAsset asset, std::set<std::string>& textures)
{
    const auto* name = asset.name;
    std::cout << "Validating particle " << name << std::endl;
    std::string path = std::string("Effect\\Particle\\Script\\") + name + ".part";
    std::string hostPath = path;
    std::replace(hostPath.begin(), hostPath.end(), '\\', '/');
    const auto original = ReadFile(hostPath);
    Require(g_NewParticleResMgr.LoadScript(path.data()), "Cannot load " + path);
    std::string key(name);
    auto* script = g_NewParticleResMgr.FindScript(key.data());
    Require(script != nullptr, "Particle resource was not registered: " + key);

    // LoadScript can report success without registering, and its file buffer is
    // bounded. Compare the actual cached tokens with a complete-file tokenizer.
    // Match its text-mode CRLF translation; keep original bytes for the
    // separate read-only check below.
    std::ifstream textInput(hostPath);
    const std::string scriptText{std::istreambuf_iterator<char>(textInput), std::istreambuf_iterator<char>()};
    HoNewParticleEmitterTokenizer complete;
    complete.Tokenize(scriptText.c_str());
    const auto& tokens = script->emitterTokenizer.TokenVector;
    Require(tokens.size() == complete.TokenVector.size(), "Particle token count mismatch: " + key +
        " loaded=" + std::to_string(tokens.size()) + " complete=" + std::to_string(complete.TokenVector.size()));
    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        Require(tokens[i].Type == complete.TokenVector[i].Type &&
            tokens[i].StrValue == complete.TokenVector[i].StrValue, "Cached token mismatch: " + key);
        if (tokens[i].Type != KeywordTexture) continue;
        Require(i + 2 < tokens.size() && tokens[i + 1].Type == Equals && tokens[i + 2].Type == Quote,
            "Malformed texture reference: " + key);
        const auto& quoted = tokens[i + 2].StrValue;
        Require(quoted.size() >= 2, "Empty texture token: " + key);
        auto texture = FindParticleTexture(quoted.substr(1, quoted.size() - 2));
        if (textures.insert(texture.string()).second) DecodeImage(texture);
    }

    struct EmitterScope
    {
        HoNewParticleEmitter emitter;
        ~EmitterScope() { emitter.init(); }
    } scope;
    const bool compiled = scope.emitter.AddScript(script);
    Require(ReadFile(hostPath) == original, "Particle compilation modified an asset: " + key);
    if (asset.status == ParticleAssetStatus::InvalidEventTiming)
    {
        Require(!compiled, "Known invalid timing no longer rejected; review its catalog status: " + key);
        std::cout << "  Pending asset correction: event timing is missing; not started." << std::endl;
        return;
    }
    Require(compiled, "Emitter compiler rejected " + key);
    scope.emitter.SetPos({0, 0, 0});
    scope.emitter.Start();
    // Exercise initial event evaluation and shutdown; do not invent skill cast
    // duration or attach anything to the player's gameplay state.
    constexpr float step = 1.0f / 70.0f;
    for (int frame = 0; frame < 8; ++frame) scope.emitter.Main(frame * step, step);
    scope.emitter.FastStop();
    for (int frame = 8; frame < 708 && scope.emitter.IsRunning(); ++frame)
        scope.emitter.Main(frame * step, step);
    Require(!scope.emitter.IsRunning(), "Particle did not stop: " + key);
    Require(ReadFile(hostPath) == original, "Particle validation modified an asset: " + key);
}

void CheckAnimation(const ClassPresentationAssets& assets, unsigned first, unsigned last)
{
    const auto original = ReadFile(assets.animationIndex);
    auto model = std::make_unique<smMODELINFO>();
    Require(Priston::ModelIndex::Read(assets.animationIndex, original.size(), *model),
        std::string("Cannot read animation index: ") + assets.animationIndex);
    unsigned references = 0;
    for (unsigned i = 0; i < model->MotionCount; ++i)
        for (auto code : model->MotionInfo[i].SkillCodeList)
            if (code >= first && code <= last) ++references;
    Require(references != 0, std::string("Missing imported skill references: ") + assets.name);
    // Presentation preparation must not make unsupported skills selectable or
    // change their INX files. Gameplay bindings are a separate implementation.
    Require(Priston::Game::NormalizeImportedAnimationSkills(assets.animationIndex, original.size(), *model),
        "Imported animation catalog was not recognized");
    for (unsigned i = 0; i < model->MotionCount; ++i)
        for (auto code : model->MotionInfo[i].SkillCodeList)
            Require(code == 0, "Unsupported class animation acquired a gameplay binding");
    Require(ReadFile(assets.animationIndex) == original, "Animation validation modified the INX");
}
}

int RunClassSkillAssetsTests()
{
    std::cout << "Initializing class asset validation" << std::endl;
    struct MaterialScope
    {
        smMATERIAL_GROUP* previous = smMaterialGroup;
        smMATERIAL_GROUP group{512};
        MaterialScope() { smMaterialGroup = &group; g_NewParticleResMgr.init(); }
        ~MaterialScope() { g_NewParticleResMgr.init(); smMaterialGroup = previous; }
    } materials;
    std::set<std::string> particles, textures, sounds;
    unsigned buttons = 0, pendingParticles = 0;
    for (const auto set : {ClassAssetSet::Assassin, ClassAssetSet::Shaman})
    {
        const auto* assets = FindClassPresentationAssets(set);
        Require(assets && assets->skillCount == 16, "T1-T4 asset set is incomplete");
        std::set<std::string> names, stems;
        for (std::size_t i = 0; i < assets->skillCount; ++i)
        {
            const auto& skill = assets->skills[i];
            Require(names.insert(skill.name).second && stems.insert(skill.buttonStem).second,
                "Duplicate class skill or button mapping");
            Require(FindClassSkillAssets(set, skill.name) == &skill, "Skill lookup selected another entry");
            for (const auto suffix : {".bmp", "_.bmp"})
            {
                DecodeImage(std::string(assets->buttonDirectory) + skill.buttonStem + suffix);
                ++buttons;
            }
            for (const auto particle : skill.particles)
                if (particle.name && particles.insert(particle.name).second)
                {
                    CheckParticle(particle, textures);
                    if (particle.status != ParticleAssetStatus::Loadable) ++pendingParticles;
                }
            for (const auto name : skill.sounds)
            {
                if (!name) continue;
                const std::string path = std::string(assets->soundDirectory) + name;
                const auto bytes = ReadFile(path);
                Require(bytes.size() >= 12 && (bytes.compare(0, 4, "RIFF") == 0 || bytes.compare(0, 4, "JODO") == 0) &&
                    bytes.compare(8, 4, "WAVE") == 0, "Invalid WAVE header: " + path);
                sounds.insert(path);
            }
        }
        Require(FindClassSkillAssets(set, "not-a-skill") == nullptr &&
            FindClassSkillAssets(set, "") == nullptr, "Unknown skill silently selected a fallback");
        CheckAnimation(*assets, set == ClassAssetSet::Assassin ? 163 : 183,
            set == ClassAssetSet::Assassin ? 182 : 202);
    }
    const auto unknown = static_cast<ClassAssetSet>(-1);
    Require(FindClassPresentationAssets(unknown) == nullptr &&
        FindClassSkillAssets(unknown, "DarkBolt") == nullptr, "Unknown class silently selected a fallback");
    Require(FindClassSkillAssets(ClassAssetSet::Assassin, "DarkBolt") == nullptr &&
        FindClassSkillAssets(ClassAssetSet::Shaman, "Stinger") == nullptr, "Class asset lookup crossed owners");
    std::cout << "Class presentation: " << buttons << " buttons, " << particles.size()
        << " particle scripts (" << pendingParticles << " pending), " << textures.size() << " textures, " << sounds.size()
        << " sound headers; M6/M7 gameplay bindings remain disabled.\n";
    return 0;
}
