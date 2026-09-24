#include "core/AngleTables.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderSystem.h"
#include "presentation/environment/EnvironmentLighting.h"
#include "presentation/environment/StageLighting.h"
#include "platform/FileSystem.h"
#include "NativeTestWindow.h"
#include "RenderEvidence.h"
#include <smLib3d/Library.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#ifdef PRISTON_RENDER_D3D11
#include <wrl/client.h>
#endif
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// Fail-fast link hooks follow AssetRenderingTests. The benchmark never invokes
// gameplay, collision, conversion callbacks or an application message loop.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Unexpected gameplay collision"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("Unexpected legacy conversion"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Unexpected game window pump"); }
#endif
namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }

constexpr int width = 1920, height = 1009;
constexpr unsigned frameCount = 160;

void SetEnvironment(const char* key, const char* value)
{
#ifdef _WIN32
    Require(_putenv_s(key, value) == 0, "Cannot configure benchmark environment");
#else
    Require(setenv(key, value, 1) == 0, "Cannot configure benchmark environment");
#endif
}

unsigned Argument(const char* text, unsigned maximum)
{
    unsigned value = 0;
    const auto end = text + std::strlen(text);
    const auto parsed = std::from_chars(text, end, value);
    Require(parsed.ec == std::errc{} && parsed.ptr == end && value <= maximum, "Invalid benchmark argument");
    return value;
}

std::shared_ptr<const smLib3d::Model> Load(const std::filesystem::path& root, const std::filesystem::path& file,
    const std::filesystem::path& skeleton = {})
{
    smLib3d::LoadOptions options;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.preferCompiled = true;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    options.contentRoot = root;
    if(!skeleton.empty()) options.skeleton = root / skeleton;
    auto data = smLib3d::Load(root / file, options);
    return std::make_shared<const smLib3d::Model>(std::move(data.asset));
}
struct Instance
{
    std::shared_ptr<const smLib3d::Model> model;
    ActorFrameMesh mesh;
    ModernActorResources resource;
    smLib3d::Pose pose;
    smLib3d::Matrix root;
    float anchor[3]{};
    Instance(std::shared_ptr<const smLib3d::Model> source, const std::filesystem::path& directory)
        : model(std::move(source)), pose(model) { mesh.InitializeAsset(model, directory); }
    void Update(ModernRenderSystem& renderer, unsigned frame, unsigned phase, const POINT3D& light)
    {
        const auto clip = model->Data().animations.empty() ? smLib3d::NoIndex : 0;
        pose.Evaluate(clip, (frame * 14.0 + phase * 37.0) / 1000.0, root, true);
        Require(renderer.UpdateActorResources(resource, mesh, pose, light, 1, frame * 14), "Actor upload failed");
    }
};
struct Prop
{
    std::unique_ptr<Priston::World::StageObject> object;
    ActorFrameMesh mesh;
    ModernActorResources resource;
};

void Run(Priston::Platform::NativeWindowHandle window, const std::filesystem::path& assetRoot,
    unsigned count, bool withProps, bool night, bool localShadows)
{
    const POINT3D focus{-35 * 256, 203 * 256, -17533 * 256};
    const POINT3D camera{focus.x, focus.y + 450 * 256, focus.z + 850 * 256};
    const float anchor[]{focus.x / 256.f, focus.y / 256.f, focus.z / 256.f};
    auto environment = Priston::Presentation::ResolveEnvironmentLighting(night ? 0.f : 555.f, 0, 0, night ? 145 : 0);
    POINT3D light{int(std::lround(environment.toSun[0] * 256)),
        int(std::lround(environment.toSun[1] * 256)), int(std::lround(environment.toSun[2] * 256))};
    DirectionalShadowFrame sun{};
    sun.focus = focus;
    std::copy_n(environment.toSun, 3, sun.lightDirection);
    sun.strength = std::max({environment.sunlight[0], environment.sunlight[1], environment.sunlight[2]});
    sun.enabled = sun.strength > 0.001f;
    StageShaderConstants constants{};
    BuildWorldViewProjection(constants.worldViewProjection, camera, focus, width, height, .8f, 16.f, kSceneFarPlane);
    constants.alphaRef = 60.f / 255.f;
    constants.cameraPosition[0] = camera.x / 256.f;
    constants.cameraPosition[1] = camera.y / 256.f;
    constants.cameraPosition[2] = camera.z / 256.f;
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, width, height, false), "Renderer init failed");
    renderer.SetDiagnosticsEnabled(true);
    const auto stageDirectory = assetRoot / "field/ricarten";
    auto stage = Load(assetRoot, "field/ricarten/village-2.smd");
    StageMesh stageMesh;
    Require(stageMesh.BuildFromAsset(stage, stageDirectory), "Stage mesh failed");
    ModernStageResources stageResource;
    Require(renderer.UploadStageResources(stageResource, stageMesh), "Stage upload failed");
    Require(renderer.UpdateStageTextures(stageResource, 0, true), "Stage textures failed");
    FramePointLights lamps{}, objectLamps{};
    if(night) for(const auto& lamp : stage->Data().lights)
    {
        if((lamp.flags & smLib3d::LightDynamic) == 0) continue;
        const auto pos = lamp.position + stage->Data().origin;
        const float dx = camera.x / 256.f - float(pos.x), dy = camera.y / 256.f - float(pos.y), dz = camera.z / 256.f - float(pos.z);
        if(dx*dx + dy*dy + dz*dz >= 0x300000 || std::abs(dx) >= 0x2000 || std::abs(dz) >= 0x2000) continue;
        auto& pool = lamp.flags & smLib3d::LightObject ? objectLamps : lamps;
        if(pool.count == 64) continue;
        auto& output = pool.lights[pool.count++];
        output.positionRange[0] = float(pos.x); output.positionRange[1] = float(pos.y); output.positionRange[2] = float(pos.z);
        output.positionRange[3] = float(lamp.range * 256);
        const double rgb[]{lamp.color.x, lamp.color.y, lamp.color.z};
        for(unsigned c = 0; c < 3; ++c)
        {
            const int channel = int(std::lround(rgb[c] * 255));
            output.color[c] = float(lamp.flags & smLib3d::LightNight ? Priston::Presentation::NightLampChannel(channel, 145) : (channel * 145) >> 8);
        }
        output.castsShadow = true;
    }
    const auto worldLamps = lamps;
    std::copy_n(objectLamps.lights, objectLamps.count, lamps.lights + lamps.count);
    lamps.count += objectLamps.count;
    std::printf("light pools: world=%u object=%u\n", worldLamps.count, objectLamps.count);
    std::vector<std::unique_ptr<Prop>> props;
    if(withProps) for(unsigned i = 1; i <= 14; ++i)
    {
        char path[128]; std::snprintf(path, sizeof(path), "field/ricarten/v-ani%02u.smd", i);
        auto model = Load(assetRoot, path);
        auto prop = std::make_unique<Prop>();
        prop->object = std::make_unique<Priston::World::StageObject>(model, stageDirectory, 0);
        prop->mesh.InitializeAsset(model, stageDirectory);
        Require(renderer.UpdateActorResources(prop->resource, prop->mesh, prop->object->Evaluate(), light, 1, 0), "Prop upload failed");
        props.push_back(std::move(prop));
    }
    std::vector<std::unique_ptr<Instance>> actors;
    if(count)
    {
        const auto npc = Load(assetRoot, "char/npc/Ahin/Ahin.smd", "char/npc/Ahin/Ahin.smb");
        const auto monster = Load(assetRoot, "char/monster/Chimera/kimera_A.smd", "char/monster/Chimera/kimera_A.smb");
        for(unsigned i = 0; i < count; ++i)
        {
            auto actor = std::make_unique<Instance>(i % 2 ? monster : npc,
                assetRoot / (i % 2 ? "char/monster/Chimera" : "char/npc/Ahin"));
            actor->anchor[0] = anchor[0] + (int(i % 6) - 3) * 70;
            actor->anchor[1] = anchor[1];
            actor->anchor[2] = anchor[2] + (int(i / 6) - 2) * 70;
            for(unsigned c = 0; c < 3; ++c) actor->root(c, 3) = actor->anchor[c];
            actor->Update(renderer, 0, i, light);
            actors.push_back(std::move(actor));
        }
    }
    std::printf("Ricarten renderer-only: actors=%u (alternating Ahin/Chimera), props=%zu, night=%d, local=%d, lights=%u, vertices=%zu, faces=%zu, batches=%zu; fixed camera; no sky/HUD/game simulation\n",
        count, props.size(), night, localShadows, lamps.count, stageMesh.Vertices().size(), stageMesh.Indices().size()/3, stageMesh.Batches().size());
    const float background[]{.05f,.08f,.12f,1};
    for(unsigned frame = 0; frame < frameCount; ++frame)
    {
        Require(renderer.BeginFrame(width, height, background), "Frame begin failed");
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.SetEnvironmentLightingFrame(&environment);
        renderer.SetPointShadowFocus(localShadows ? &focus : nullptr);
        for(unsigned i = 0; i < actors.size(); ++i)
        {
            auto& actor = *actors[i]; actor.Update(renderer, frame, i, light);
            renderer.DrawMesh(actor.resource, constants, lamps, actor.anchor, frame * 14, true);
        }
        renderer.DrawMesh(stageResource, constants, worldLamps, frame * 14, true);
        for(auto& prop : props)
        {
            prop->object->Advance(frame * 14);
            Require(renderer.UpdateActorResources(prop->resource, prop->mesh, prop->object->Evaluate(), light, 1, frame * 14), "Prop frame upload failed");
            const auto p = prop->object->Anchor(); const float a[]{p.x / 256.f, p.y / 256.f, p.z / 256.f};
            renderer.DrawMesh(prop->resource, constants, lamps, a, frame * 14, true);
        }
        renderer.CompleteWorld();
        // Optional visual verification only. Readback is deliberately absent
        // from measured runs and uses the existing public GPU resource owner.
        if(frame == frameCount - 1 && std::getenv("PRISTON_TEST_RENDER_EVIDENCE"))
        {
#ifdef PRISTON_RENDER_D3D11
            using Microsoft::WRL::ComPtr;
            ComPtr<ID3D11Device> device; stageResource.Mesh().VertexBuffer()->GetDevice(&device);
            ComPtr<ID3D11DeviceContext> context; device->GetImmediateContext(&context);
            ComPtr<ID3D11RenderTargetView> view; context->OMGetRenderTargets(1, &view, nullptr);
            ComPtr<ID3D11Resource> source; view->GetResource(&source);
            ComPtr<ID3D11Texture2D> texture; Require(SUCCEEDED(source.As(&texture)), "No scene texture");
            D3D11_TEXTURE2D_DESC description{}; texture->GetDesc(&description);
            description.SampleDesc.Count = 1; description.SampleDesc.Quality = 0;
            description.BindFlags = 0; description.Usage = D3D11_USAGE_DEFAULT;
            ComPtr<ID3D11Texture2D> resolved;
            Require(SUCCEEDED(device->CreateTexture2D(&description, nullptr, &resolved)), "Resolve allocation failed");
            D3D11_TEXTURE2D_DESC sourceDescription{};
            texture->GetDesc(&sourceDescription);
            if(sourceDescription.SampleDesc.Count > 1)
                context->ResolveSubresource(resolved.Get(), 0, texture.Get(), 0, description.Format);
            else context->CopyResource(resolved.Get(), texture.Get());
            description.Usage = D3D11_USAGE_STAGING; description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Texture2D> staging;
            Require(SUCCEEDED(device->CreateTexture2D(&description, nullptr, &staging)), "Readback allocation failed");
            context->CopyResource(staging.Get(), resolved.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback failed");
            smLib3d::Image image; image.width = description.Width; image.height = description.Height;
            image.rgba.resize(image.width * image.height * 4);
            for(unsigned y = 0; y < image.height; ++y)
                std::copy_n(static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch,
                    image.width * 4, image.rgba.data() + y * image.width * 4);
            context->Unmap(staging.Get(), 0);
            if(description.Format == DXGI_FORMAT_B8G8R8A8_UNORM)
                for(std::size_t i = 0; i < image.rgba.size(); i += 4) std::swap(image.rgba[i], image.rgba[i + 2]);
#else
            // Resolve the current scene target before readback, including MSAA.
            // RenderEvidence owns the GL bottom-up -> top-down conversion.
            GLint priorRead = 0, priorDraw = 0, priorTexture = 0;
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &priorRead);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &priorDraw);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &priorTexture);
            GLuint target = 0, color = 0;
            glGenFramebuffers(1, &target);
            glGenTextures(1, &color);
            glBindTexture(GL_TEXTURE_2D, color);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
            const bool complete = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            smLib3d::Image image;
            image.width = width; image.height = height; image.rgba.resize(width * height * 4);
            if(complete)
            {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(priorDraw));
                glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, target);
                glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(priorRead));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(priorDraw));
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(priorTexture));
            glDeleteFramebuffers(1, &target);
            glDeleteTextures(1, &color);
            Require(complete && glGetError() == GL_NO_ERROR, "Scene readback failed");
#endif
            SaveRenderEvidence(image.rgba, width, height, "crowd-" + std::to_string(count) +
                (night ? "-night" : "-day") + (withProps ? "-props" : "-no-props") +
                (localShadows ? "-local" : "-no-local"));
        }
        Require(renderer.EndFrame(width, height), "Frame end failed");
        if(frame == frameCount - 1)
        {
            const auto& d = renderer.Diagnostics();
            Require(d.worldDraws > 0 && d.triangles > 0, "Crowd fixture submitted no visible geometry");
            std::printf("draws=%llu skinned=%llu triangles=%llu shadowDraws=%llu local=%u/%u/%u localDraws=%llu cpuLocal=%.3f sampleCount=%u GPUworld=%.3f\n",
                static_cast<unsigned long long>(d.worldDraws), static_cast<unsigned long long>(d.skinnedDraws),
                static_cast<unsigned long long>(d.triangles), static_cast<unsigned long long>(d.shadowDraws),
                d.pointShadowCandidates, d.pointShadowResidents, d.pointShadowUpdates,
                static_cast<unsigned long long>(d.pointShadowDraws), d.pointShadowCpuMs,
                d.sampleCount, d.gpu.sample.milliseconds[0]);
        }
    }
    for(auto& actor : actors) actor->resource.Shutdown();
    for(auto& prop : props) prop->resource.Shutdown();
    stageResource.Shutdown();
    renderer.Shutdown();
}
}
int main(int argc, char** argv)
{
    if(argc != 6 && argc != 7)
    {
        std::fprintf(stderr, "Usage: PristonCrowdRenderingBenchmark trace.csv actors[0..30] props[0|1] night[0|1] local[0|1] [client-assets-root]\n");
        return 1;
    }
    int result = 0;
    try
    {
        const auto count = Argument(argv[2], 30);
        const bool props = Argument(argv[3], 1) != 0, night = Argument(argv[4], 1) != 0,
            local = Argument(argv[5], 1) != 0;
        const auto trace = Priston::Platform::NormalizeAssetPath(argv[1]);
        Require(!std::filesystem::exists(trace), "Trace already exists; use a new output path");
        const auto root = Priston::Platform::NormalizeAssetPath(argc == 7 ? argv[6] : "bin/Client");
        Require(std::filesystem::is_directory(root), "Client asset root does not exist");
        const std::string scene = std::string("Ricarten fixed camera; props=") + (props ? "14" : "0") +
            "; night=" + (night ? "1" : "0") + "; local=" + (local ? "1" : "0") +
            "; no sky/HUD/simulation; per-instance resources";
        SetEnvironment("PRISTON_FRAME_METRICS", trace.c_str());
        SetEnvironment("PRISTON_METRICS_SCENE", scene.c_str());
        SetEnvironment("PRISTON_METRICS_ENTITY_COUNT", argv[2]);
        SetEnvironment("PRISTON_POINT_LIGHTING", "pixel");
        SetEnvironment("PRISTON_POINT_SHADOWS", "on");
        initSinCos();
#ifdef PRISTON_RENDER_D3D11
        HWND window = CreateWindowExW(0, L"STATIC", L"Ricarten crowd probe", WS_OVERLAPPEDWINDOW,
            0, 0, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        Require(window != nullptr, "Window failed");
#else
        SDL_SetMainReady();
        if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_Window* window = SDL_CreateWindow("Ricarten crowd probe", 0, 0, width, height,
            SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        const auto context = window ? SDL_GL_CreateContext(window) : nullptr;
        if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
#endif
        try { Run(NativeTestWindow(window), root, count, props, night, local); }
        catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
#ifdef PRISTON_RENDER_D3D11
        DestroyWindow(window);
#else
        SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
#endif
        std::ifstream capture(trace);
        const std::string contents{std::istreambuf_iterator<char>(capture), {}};
        Require(contents.find("\"captureComplete\",\"true\"") != std::string::npos,
            "Metrics capture did not complete; check output directory and writer errors");
        Require(contents.find("\ngpu,") != std::string::npos, "No GPU timing samples were recorded");
    }
    catch(const std::exception& error) { std::fprintf(stderr,"%s\n",error.what()); return 1; }
    return result;
}
