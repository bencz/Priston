#include "app/HoLinkHeader.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoEffectMain.h"
#include "app/sinLinkHeader.h"

#include <algorithm>
#include <iterator>
#include <list>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct MaterialScope
{
    Priston::Render::EffectMaterialGroup* previous = smMaterialGroup;
    Priston::Render::EffectMaterialGroup group{200};
    MaterialScope() { smMaterialGroup = &group; }
    ~MaterialScope() { smMaterialGroup = previous; }
};
}

// A trail ring follows the list it replaced through every operation the particles use, growing as it fills.
void TraceRingMatchesList()
{
    TraceRing<int> ring;
    std::list<int> list;
    unsigned state = 12345;
    for (int step = 0; step < 4000; ++step)
    {
        state = state * 1103515245u + 12345u;
        const unsigned operation = (state >> 16) % 6;
        const int value = int(state >> 8);
        if (operation <= 1 || list.empty()) { ring.push_front(value); list.push_front(value); }
        else if (operation == 2) { ring.push_back(value); list.push_back(value); }
        else if (operation == 3) { ring.pop_front(); list.pop_front(); }
        else if (operation == 4) { ring.pop_back(); list.pop_back(); }
        else if (step % 500 == 5) { ring.clear(); list.clear(); }
        Require(ring.size() == list.size() && ring.empty() == list.empty() &&
            std::equal(ring.begin(), ring.end(), list.begin(), list.end()),
            "A trail ring differs from the list it replaced");
    }
    const TraceRing<int> &constant = ring;
    Require(std::equal(constant.begin(), constant.end(), list.begin(), list.end()), "A read-only trail ring differs");
}

// The effect pool's scans end past its last occupied slot: an allocation raises the end, a freed slot below it is
// reused first, and a tick lowers the end past the freed slots at its top.
void AssaEffectPoolEnd()
{
    const int base = cAssaEffectEnd;
    int slots[3];
    for (int &slot : slots)
    {
        slot = GetAssaEffect();
        cAssaEffect[slot] = new cASSAEFFECT;
        cAssaEffect[slot]->Max_Time = 1000;
    }
    Require(slots[0] == base && slots[1] == base + 1 && slots[2] == base + 2 && cAssaEffectEnd == base + 3,
        "Effect allocations did not raise the pool's end");
    cAssaEffect[slots[1]]->Max_Time = 0;
    MainAssaEffect();
    Require(!cAssaEffect[slots[1]] && cAssaEffectEnd == base + 3 && GetAssaEffect() == slots[1] &&
        cAssaEffectEnd == base + 3, "A freed slot below the end was not reused, or moved the end");
    cAssaEffect[slots[2]]->Max_Time = 0;
    MainAssaEffect();
    Require(!cAssaEffect[slots[2]] && cAssaEffectEnd == base + 1, "A tick kept the end past freed slots");
    cAssaEffect[slots[0]]->Max_Time = 0;
    MainAssaEffect();
    Require(cAssaEffectEnd == base, "The pool's end did not return when it emptied");
}

// An effect script runs once: a later load replays its recorded calls without reading or compiling it again (the
// file changes between the loads) and builds the same controllers.
void EffectScriptReplay()
{
    const std::filesystem::path file = "effect-script-replay.lua";
    const char *const script = "Begin(\"Parent\")\nInitPos(1, 2, 3)\n"
        "Begin(\"Billboard\")\nInitPos(4, 5, 6)\nInitLoop(2)\nInitColor(1, 0.5, 0.25, 1)\n"
        "EventFadeColor(0.5, 0, 0, 0, 0)\nEnd()\n"
        "Begin(\"Billboard\")\nInitPos(7, 8, 9)\nInitLoop(3)\nEnd()\nEnd()\n";
    { std::ofstream output(file, std::ios::binary); output << script; }
    const unsigned runs = MainWindow.ScriptRuns();
    HoEffectGroup *first = MainWindow.LoadScript(file.string().c_str());
    Require(first && MainWindow.ScriptRuns() == runs + 1, "An effect script did not run on its first load");
    { std::ofstream output(file, std::ios::binary); output << "Begin(\"Parent\")\nEnd()\n"; }
    HoEffectGroup *second = MainWindow.LoadScript(file.string().c_str());
    std::filesystem::remove(file);
    Require(second && second != first && MainWindow.ScriptRuns() == runs + 1,
        "A loaded effect script ran again instead of replaying its calls");
    Require(first->Controllers().size() == 2 && second->Controllers().size() == 2,
        "A replayed effect script built other controllers");
    for (std::size_t index = 0; index < 2; ++index)
    {
        auto &a = *first->Controllers()[index], &b = *second->Controllers()[index];
        Require(a.GetLoop() == b.GetLoop() && a.GetLoop() == int(index) + 2 &&
            a.GetTranslate().x == b.GetTranslate().x && a.GetTranslate().y == b.GetTranslate().y &&
            a.GetTranslate().z == b.GetTranslate().z && a.GetTranslate().x == 4.0f + 3.0f * float(index),
            "A replayed effect script set other controller values");
    }
    delete first;
    delete second;
}

int RunParticleResourceTests()
{
    EffectScriptReplay();
    TraceRingMatchesList();
    AssaEffectPoolEnd();
    MaterialScope materials;
    HoNewParticleResMgr resources;
    // The updated release has 173 particle textures, exceeding the old 150 limit.
    for (int index = 0; index < 173; ++index)
    {
        const auto name = "release-" + std::to_string(index) + ".bmp";
        const int material = resources.AddTexture(name.c_str());
        Require(material == index, "Release particle texture was replaced by another material");
        const auto& entry = materials.group.smMaterial[material];
        Require(entry.BlendType == SMMAT_BLEND_LAMP && entry.smTexture[0],
            "Particle lost its emissive material or texture");
    }
    Require(resources.AddTexture("RELEASE-12.BMP") == 12,
        "Existing particle texture was not reused after preload exceeded 150");
    Require(materials.group.MaterialCount == 173, "Case-insensitive lookup allocated a duplicate material");
    Require(resources.AddTexture(std::string(300, 'x').c_str()) == -1,
        "Oversized texture name was accepted");
    Require(resources.AddTexture("after-error.tga") == 173,
        "Failed texture creation poisoned the resource cache");
    materials.group.MaxMaterial = static_cast<int>(materials.group.MaterialCount);
    Require(resources.AddTexture("exhausted.bmp") == -1, "Material exhaustion aliased a valid material");
    Require(resources.AddTexture("release-12.bmp") == 12, "Full material table prevents cache lookup");
    materials.group.MaxMaterial = 200;
    Require(resources.AddTexture("exhausted.bmp") == 174, "Failed resource cannot be retried");
    Require(resources.AddTexture(nullptr) == -1 && resources.AddTexture("") == -1,
        "Empty texture name was accepted");
    Require(resources.SearchingAddTexture("missing-particle-folder/*.*") == FALSE,
        "Missing particle directory was treated as a successful preload");
    {
        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() /
            ("priston-particles-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        struct Cleanup
        {
            fs::path path;
            ~Cleanup() { std::error_code error; fs::remove_all(path, error); }
        } cleanup{root};
        fs::create_directories(root / "directory.bmp");
        for (int index = 0; index < 173; ++index)
            std::ofstream(root / ("preload-" + std::to_string(index) + (index % 2 ? ".TGA" : ".bmp"))).put('x');
        std::ofstream(root / "Thumbs.db").put('x');
        std::ofstream(root / "README").put('x');
        MaterialScope preloadMaterials;
        HoNewParticleResMgr preload;
        Require(preload.SearchingAddTexture((root / "*.*").string().c_str()) == TRUE,
            "Release-sized preload failed");
        Require(preloadMaterials.group.MaterialCount == 173, "Preload included non-texture files");
        const auto count = preloadMaterials.group.MaterialCount;
        const int reused = preload.AddTexture("preload-1.tga");
        Require(reused >= 0 && preloadMaterials.group.MaterialCount == count,
            "Preloaded texture cannot be reused");

        const std::string script =
            "particlesystem \"ReadBoundary\" 1.00 {\r\n"
            " position = XYZ(0,0,0)\r\n"
            " eventsequence \"Sprite\" {\r\n"
            "  sourceblendmode = BLEND_LAMP\r\n"
            "  numparticles = 1\r\n"
            "  emitrate = 1\r\n"
            "  lifetime = 1\r\n"
            "  texture = \"flare.bmp\"\r\n"
            "  initial size = 20\r\n"
            "  fade so final size = 1\r\n"
            " }\r\n"
            "}\r\n";
        const auto scriptPath = root / "read-boundary.part";
        { std::ofstream output(scriptPath, std::ios::binary); output << script; }
        std::ifstream input(scriptPath); // Same text-mode translation as LoadScript.
        const std::string expectedText{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        HoNewParticleEmitterTokenizer expected;
        expected.Tokenize(expectedText.c_str());
        auto loadPath = scriptPath.string();
        std::replace(loadPath.begin(), loadPath.end(), '/', '\\');
        Require(preload.LoadScript(loadPath.data()), "Cannot read CRLF particle fixture");
        char resourceName[] = "read-boundary";
        const auto* resource = preload.FindScript(resourceName);
        Require(resource && resource->emitterTokenizer.TokenVector.size() == expected.TokenVector.size(),
            "Particle loader tokenized bytes after the text-mode read boundary");
        for (std::size_t i = 0; i < expected.TokenVector.size(); ++i)
            Require(resource->emitterTokenizer.TokenVector[i].StrValue == expected.TokenVector[i].StrValue &&
                resource->emitterTokenizer.TokenVector[i].Type == expected.TokenVector[i].Type,
                "Particle loader changed the source token stream");

        // The complete payload must also survive beyond the former 6000-byte
        // file buffer. Repetition is whitespace, not invented particle syntax.
        const auto longPath = root / "large-script.part";
        { std::ofstream output(longPath, std::ios::binary); output << std::string(8192, ' ') << script; }
        auto longLoadPath = longPath.string();
        std::replace(longLoadPath.begin(), longLoadPath.end(), '/', '\\');
        Require(preload.LoadScript(longLoadPath.data()), "Cannot load a complete large particle script");
        char longName[] = "large-script";
        const auto* large = preload.FindScript(longName);
        Require(large && large->emitterTokenizer.TokenVector.size() == expected.TokenVector.size(),
            "Particle script was truncated at the old file buffer limit");
        Require(preload.LoadScript(longLoadPath.data()) && preload.FindScript(longName) == large,
            "Repeated load must preserve the cached script");
        Require(preload.FindScript("LARGE-SCRIPT") == large && preload.FindScript("Large-Script") == large &&
            !preload.FindScript("large-scrip") && !preload.FindScript(nullptr),
            "Particle script lookup is not exact and without case");

        auto fixtureText = expectedText;
        for (int i = 2; i < MAX_TOKEN_VECTORS; ++i)
        {
            auto cacheName = "capacity-" + std::to_string(i);
            Require(preload.AddScript(fixtureText.data(), cacheName.data()) != nullptr,
                "Could not fill particle script cache to its declared capacity");
        }
        const auto fullPath = root / "cache-full.part";
        { std::ofstream output(fullPath, std::ios::binary); output << script; }
        auto fullLoadPath = fullPath.string();
        std::replace(fullLoadPath.begin(), fullLoadPath.end(), '/', '\\');
        Require(!preload.LoadScript(fullLoadPath.data()), "Full script cache falsely reported a successful load");
        Require(preload.LoadScript(longLoadPath.data()) && preload.FindScript(longName) == large,
            "Cache exhaustion invalidated an already loaded script");
    }
    std::cout << "Particle texture capacity, reuse and failure recovery passed.\n";
    return 0;
}
