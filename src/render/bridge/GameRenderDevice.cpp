#include "game/world/Stage.h"
#include "render/bridge/GameRenderDevice.h"
#include "render/shared/ImageMapping.h"
#include "render/shared/PrimitiveGeometry.h"

#include "core/diagnostics/Log.h"
#include "assets/textures/ImageDecode.h"
#include "render/scene/RenderMath.h"
#include "render/scene/RenderSystem.h"
#include "render/ui/UiDrawList.h"
#include "render/settings/GraphicsSettings.h"
#include "render/scene/ProjectedGeometry.h"
#include "render/scene/MeshLod.h"
#include "render/resources/CaptureImage.h"
#include "app/config/GameConfig.h"
#include "platform/FileSystem.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef _WIN32
#include "platform/win32_compat/windows.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

namespace
{
void StoreArgb(float output[4], DWORD value);
int DrawModernStage(Priston::World::Stage* stage, const POINT3D& camera,
	const POINT3D& cameraAngle, bool drawObjects, const smEMATRIX* cameraMatrix = nullptr);
int DrawStageObject(Priston::World::StageObject* object, const POINT3D* camera,
    const POINT3D* cameraAngle, std::uint32_t renderTime);
}

int Priston::World::Stage::DrawStage(int x, int y, int z, int angX, int angY, int angZ,
	smEMATRIX* cameraMatrix)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
	return DrawModernStage(this, camera, angle, true, cameraMatrix);
}

int Priston::World::Stage::DrawStage2(int x, int y, int z, int angX, int angY, int angZ,
	smEMATRIX* cameraMatrix)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
	return DrawModernStage(this, camera, angle, false, cameraMatrix);
}

int Priston::World::Stage::DrawOpeningStage(int x, int y, int z, int angX, int angY,
    int angZ, int frameStep)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
    if(!DrawModernStage(this, camera, angle, false))
        return FALSE;

    for (auto &instance : Objects().Objects())
    {
        auto &object = *instance;
        const int maxFrame = object.DurationTicks();
        object.frameTicks = maxFrame > 0 ? std::min(frameStep, maxFrame - 1) : frameStep;
        DrawStageObject(&object, &camera, &angle, static_cast<DWORD>(GetCurrentTime()));
    }
    return TRUE;
}

namespace
{
constexpr DWORD kWhite = 0xffffffffu;

// Finishes frames (RenderDevice::Flip's EndFrame: the remaining world passes,
// post-processing, UI, submission and presentation) on its own thread while
// the game thread goes on with the next frame's simulation. The game thread
// hands over one frame at a time and waits for it (Await) before it touches
// the renderer again, so one thread at a time uses the renderer and nothing
// the game reads from drawing changes order.
class FrameThread
{
  public:
    ~FrameThread()
    {
        Stop();
    }

    void Start(std::function<bool()> frame)
    {
        Await();
        std::lock_guard<std::mutex> lock(mutex_);
        if(!thread_.joinable())
        {
            stop_ = false;
            thread_ = std::thread([this] { Run(); });
            id_.store(thread_.get_id(), std::memory_order_release);
        }
        task_ = std::move(frame);
        busy_.store(true, std::memory_order_release);
        changed_.notify_all();
    }

    // Returns once no frame is in flight; the frame thread itself never waits.
    void Await()
    {
        if(!busy_.load(std::memory_order_acquire) || std::this_thread::get_id() == id_.load(std::memory_order_acquire))
            return;
        std::unique_lock<std::mutex> lock(mutex_);
        changed_.wait(lock, [this] { return !busy_.load(std::memory_order_acquire); });
    }

    bool Busy() const
    {
        return busy_.load(std::memory_order_acquire);
    }

    // The last finished frame failed; a frame in flight has not reported yet.
    bool Failed() const
    {
        return failed_.load(std::memory_order_acquire);
    }

    void Stop()
    {
        Await();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        changed_.notify_all();
        if(thread_.joinable())
            thread_.join();
        thread_ = std::thread();
        id_.store(std::thread::id(), std::memory_order_release);
        failed_.store(false, std::memory_order_release);
    }

  private:
    void Run()
    {
        for(;;)
        {
            std::function<bool()> task;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                changed_.wait(lock, [this] { return stop_ || task_; });
                if(!task_)
                    return;
                task = std::move(task_);
                task_ = nullptr;
            }
            bool presented = false;
            try
            {
                presented = task();
            }
            catch(const std::exception &error)
            {
                Log::getInstance()->output(LOG_ERROR, "Frame thread: %s", error.what());
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                failed_.store(!presented, std::memory_order_release);
                busy_.store(false, std::memory_order_release);
            }
            changed_.notify_all();
        }
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    std::function<bool()> task_;
    std::thread thread_;
    std::atomic<std::thread::id> id_{};
    std::atomic<bool> busy_{false}, failed_{false};
    bool stop_ = false;
};

struct BridgeState
{
    Priston::Render::ModernRenderSystem* modern = nullptr;
    FrameThread* frameThread = nullptr;
    Priston::Render::UiDrawList* drawList = nullptr;
    RenderDevice* owner = nullptr;
    std::uint64_t generation = 0;
    struct StageObjectEntry
    {
        Priston::Render::ActorFrameMesh mesh;
        Priston::Render::ModernActorResources resources;
        int frame = std::numeric_limits<int>::min();
        float scale = 0;
        POINT3D lightDirection{};
        std::shared_ptr<Priston::Render::MeshLodJob> lodJob;
        Priston::Render::BatchLodState lodState;
        std::chrono::steady_clock::time_point lodClock{};
        ~StageObjectEntry() { if(lodJob) lodJob->Cancel(); }
    };
    std::unordered_map<Priston::World::StageObject*, std::unique_ptr<StageObjectEntry>> stageObjects;
    struct StageEntry
    {
        Priston::Render::StageMesh mesh;
        Priston::Render::ModernStageResources resources;
        const smLib3d::Model* model = nullptr;
		DWORD hiddenMaterialMask = sMATS_SCRIPT_NOTVIEW;
        // Most triangles use metallic/roughness materials (an HD remaster).
        bool physicallyBased = false;
        // Levels are simplified off the render thread; the stage draws its base
        // ranges until the job's result is published.
        Priston::Render::BatchLodState lodState;
        std::shared_ptr<Priston::Render::MeshLodJob> lodJob;
        std::chrono::steady_clock::time_point lodClock{};
        ~StageEntry() { CancelLods(); }
        void CancelLods()
        {
            if(lodJob)
                lodJob->Cancel();
            lodJob.reset();
            lodState.Reset();
            lodClock = {};
        }
    };
    std::unordered_map<Priston::World::Stage*, std::unique_ptr<StageEntry>> stages;
    // DevCalibrationSpheres: an 18% grey and a chrome sphere beside the view focus.
    struct CalibrationEntry
    {
        std::shared_ptr<const smLib3d::Model> model;
        Priston::Render::ActorFrameMesh mesh;
        Priston::Render::ModernActorResources resources;
    };
    std::unique_ptr<CalibrationEntry> calibration;
    POINT3D viewFocus{};
    bool viewFocusValid = false;
    Priston::Render::ActorFrameMesh dynamicMesh;
    Priston::Render::ModernActorResources dynamicResources;
    struct ModelEntry
    {
        Priston::Render::ActorFrameMesh mesh;
        Priston::Render::ModernActorResources resources;
        std::filesystem::path directory;
        std::optional<std::vector<smLib3d::Index>> selection;
        DWORD lastFrame = 0;
        std::shared_ptr<Priston::Render::MeshLodJob> lodJob;
        // Every instance drawing this entry, identified by its pose object.
        struct Instance
        {
            Priston::Render::BatchLodState lodState;
            std::chrono::steady_clock::time_point lodClock{};
            DWORD lastFrame = 0;
            Priston::Render::ActorInstancePalette palette;
        };
        std::unordered_map<const smLib3d::Pose*, Instance> instances;
        ~ModelEntry() { if(lodJob) lodJob->Cancel(); }
    };
    std::unordered_multimap<const smLib3d::Model*, std::unique_ptr<ModelEntry>> models;
	struct FrameLightCache
	{
		std::uint64_t revision = std::numeric_limits<std::uint64_t>::max();
		Priston::Render::FramePointLights lights{};
	};
	FrameLightCache frameLightCache[2];
	struct ProjectionCache
	{
		bool valid = false;
		int mode = 0;
		POINT3D camera{};
		POINT3D cameraAngle{};
		smMATRIX cameraMatrix{};
		int width = 0;
		int height = 0;
		int centerX = 0;
		int centerY = 0;
		bool projectZoom = false;
		float worldViewProjection[16] = {};
	};
	ProjectionCache projectionCache;
};

BridgeState bridge;
thread_local DWORD legacyTextColor = 0x00ffffffu;

// Waits for the frame in flight (FrameThread) before bridge state shared with
// the renderer is touched.
void AwaitFrame()
{
    if(bridge.frameThread)
        bridge.frameThread->Await();
}

Priston::Render::ModernRenderSystem* Renderer()
{
    AwaitFrame();
    return bridge.modern;
}
std::atomic<std::uint64_t> nextSurfaceId{1};

bool PreloadSharedTexture(const Priston::Render::TextureReference* texture)
{
    return renderDevice.PreloadTexture(texture);
}

std::size_t SharedResidentTextureBytes()
{
    return renderDevice.ResidentTextureBytes();
}

void ReloadSharedTextures()
{
    renderDevice.ReloadTextures();
}

std::uint32_t ArgbToRgba(DWORD argb)
{
    return (argb & 0xff00ff00u) | ((argb >> 16u) & 0xffu) | ((argb & 0xffu) << 16u);
}

std::uint32_t ColorRefToRgba(DWORD color)
{
    return 0xff000000u | ((color & 0x00ff0000u)) |
           (color & 0x0000ff00u) | (color & 0x000000ffu);
}

bool ValidRectangle(const RECT& rectangle)
{
    return rectangle.right > rectangle.left && rectangle.bottom > rectangle.top;
}

RECT FullRectangle(int width, int height)
{
    RECT rectangle{};
    rectangle.right = width;
    rectangle.bottom = height;
    return rectangle;
}

RECT IntersectRectangle(const RECT& rectangle, int width, int height)
{
    RECT clipped = rectangle;
    clipped.left = std::max<LONG>(0, clipped.left);
    clipped.top = std::max<LONG>(0, clipped.top);
    clipped.right = std::min<LONG>(width, clipped.right);
    clipped.bottom = std::min<LONG>(height, clipped.bottom);
    return clipped;
}

bool EnsureFrame()
{
    if(!bridge.owner || !bridge.owner->IsDevice()) return false;
    bridge.owner->BeginScene();
    return bridge.owner->IsDevice() != FALSE;
}

void ReleaseStageObjectResources(Priston::World::StageObject* object)
{
    AwaitFrame();
    const auto found = bridge.stageObjects.find(object);
    if(found == bridge.stageObjects.end())
        return;
    Renderer()->ReleaseTextureOwner(found->second.get());
    found->second->resources.Shutdown();
    bridge.stageObjects.erase(found);
}

void ClearStageObjectResources()
{
    AwaitFrame();
    for(auto& resource : bridge.stageObjects)
    {
        Renderer()->ReleaseTextureOwner(resource.second.get());
        resource.second->resources.Shutdown();
    }
    bridge.stageObjects.clear();
}

void ReleaseStageResources(Priston::World::Stage* stage)
{
    AwaitFrame();
    const auto found = bridge.stages.find(stage);
    if(found == bridge.stages.end())
        return;
    Renderer()->ReleaseTextureOwner(found->second.get());
    found->second->resources.Shutdown();
    bridge.stages.erase(found);
}

void ClearWorldResources()
{
    AwaitFrame();
    if(bridge.calibration)
        bridge.calibration->resources.Shutdown();
    bridge.calibration.reset();
    bridge.dynamicResources.Shutdown();
    bridge.dynamicMesh.Clear();
    for(auto& resource : bridge.models)
        resource.second->resources.Shutdown();
    bridge.models.clear();
    for(auto& resource : bridge.stages)
    {
        Renderer()->ReleaseTextureOwner(resource.second.get());
        resource.second->resources.Shutdown();
    }
    bridge.stages.clear();
}

// The world camera's vertical field of view (radians).
constexpr float kSceneFieldOfView = 3.14159265358979323846f / 4.4f;

Priston::Render::StageShaderConstants BuildSceneConstants(
	const POINT3D& camera, const POINT3D& cameraAngle,
	const smEMATRIX* cameraMatrix = nullptr)
{
	// The former 4000-unit projection clipped large backdrop meshes and wide
	// views. World visibility remains controlled by the scene's own culling.
	constexpr float farPlane = Priston::Render::kSceneFarPlane;
    const POINT3D forward = RotateLocation(0, 0, fONE, cameraAngle.x, cameraAngle.y, cameraAngle.z);
    const POINT3D target = {
        camera.x + forward.x,
        camera.y + forward.y,
        camera.z + forward.z
    };

    Priston::Render::StageShaderConstants constants{};
    constants.cameraPosition[0] = static_cast<float>(camera.x) / fONE;
    constants.cameraPosition[1] = static_cast<float>(camera.y) / fONE;
    constants.cameraPosition[2] = static_cast<float>(camera.z) / fONE;
    constexpr float kPi = 3.14159265358979323846f;
	const int width = bridge.owner->GetScreenWidth();
	const int height = bridge.owner->GetScreenHeight();
	const int projectionMode = cameraMatrix ? 2 : (Priston::Render::projectedGeometry.CameraPosiMask ? 1 : 0);
	smMATRIX projectionCamera{};
	if(cameraMatrix)
	{
		static_assert(sizeof(projectionCamera) == sizeof(*cameraMatrix), "Legacy camera matrix layouts differ");
		std::memcpy(&projectionCamera, cameraMatrix, sizeof(projectionCamera));
	}
	else if(projectionMode == 1)
	{
		projectionCamera = Priston::Render::projectedGeometry.mCamera;
	}

	BridgeState::ProjectionCache &projection = bridge.projectionCache;
	const bool sameCamera = projection.camera.x == camera.x &&
		projection.camera.y == camera.y && projection.camera.z == camera.z;
	const bool sameAngle = projection.cameraAngle.x == cameraAngle.x &&
		projection.cameraAngle.y == cameraAngle.y && projection.cameraAngle.z == cameraAngle.z;
	const bool sameMatrix = projectionMode == 0 ||
		std::memcmp(&projection.cameraMatrix, &projectionCamera, sizeof(projectionCamera)) == 0;
	const bool reuseProjection = projection.valid && projection.mode == projectionMode &&
		sameCamera && (projectionMode != 0 || sameAngle) && sameMatrix &&
		projection.width == width && projection.height == height &&
		projection.centerX == MidX && projection.centerY == MidY &&
		projection.projectZoom == (g_IsDxProjectZoomIn != FALSE);
	if(reuseProjection)
	{
		std::memcpy(constants.worldViewProjection, projection.worldViewProjection,
			sizeof(constants.worldViewProjection));
	}
	else if(cameraMatrix)
	{
		Priston::Render::BuildWorldViewProjectionFromLegacyCamera(
			constants.worldViewProjection, camera,
			projectionCamera, static_cast<float>(wfONE), width, height,
			kSceneFieldOfView, 20.0f, farPlane);
	}
	else if(projectionMode == 1)
	{
		Priston::Render::BuildWorldViewProjectionFromLegacyCamera(
			constants.worldViewProjection, camera, projectionCamera,
			static_cast<float>(1 << (FLOATNS + 3)), width, height,
			kSceneFieldOfView, 20.0f, farPlane);
	}
	else
	{
		Priston::Render::BuildWorldViewProjection(constants.worldViewProjection,
			camera, target, width, height,
			kSceneFieldOfView, 20.0f, farPlane);
	}

	// Portrait and inspection passes move the legacy projection centre through
	// MidX/MidY. Keep modern actor meshes on that same contract. With row-vector
	// matrices, adding centreOffset * clipW to clip X/Y is a post-projection
	// translation and does not change depth or perspective.
	if(!reuseProjection && !g_IsDxProjectZoomIn)
	{
		if(width > 0 && height > 0 && (MidX != width / 2 || MidY != height / 2))
		{
			const float offsetX = (2.0f * static_cast<float>(MidX) /
				static_cast<float>(width)) - 1.0f;
			const float offsetY = 1.0f - (2.0f * static_cast<float>(MidY) /
				static_cast<float>(height));
			for(int row = 0; row < 4; ++row)
			{
				const float clipW = constants.worldViewProjection[row * 4 + 3];
				constants.worldViewProjection[row * 4 + 0] += offsetX * clipW;
				constants.worldViewProjection[row * 4 + 1] += offsetY * clipW;
			}
		}
	}
	if(!reuseProjection)
	{
		projection.valid = true;
		projection.mode = projectionMode;
		projection.camera = camera;
		projection.cameraAngle = cameraAngle;
		projection.cameraMatrix = projectionCamera;
		projection.width = width;
		projection.height = height;
		projection.centerX = MidX;
		projection.centerY = MidY;
		projection.projectZoom = g_IsDxProjectZoomIn != FALSE;
		std::memcpy(projection.worldViewProjection, constants.worldViewProjection,
			sizeof(projection.worldViewProjection));
	}
    // GeomVertex2D adds these signed byte-domain values before SetRendColor
    // splits 0..255 into diffuse and 256..511 into specular. Do not normalize or
    // clamp here; doing so discards bright authored stage vertices.
    constexpr float kByteScale = 1.0f / 255.0f;
	constants.colorAdjustment[0] = static_cast<float>(Priston::Render::projectedGeometry.Color_R);
	constants.colorAdjustment[1] = static_cast<float>(Priston::Render::projectedGeometry.Color_G);
	constants.colorAdjustment[2] = static_cast<float>(Priston::Render::projectedGeometry.Color_B);
	constants.colorAdjustment[3] = static_cast<float>(Priston::Render::projectedGeometry.Color_A);

	const DWORD fogPacked = bridge.owner->FogColor(Priston::Render::projectedGeometry.m_dwFogColor);
	constants.fogColor[0] = static_cast<float>((fogPacked >> 16u) & 0xffu) * kByteScale;
	constants.fogColor[1] = static_cast<float>((fogPacked >> 8u) & 0xffu) * kByteScale;
	constants.fogColor[2] = static_cast<float>(fogPacked & 0xffu) * kByteScale;
	constants.fogColor[3] = static_cast<float>((fogPacked >> 24u) & 0xffu) * kByteScale;
	const bool fogEnabled = bridge.owner->FogEnabled();
	const float fogStart = bridge.owner->FogStart(Priston::Render::projectedGeometry.m_fFogStNum);
	const float fogEnd = bridge.owner->FogEnd(Priston::Render::projectedGeometry.m_fFogEndNum);
	constants.fogParameters[0] = fogEnabled ? 1.0f : 0.0f;
	constants.fogParameters[1] = fogStart;
	constants.fogParameters[2] = fogEnd > fogStart ? 1.0f / (fogEnd - fogStart) : 0.0f;
	constants.fogParameters[3] = 0.0f;
	constants.colorClipParameters[0] = 1.0f;
	constants.colorClipParameters[1] = static_cast<float>(ccDistZMin);
	constants.colorClipParameters[2] = static_cast<float>(1 << (13 - ShiftMAPCELL_MULT)) / 256.0f;
	constants.colorClipParameters[3] = 0.0f;
	constants.colorClipTarget[0] = static_cast<float>(ccBackColor.r >> 8) * kByteScale;
	constants.colorClipTarget[1] = static_cast<float>(ccBackColor.g >> 8) * kByteScale;
	constants.colorClipTarget[2] = static_cast<float>(ccBackColor.b >> 8) * kByteScale;
	constants.colorClipTarget[3] = 0.0f;
	constants.alphaRef = static_cast<float>(std::min<DWORD>(Priston::Render::projectedGeometry.AlphaTestDepth, 255u)) * kByteScale;
    return constants;
}

const Priston::Render::FramePointLights& CaptureFramePointLights(bool includeObjectLights)
{
	BridgeState::FrameLightCache &cache = bridge.frameLightCache[includeObjectLights ? 1 : 0];
	const std::uint64_t revision = Priston::Render::projectedGeometry.LightStateRevision();
	if(cache.revision == revision)
		return cache.lights;

	cache.lights = {};
	Priston::Render::FramePointLights &result = cache.lights;
	const auto append = [&result](const smRENDLIGHT *lights, int count)
	{
		if(!lights || count <= 0)
			return;
		const int safeCount = std::min(count, REND_LIGHT_MAX);
		for(int index = 0;
			index < safeCount && result.count < Priston::Render::kMaxFramePointLights;
			++index)
		{
			const smRENDLIGHT &source = lights[index];
			if(source.Range <= 0 ||
				(source.r == 0 && source.g == 0 && source.b == 0))
				continue;
			Priston::Render::RenderPointLight &target = result.lights[result.count++];
			target.positionRange[0] = static_cast<float>(source.x) / static_cast<float>(fONE);
			target.positionRange[1] = static_cast<float>(source.y) / static_cast<float>(fONE);
			target.positionRange[2] = static_cast<float>(source.z) / static_cast<float>(fONE);
			target.positionRange[3] = static_cast<float>(source.Range) / static_cast<float>(fONE);
			target.color[0] = static_cast<float>(source.r);
			target.color[1] = static_cast<float>(source.g);
			target.color[2] = static_cast<float>(source.b);
			target.color[3] = static_cast<float>(source.a);
			target.castsShadow = (source.type & smLIGHT_TYPE_DYNAMIC) != 0;
			target.photometric = (source.type & smLIGHT_TYPE_PHOTOMETRIC) != 0;
			target.sourceRadius = static_cast<float>(source.sourceRadius) / static_cast<float>(fONE);
		}
	};

	append(Priston::Render::projectedGeometry.smRendLight, Priston::Render::projectedGeometry.nRendLight);
	if(includeObjectLights)
		append(Priston::Render::projectedGeometry.smRendObjLight, Priston::Render::projectedGeometry.nRendObjLight);
	cache.revision = revision;
	// One light state revision names both lists: the one with object lights takes the odd value.
	result.revision = revision * 2 + (includeObjectLights ? 1u : 0u);
	return cache.lights;
}

void SubmitActorResource(Priston::Render::ModernActorResources& resource,
    const POINT3D& camera, const POINT3D& cameraAngle, const POINT3D& position,
    bool backdrop, DWORD renderTime, std::optional<Priston::Render::BlendMode> blend = {},
    const Priston::Render::LodView* lod = nullptr, const void* instance = nullptr)
{
    auto constants = BuildSceneConstants(camera, cameraAngle);
    // The same models also disable distance-colour clipping in the legacy path.
    if(backdrop)
        constants.colorClipParameters[0] = 0.0f;
    if(backdrop && bridge.owner->SkyBackdrop() != SkyBackdropMode::Painted)
        constants.atmosphere[0] = bridge.owner->SkyBackdrop() == SkyBackdropMode::Atmosphere ? 1.0f : 2.0f;
    const auto &frameLights = CaptureFramePointLights(Priston::Render::projectedGeometry.bApplyRendObjLight != FALSE);
    const float worldAnchor[3] = {
        static_cast<float>(position.x) / static_cast<float>(fONE),
        static_cast<float>(position.y) / static_cast<float>(fONE),
        static_cast<float>(position.z) / static_cast<float>(fONE)
    };
    const bool depthWriteEnabled = bridge.owner->DepthWriteEnabled();
    if(Priston::Render::projectedGeometry.isRenderOutLine > 0 && Priston::Render::projectedGeometry.fOutLineRatio > 0)
    {
        constants.actorOutlineOffset[0] = 2.0f * Priston::Render::projectedGeometry.fOutLineX * Priston::Render::projectedGeometry.fOutLineRatio /
            bridge.owner->GetScreenWidth();
        constants.actorOutlineOffset[1] = -2.0f * Priston::Render::projectedGeometry.fOutLineY * Priston::Render::projectedGeometry.fOutLineRatio /
            bridge.owner->GetScreenHeight();
        constants.actorOutlineOffset[2] = 0.5f; // Post-projection depth adds rhw/2.
        constants.actorOutlineOffset[3] = 1.0f;
        StoreArgb(constants.actorOutlineColor, Priston::Render::projectedGeometry.OutLineColor);
    }
    Priston::Render::ActorMaterialOverlay overlay;
    unsigned int overlayForm = 0;
    overlay.texture = GetItemOverlayTexture(&overlayForm);
    if(overlay.texture)
    {
        Priston::Render::MeshBatch overlayBatch{};
        overlayBatch.descriptor.textureFormState[1] = overlayForm;
        Priston::Render::BatchTextureOffset(overlayBatch, 1, renderTime,
            &overlay.uvOffset[0], &overlay.uvOffset[1]);
    }
    Renderer()->DrawMesh(resource, constants, frameLights, worldAnchor,
        renderTime, depthWriteEnabled, backdrop, overlay, blend, lod, instance);
}

void StartStageLods(BridgeState::StageEntry &entry)
{
    entry.lodJob = Priston::Render::SubmitMeshLods(entry.mesh.LodInput());
}

void PublishStageLods(BridgeState::StageEntry &entry)
{
    if(!entry.lodJob || !entry.lodJob->Ready())
        return;
    const auto levels = entry.lodJob->Take();
    entry.lodJob.reset();
    if(levels.batches.empty())
        return;
    if(!entry.mesh.ApplyLods(levels) || !Renderer()->UpdateStageIndices(entry.resources, entry.mesh))
        Log::getInstance()->output(LOG_ERROR, "Stage LOD levels could not be published");
}

// Actor levels are published before the next resource update, which uploads the
// new topology revision; the model keeps drawing its base ranges until then.
bool PublishActorLods(Priston::Render::ActorFrameMesh &mesh, std::shared_ptr<Priston::Render::MeshLodJob> &job)
{
    if(!job || !job->Ready())
        return false;
    const auto levels = job->Take();
    job.reset();
    if(levels.batches.empty())
        return false;
    if(!mesh.ApplyLods(levels))
    {
        Log::getInstance()->output(LOG_ERROR, "Actor LOD levels could not be published");
        return false;
    }
    return true;
}

Priston::Render::LodView AdvanceLodView(Priston::Render::BatchLodState &state,
    std::chrono::steady_clock::time_point &clock)
{
    const auto now = std::chrono::steady_clock::now();
    const float elapsed = clock == std::chrono::steady_clock::time_point{} ? 0.0f :
        std::chrono::duration<float>(now - clock).count();
    clock = now;
    return {&state, elapsed, bridge.owner->GetScreenWidth(), bridge.owner->GetScreenHeight()};
}

BridgeState::StageEntry *PrepareStageResources(Priston::World::Stage *stage)
{
    if (!stage || !stage->Model() || !bridge.modern || !bridge.owner) return nullptr;
    try
    {
        auto found = bridge.stages.find(stage);
        if(found == bridge.stages.end())
            found = bridge.stages.emplace(stage, std::make_unique<BridgeState::StageEntry>()).first;
        BridgeState::StageEntry& entry = *found->second;
        if(entry.model != stage->Model().get() || entry.hiddenMaterialMask != Priston::Render::projectedGeometry.dwMatDispMask)
        {
            entry.CancelLods();
            entry.resources.Shutdown();
            entry.mesh.Clear();
            if(!entry.mesh.BuildFromAsset(stage->Model(), stage->Directory(), Priston::Render::projectedGeometry.dwMatDispMask) ||
               !Renderer()->UploadStageResources(entry.resources, entry.mesh))
                return nullptr;
            entry.model = stage->Model().get();
            entry.hiddenMaterialMask = Priston::Render::projectedGeometry.dwMatDispMask;
            std::uint64_t physicalTriangles = 0, triangles = 0;
            for(const auto &batch : entry.mesh.Batches())
            {
                triangles += batch.indexCount / 3;
                if(batch.descriptor.shadingModel == Priston::Render::ShadingModel::MetallicRoughness)
                    physicalTriangles += batch.indexCount / 3;
            }
            entry.physicallyBased = physicalTriangles * 2 > triangles;
            StartStageLods(entry);
        }
        PublishStageLods(entry);
        return &entry;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Stage resource preparation failed: %s", error.what());
        return nullptr;
    }
}

// Two spheres 24 units across, 60 units apart: an 18% grey diffuse dielectric
// and a smooth chrome metal.
smLib3d::Asset CalibrationSpheresAsset()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(2);
    for(unsigned index = 0; index < 2; ++index)
    {
        auto &material = asset.materials[index];
        material.model = smLib3d::MaterialModel::MetallicRoughness;
        material.alphaMode = smLib3d::AlphaMode::Opaque;
        material.doubleSided = true;
        const double albedo = index == 0 ? 0.18 : 1.0;
        material.baseColor = {albedo, albedo, albedo, 1};
        material.metallic = index == 0 ? 0.0 : 1.0;
        material.roughness = index == 0 ? 1.0 : 0.05;
    }
    constexpr int rings = 24, segments = 48;
    constexpr double radius = 12.0, pi = 3.14159265358979323846;
    for(unsigned index = 0; index < 2; ++index)
    {
        auto &mesh = asset.meshes.emplace_back();
        mesh.node = 0;
        mesh.uvSets.resize(1);
        const double centre = index == 0 ? -30.0 : 30.0;
        for(int ring = 0; ring <= rings; ++ring)
            for(int segment = 0; segment <= segments; ++segment)
            {
                const double theta = pi * ring / rings, phi = 2.0 * pi * segment / segments;
                const smLib3d::Vec3 direction{std::sin(theta) * std::cos(phi), std::cos(theta),
                    std::sin(theta) * std::sin(phi)};
                mesh.positions.push_back({centre + direction.x * radius, direction.y * radius, direction.z * radius});
                mesh.normals.push_back(direction);
                mesh.tangents.push_back({-std::sin(phi), 0, std::cos(phi), 1});
                mesh.uvSets[0].push_back({double(segment) / segments, double(ring) / rings});
            }
        for(int ring = 0; ring < rings; ++ring)
            for(int segment = 0; segment < segments; ++segment)
            {
                const auto first = static_cast<smLib3d::Index>(ring * (segments + 1) + segment);
                const auto below = first + segments + 1;
                mesh.indices.insert(mesh.indices.end(), {first, first + 1, below, first + 1, below + 1, below});
            }
        mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), index}};
    }
    return asset;
}

void DrawCalibrationSpheres(const POINT3D &camera, const POINT3D &cameraAngle, DWORD renderTime)
{
    if(!Priston::Render::CurrentDeveloperSettings().calibrationSpheres || !bridge.viewFocusValid)
        return;
    try
    {
        if(!bridge.calibration)
        {
            auto entry = std::make_unique<BridgeState::CalibrationEntry>();
            entry->model = std::make_shared<const smLib3d::Model>(CalibrationSpheresAsset());
            entry->mesh.InitializeAsset(entry->model, {});
            if(!Renderer()->UpdateDynamicResources(entry->resources, entry->mesh, renderTime))
                return;
            bridge.calibration = std::move(entry);
        }
        const auto constants = BuildSceneConstants(camera, cameraAngle);
        const float anchor[3] = {static_cast<float>(bridge.viewFocus.x) / fONE,
            static_cast<float>(bridge.viewFocus.y) / fONE + 45.0f, static_cast<float>(bridge.viewFocus.z) / fONE};
        Renderer()->DrawMesh(bridge.calibration->resources, constants, CaptureFramePointLights(true), anchor,
            renderTime, true);
    }
    catch(const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Calibration spheres failed: %s", error.what());
        bridge.calibration.reset();
    }
}

int DrawModernStage(Priston::World::Stage* stage, const POINT3D& camera,
	const POINT3D& cameraAngle, bool drawObjects, const smEMATRIX* cameraMatrix)
{
    if(!stage || !stage->Model() ||
       !bridge.modern || !bridge.owner)
        return FALSE;

    constexpr int kStageRectLimit = 30 * 64 * fONE;
    if(camera.z < stage->MapRectangle().top - kStageRectLimit ||
       camera.z > stage->MapRectangle().bottom + kStageRectLimit ||
       camera.x < stage->MapRectangle().left - kStageRectLimit ||
       camera.x > stage->MapRectangle().right + kStageRectLimit)
        return FALSE;

    if(!EnsureFrame()) return FALSE;
    auto *prepared = PrepareStageResources(stage);
    if (!prepared) return FALSE;
    auto &entry = *prepared;

    const DWORD renderTime = static_cast<DWORD>(GetCurrentTime());
    if(!Renderer()->UpdateStageTextures(entry.resources, renderTime))
        return FALSE;
    const auto constants = BuildSceneConstants(camera, cameraAngle, cameraMatrix);
    // Object lights illuminate models; their contribution is already baked
    // into static stage colors and must not be added or subtracted here.
    const auto &frameLights = CaptureFramePointLights(false);
    const bool depthWriteEnabled = bridge.owner->DepthWriteEnabled();
    const auto lod = AdvanceLodView(entry.lodState, entry.lodClock);
    Renderer()->DrawMesh(entry.resources, constants, frameLights,
        renderTime, depthWriteEnabled, &lod);
    Renderer()->RequestWorldViewEffects();
    if(entry.physicallyBased)
        Renderer()->SetHdrComposition(Priston::Render::PhysicallyBasedHdrComposition());
    DrawCalibrationSpheres(camera, cameraAngle, renderTime);

    if(drawObjects)
    {
        stage->Objects().Draw(camera.x, camera.y, camera.z,
            cameraAngle.x, cameraAngle.y, cameraAngle.z);
    }
    return TRUE;
}

BridgeState::StageObjectEntry* PrepareStageObjectResources(
    Priston::World::StageObject* object, DWORD renderTime)
{
    if (!object || !bridge.modern || !bridge.owner) return nullptr;
    try
    {
        auto found = bridge.stageObjects.find(object);
        if (found == bridge.stageObjects.end())
        {
            auto entry = std::make_unique<BridgeState::StageObjectEntry>();
            found = bridge.stageObjects.emplace(object, std::move(entry)).first;
        }
        auto &entry = *found->second;
        if (!entry.mesh.AssetSource())
        {
            entry.mesh.InitializeAsset(object->Model(), object->Directory());
            entry.lodJob = Priston::Render::SubmitMeshLods(entry.mesh.LodInput());
        }
        if (PublishActorLods(entry.mesh, entry.lodJob))
            entry.frame = std::numeric_limits<int>::min();
        const float scale = Priston::Render::projectedGeometry.ObjectVertexScale ?
            static_cast<float>(Priston::Render::projectedGeometry.ObjectVertexScale) / fONE : 1.0f;
        POINT3D lightDirection{};
        smGetRendLightVect(&lightDirection);
        const bool changed = entry.frame != object->frameTicks || entry.scale != scale ||
            entry.lightDirection.x != lightDirection.x || entry.lightDirection.y != lightDirection.y ||
            entry.lightDirection.z != lightDirection.z;
        const bool ready = changed ? Renderer()->UpdateActorResources(entry.resources, entry.mesh,
            object->Evaluate(scale), lightDirection, scale, renderTime) :
            Renderer()->UpdateActorTextures(entry.resources, renderTime);
        if (!ready)
            return nullptr;
        entry.frame = object->frameTicks;
        entry.scale = scale;
        entry.lightDirection = lightDirection;
        return &entry;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Stage prop draw failed: %s", error.what());
        return nullptr;
    }
}

int DrawStageObject(Priston::World::StageObject* object, const POINT3D* camera,
    const POINT3D* cameraAngle, std::uint32_t renderTime)
{
    if(!object || !camera || !cameraAngle ||
       !bridge.modern || !bridge.owner)
    {
        return FALSE;
    }

	if(!EnsureFrame()) return FALSE;
	BridgeState::StageObjectEntry *entry = PrepareStageObjectResources(object, renderTime);
	if(!entry)
		return FALSE;

    auto constants = BuildSceneConstants(*camera, *cameraAngle);
    const auto &frameLights = CaptureFramePointLights(true);
    const float worldAnchor[3] = {
        static_cast<float>(object->Anchor().x) / static_cast<float>(fONE),
        static_cast<float>(object->Anchor().y) / static_cast<float>(fONE),
        static_cast<float>(object->Anchor().z) / static_cast<float>(fONE)
    };
    const bool depthWriteEnabled = bridge.owner->DepthWriteEnabled();
    const auto lod = AdvanceLodView(entry->lodState, entry->lodClock);
	Renderer()->DrawMesh(entry->resources, constants, frameLights, worldAnchor,
        renderTime, depthWriteEnabled, false, {}, {}, &lod, object);
    return TRUE;
}
}

struct UiImage::Impl
{
    int width;
    int height;
    std::string sourcePath;
    std::vector<unsigned char> rgba;
    bool locked = false;
    bool colorKeyEnabled = false;
    DWORD colorKeyLow = 0;
    DWORD colorKeyHigh = 0;
    std::uint64_t revision = 1;
    std::uint64_t uploadedRevision[2] = {};
    std::uint64_t textureGeneration = 0;
    int textureId[2] = {-1, -1};
    std::string textureKey;
#ifdef _WIN32
    HDC memoryDc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    unsigned char* dibPixels = nullptr;
    std::vector<unsigned char> gdiUploadPixels;
    std::vector<int> gdiTextures;
    std::size_t nextGdiTexture = 0;
    DWORD gdiFrame = 0;
    std::uint64_t gdiGeneration = 0;
    RECT gdiDirty{};
    bool gdiTransient = false;
    bool gdiBoundsEnabled = false;
#endif
};

UiImage::UiImage(int width, int height, const char* sourcePath) :
    impl_(new Impl)
{
    impl_->width = std::max(width, 0);
    impl_->height = std::max(height, 0);
    impl_->sourcePath = sourcePath ? Priston::Platform::NormalizeAssetPath(sourcePath) : "";
    impl_->textureKey = "surface:" + std::to_string(nextSurfaceId.fetch_add(1, std::memory_order_relaxed));

    if(!impl_->sourcePath.empty())
    {
        Priston::Render::DecodedImage image;
        if(Priston::Render::DecodeImageFile(impl_->sourcePath.c_str(), &image,
            Priston::Render::BmpAlphaMode::UiCoverage))
        {
            impl_->width = image.width;
            impl_->height = image.height;
            impl_->rgba = std::move(image.rgba);
            // Embedded coverage owns the silhouette, including opaque black
            // details. SetColorKey can still explicitly override this default.
            impl_->colorKeyEnabled = !image.hasAlpha;
        }
        else
        {
            impl_->width = 0;
            impl_->height = 0;
        }
    }
    else if(impl_->width > 0 && impl_->height > 0)
    {
        const std::uint64_t pixels = static_cast<std::uint64_t>(impl_->width) * impl_->height;
        if(pixels <= std::numeric_limits<std::size_t>::max() / 4u)
            impl_->rgba.assign(static_cast<std::size_t>(pixels) * 4u, 0);
        else
            impl_->width = impl_->height = 0;
    }
}

UiImage::~UiImage()
{
#ifdef _WIN32
    if(impl_->memoryDc)
    {
        if(impl_->oldBitmap)
            SelectObject(impl_->memoryDc, impl_->oldBitmap);
        DeleteDC(impl_->memoryDc);
    }
    if(impl_->bitmap)
        DeleteObject(impl_->bitmap);
#endif
    delete impl_;
}

std::uint32_t UiImage::Release()
{
    delete this;
    return 0;
}

bool UiImage::ResizeTextStorage(int width, int height)
{
    if(width <= 0 || height <= 0 || impl_->locked) return false;
    if(width == impl_->width && height == impl_->height) return true;
    const auto pixels = static_cast<std::uint64_t>(width) * height;
    if(pixels > std::numeric_limits<std::size_t>::max() / 4u) return false;
    std::vector<unsigned char> replacement;
    try { replacement.resize(static_cast<std::size_t>(pixels) * 4u); }
    catch(const std::bad_alloc&) { return false; }
#ifdef _WIN32
    if(impl_->memoryDc)
    {
        if(impl_->oldBitmap) SelectObject(impl_->memoryDc, impl_->oldBitmap);
        DeleteDC(impl_->memoryDc);
        impl_->memoryDc = nullptr;
        impl_->oldBitmap = nullptr;
    }
    if(impl_->bitmap) DeleteObject(impl_->bitmap);
    impl_->bitmap = nullptr;
    impl_->dibPixels = nullptr;
    std::vector<unsigned char>().swap(impl_->gdiUploadPixels);
    // Keep slot IDs and the cache key stable. Resizing must not strand all
    // previous label textures in the UI cache until device shutdown.
#endif
    impl_->rgba = std::move(replacement);
    impl_->width = width;
    impl_->height = height;
    ++impl_->revision;
    return true;
}

void UiImage::SetColorKey(std::uint32_t low, std::uint32_t high)
{
    impl_->colorKeyEnabled = true;
    impl_->colorKeyLow = low & 0x00ffffffu;
    impl_->colorKeyHigh = high & 0x00ffffffu;
    ++impl_->revision;
}

HRESULT UiImage::ReadPixels(UiImagePixels* description) const
{
    if(!description)
        return E_INVALIDARG;
    description->width = static_cast<DWORD>(impl_->width);
    description->height = static_cast<DWORD>(impl_->height);
    description->pitchBytes = impl_->width * 4;
    description->pixels = impl_->rgba.empty() ? nullptr : impl_->rgba.data();
    return S_OK;
}

#ifndef _WIN32
namespace
{
constexpr std::uint64_t kFontMagic = 0x5054464f4e543634ull;
constexpr std::uint64_t kDcMagic = 0x5054444354583634ull;

struct Glyph
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int bearingX = 0;
    int bearingY = 0;
    int advance = 0;
};

struct PortableFont
{
    std::uint64_t magic = kFontMagic;
    FT_Face face = nullptr;
    int pixelHeight = 12;
    int ascent = 10;
    int descent = 2;
    int lineHeight = 12;
    bool atlasBuilt = false;
    std::vector<unsigned char> atlas;
    int atlasWidth = 512;
    int atlasHeight = 512;
    Glyph glyphs[256]{};
    int textureId = -1;
    std::uint64_t textureGeneration = 0;
    std::string textureKey;
};

struct PortableDc
{
    std::uint64_t magic = kDcMagic;
    UiImage* surface = nullptr;
    PortableFont* font = nullptr;
    DWORD color = 0x00ffffffu;
    int backgroundMode = TRANSPARENT;
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    int pitch = 0;
    bool screen = false;
};

std::mutex gdiMutex;
std::unordered_set<PortableFont*> fonts;
std::unordered_set<PortableDc*> contexts;

FT_Library FontLibrary()
{
    static FT_Library library = [] {
        FT_Library value = nullptr;
        if(FT_Init_FreeType(&value) != 0)
            return static_cast<FT_Library>(nullptr);
        return value;
    }();
    return library;
}

std::string FindFontPath(const char* faceName, int weight)
{
    const std::string face = faceName ? faceName : "";
    const bool mono = face.find("Mono") != std::string::npos || face.find("Courier") != std::string::npos;
    const bool bold = weight >= 600;
    const char* candidates[] = {
        mono ? (bold ? "/usr/share/fonts/dejavu-sans-fonts/DejaVuSansMono-Bold.ttf" : "/usr/share/fonts/dejavu-sans-fonts/DejaVuSansMono.ttf")
             : (bold ? "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf" : "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf"),
        mono ? (bold ? "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf" : "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf")
             : (bold ? "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" : "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
        "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf",
        "bin/WebServer/php/extras/fonts/ttf/Vera.ttf"
    };
    for(const char* candidate : candidates)
    {
        FILE* file = fopen(candidate, "rb");
        if(file)
        {
            fclose(file);
            return candidate;
        }
    }
    return {};
}

bool IsFont(HGDIOBJ object, PortableFont** result = nullptr)
{
    auto* font = static_cast<PortableFont*>(object);
    std::lock_guard<std::mutex> lock(gdiMutex);
    if(fonts.find(font) == fonts.end())
        return false;
    if(result)
        *result = font;
    return true;
}

bool IsDc(HDC handle, PortableDc** result = nullptr)
{
    auto* context = static_cast<PortableDc*>(handle);
    std::lock_guard<std::mutex> lock(gdiMutex);
    if(contexts.find(context) == contexts.end())
        return false;
    if(result)
        *result = context;
    return true;
}

PortableFont* DefaultFont()
{
    static PortableFont* font = static_cast<PortableFont*>(CreateFont(
        12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH, "Arial"));
    return font;
}

bool BuildAtlas(PortableFont* font)
{
    if(!font || !font->face)
        return false;
    if(font->atlasBuilt)
        return true;

    font->atlas.assign(static_cast<std::size_t>(font->atlasWidth) * font->atlasHeight * 4u, 0);
    int penX = 1;
    int penY = 1;
    int rowHeight = 0;
    for(unsigned int character = 0; character < 256; ++character)
    {
        Glyph& glyph = font->glyphs[character];
        if(FT_Load_Char(font->face, character, FT_LOAD_RENDER) != 0)
        {
            glyph.advance = std::max(1, font->pixelHeight / 2);
            continue;
        }
        const FT_GlyphSlot slot = font->face->glyph;
        const int width = static_cast<int>(slot->bitmap.width);
        const int height = static_cast<int>(slot->bitmap.rows);
        if(penX + width + 1 >= font->atlasWidth)
        {
            penX = 1;
            penY += rowHeight + 1;
            rowHeight = 0;
        }
        if(penY + height + 1 >= font->atlasHeight)
            return false;
        glyph.x = penX;
        glyph.y = penY;
        glyph.width = width;
        glyph.height = height;
        glyph.bearingX = slot->bitmap_left;
        glyph.bearingY = slot->bitmap_top;
        glyph.advance = std::max(1, static_cast<int>(slot->advance.x >> 6));
        for(int y = 0; y < height; ++y)
        {
            for(int x = 0; x < width; ++x)
            {
                const unsigned char coverage = slot->bitmap.buffer[y * slot->bitmap.pitch + x];
                unsigned char* destination = font->atlas.data() +
                    (static_cast<std::size_t>(penY + y) * font->atlasWidth + penX + x) * 4u;
                destination[0] = destination[1] = destination[2] = 255;
                destination[3] = coverage;
            }
        }
        penX += width + 1;
        rowHeight = std::max(rowHeight, height);
    }
    font->atlasBuilt = true;
    return true;
}

int EnsureFontTexture(PortableFont* font)
{
    if(!font || !bridge.modern || !BuildAtlas(font))
        return -1;
    if(font->textureId >= 0 && font->textureGeneration == bridge.generation)
        return font->textureId;
    font->textureId = Renderer()->CreateUiTexture(
        font->textureKey.c_str(), font->atlas.data(), font->atlasWidth, font->atlasHeight);
    font->textureGeneration = bridge.generation;
    return font->textureId;
}

int TextWidth(const PortableFont* font, const char* text, int count)
{
    if(!font || !text)
        return 0;
    if(count < 0)
        count = static_cast<int>(std::strlen(text));
    int width = 0;
    for(int index = 0; index < count && text[index]; ++index)
        width += font->glyphs[static_cast<unsigned char>(text[index])].advance;
    return width;
}

void BlendGlyph(PortableDc* context, const PortableFont* font, const Glyph& glyph, int x, int y)
{
    if(!context || !context->pixels || glyph.width <= 0 || glyph.height <= 0)
        return;
    const unsigned char red = static_cast<unsigned char>(context->color & 0xffu);
    const unsigned char green = static_cast<unsigned char>((context->color >> 8u) & 0xffu);
    const unsigned char blue = static_cast<unsigned char>((context->color >> 16u) & 0xffu);
    for(int row = 0; row < glyph.height; ++row)
    {
        const int destinationY = y + row;
        if(destinationY < 0 || destinationY >= context->height)
            continue;
        for(int column = 0; column < glyph.width; ++column)
        {
            const int destinationX = x + column;
            if(destinationX < 0 || destinationX >= context->width)
                continue;
            const unsigned char alpha = font->atlas[
                (static_cast<std::size_t>(glyph.y + row) * font->atlasWidth + glyph.x + column) * 4u + 3u];
            unsigned char* pixel = context->pixels + destinationY * context->pitch + destinationX * 4;
            pixel[0] = static_cast<unsigned char>((red * alpha + pixel[0] * (255u - alpha)) / 255u);
            pixel[1] = static_cast<unsigned char>((green * alpha + pixel[1] * (255u - alpha)) / 255u);
            pixel[2] = static_cast<unsigned char>((blue * alpha + pixel[2] * (255u - alpha)) / 255u);
            pixel[3] = std::max(pixel[3], alpha);
        }
    }
}
}
#endif

HRESULT UiImage::GetDC(HDC* context)
{
    return GetTextDC(context, false);
}

#ifdef _WIN32
void UiImage::ClearTextDamage(const RECT& area)
{
    for(int y = area.top; y < area.bottom; ++y)
    {
        const auto offset = (static_cast<std::size_t>(y) * impl_->width + area.left) * 4u;
        const auto bytes = static_cast<std::size_t>(area.right - area.left) * 4u;
        std::memset(impl_->rgba.data() + offset, 0, bytes);
        // Screen text has no previous image to copy: the DIB holds the transparent-black sentinel in whole pixels.
        auto* destination = impl_->dibPixels + offset;
        for(std::size_t x = 0; x < bytes; x += 4)
        {
            constexpr std::uint32_t sentinel = 0xff000000u;
            std::memcpy(destination + x, &sentinel, sizeof(sentinel));
        }
    }
}
#endif

HRESULT UiImage::GetTextDC(HDC* context, bool transient)
{
    if(!context)
        return E_INVALIDARG;
#ifdef _WIN32
    if(!impl_->memoryDc)
    {
        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = impl_->width;
        bitmapInfo.bmiHeader.biHeight = -impl_->height;
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        impl_->memoryDc = CreateCompatibleDC(nullptr);
        impl_->bitmap = CreateDIBSection(impl_->memoryDc, &bitmapInfo, DIB_RGB_COLORS,
            reinterpret_cast<void**>(&impl_->dibPixels), nullptr, 0);
        if(!impl_->memoryDc || !impl_->bitmap || !impl_->dibPixels)
            return E_FAIL;
        impl_->oldBitmap = SelectObject(impl_->memoryDc, impl_->bitmap);
        impl_->gdiDirty = FullRectangle(impl_->width, impl_->height);
        impl_->gdiBoundsEnabled = false;
    }
    impl_->gdiTransient = transient;
    // A name/chat label can occupy a few hundred pixels on a two-million-pixel
    // screen. Clear/copy only the last DC's damage, not the entire screen per label.
    const RECT copyArea = impl_->gdiTransient ? impl_->gdiDirty : FullRectangle(impl_->width, impl_->height);
    if(impl_->gdiTransient)
    {
        ClearTextDamage(copyArea);
        impl_->gdiDirty = {};
    }
    for(int y = copyArea.top; y < copyArea.bottom && !impl_->gdiTransient; ++y)
    {
        for(int x = copyArea.left; x < copyArea.right; ++x)
        {
            unsigned char* source = impl_->rgba.data() + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            unsigned char* destination = impl_->dibPixels + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            destination[0] = source[2];
            destination[1] = source[1];
            destination[2] = source[0];
            // GDI clears this reserved byte on painted pixels. A sentinel also
            // detects black glyphs, whose RGB matches the transparent background.
            destination[3] = 255;
        }
    }
    // A screen-text release reads its bounds with DCB_RESET, which leaves them empty and enabled for the next DC.
    if(!transient || !impl_->gdiBoundsEnabled)
        impl_->gdiBoundsEnabled = SetBoundsRect(impl_->memoryDc, nullptr, DCB_ENABLE | DCB_RESET) != 0;
    *context = impl_->memoryDc;
#else
    auto* portable = new PortableDc;
    portable->surface = this;
    portable->font = DefaultFont();
    portable->color = legacyTextColor;
    portable->pixels = impl_->rgba.empty() ? nullptr : impl_->rgba.data();
    portable->width = impl_->width;
    portable->height = impl_->height;
    portable->pitch = impl_->width * 4;
    portable->screen = transient;
    {
        std::lock_guard<std::mutex> lock(gdiMutex);
        contexts.insert(portable);
    }
    *context = static_cast<HDC>(portable);
#endif
    return S_OK;
}

HRESULT UiImage::ReleaseDC(HDC context)
{
    return ReleaseTextDC(context, false);
}

HRESULT UiImage::ReleaseTextDC(HDC context, bool transient)
{
#ifdef _WIN32
    if(context != impl_->memoryDc || !impl_->dibPixels)
        return E_INVALIDARG;
    RECT copyArea = FullRectangle(impl_->width, impl_->height);
    // GetBoundsRect returns a value, so GDI runs the batched writes before it answers.
    if(impl_->gdiTransient && impl_->gdiBoundsEnabled)
    {
        RECT bounds{};
        const UINT state = GetBoundsRect(context, &bounds, DCB_RESET);
        if((state & DCB_SET) == DCB_SET)
        {
            POINT corners[2] = {{bounds.left, bounds.top}, {bounds.right, bounds.bottom}};
            if(LPtoDP(context, corners, 2))
            {
                bounds = {std::min(corners[0].x, corners[1].x), std::min(corners[0].y, corners[1].y),
                    std::max(corners[0].x, corners[1].x), std::max(corners[0].y, corners[1].y)};
                copyArea = IntersectRectangle(bounds, impl_->width, impl_->height);
            }
        }
        else if(state & DCB_RESET)
            copyArea = {};
        // Keep the full bitmap fallback if native damage tracking fails.
    }
    if(ValidRectangle(copyArea))
        GdiFlush(); // Finish batched GDI writes before reading the DIB directly.
    impl_->gdiDirty = copyArea;
    RECT ink{impl_->width, impl_->height, 0, 0};
    for(int y = copyArea.top; y < copyArea.bottom; ++y)
    {
        if(impl_->gdiTransient)
        {
            const auto offset = (static_cast<std::size_t>(y) * impl_->width + copyArea.left) * 4u;
            const auto count = static_cast<std::size_t>(copyArea.right - copyArea.left);
            const auto* source = impl_->dibPixels + offset;
            auto* destination = impl_->rgba.data() + offset;
            // Independent whole-pixel conversion allows compiler vectorization.
            // memcpy avoids aliasing a byte vector through uint32_t pointers.
            for(std::size_t x = 0; x < count; ++x)
            {
                std::uint32_t bgra;
                std::memcpy(&bgra, source + x * 4u, sizeof(bgra));
                const std::uint32_t rgba = ((bgra & 0xffu) << 16u) |
                    (bgra & 0xff00u) | ((bgra >> 16u) & 0xffu) |
                    (bgra != 0xff000000u ? 0xff000000u : 0u);
                std::memcpy(destination + x * 4u, &rgba, sizeof(rgba));
            }
            // Only the two row extremities are needed for the upload crop;
            // do not update four bounds for every glyph pixel.
            std::size_t first = 0, last = count;
            while(first < last && !destination[first * 4u + 3]) ++first;
            if(first == last) continue;
            while(!destination[(last - 1) * 4u + 3]) --last;
            ink.left = std::min<LONG>(ink.left, copyArea.left + static_cast<LONG>(first));
            ink.right = std::max<LONG>(ink.right, copyArea.left + static_cast<LONG>(last));
            ink.top = std::min<LONG>(ink.top, y);
            ink.bottom = y + 1;
            continue;
        }
        for(int x = copyArea.left; x < copyArea.right; ++x)
        {
            const unsigned char* source = impl_->dibPixels + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            unsigned char* destination = impl_->rgba.data() + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            const bool painted = source[3] != 255 || source[2] != destination[0] ||
                source[1] != destination[1] || source[0] != destination[2];
            destination[0] = source[2];
            destination[1] = source[1];
            destination[2] = source[0];
            if(painted)
                destination[3] = 255;
            if(destination[3])
            {
                ink.left = std::min<LONG>(ink.left, x);
                ink.top = std::min<LONG>(ink.top, y);
                ink.right = std::max<LONG>(ink.right, x + 1);
                ink.bottom = std::max<LONG>(ink.bottom, y + 1);
            }
        }
    }
    if(transient && bridge.owner && bridge.modern && bridge.drawList)
    {
        ++impl_->revision;
        if(!ValidRectangle(ink))
            return S_OK;
        if(!EnsureFrame()) return E_FAIL;
        if(impl_->gdiGeneration != bridge.generation)
        {
            impl_->gdiTextures.clear();
            impl_->nextGdiTexture = 0;
            impl_->gdiGeneration = bridge.generation;
        }
        if(impl_->gdiFrame != bridge.owner->GetFlipCount())
        {
            impl_->gdiFrame = bridge.owner->GetFlipCount();
            impl_->nextGdiTexture = 0;
        }
        // HUD commands are deferred until after the world/post passes. Keep each
        // DC's pixels intact until then, and reuse its texture on the next frame.
        const int width = ink.right - ink.left;
        const int height = ink.bottom - ink.top;
        // Upload consumes the CPU bytes before returning; deferred commands keep
        // their own texture slots below. Retain the largest crop buffer between
        // DCs so smaller labels neither allocate nor zero an overwritten tail.
        auto& pixels = impl_->gdiUploadPixels;
        const std::size_t requiredBytes = static_cast<std::size_t>(width) * height * 4u;
        if(pixels.size() < requiredBytes)
            pixels.resize(requiredBytes);
        for(int y = 0; y < height; ++y)
            std::memcpy(pixels.data() + static_cast<std::size_t>(y) * width * 4u,
                impl_->rgba.data() + (static_cast<std::size_t>(ink.top + y) * impl_->width + ink.left) * 4u,
                static_cast<std::size_t>(width) * 4u);
        // The next DC starts from a clean bitmap: clear this one's damage now, while it is in cache, rather than
        // when the next DC opens (which may draw nothing).
        ClearTextDamage(copyArea);
        impl_->gdiDirty = {};
        const std::size_t slot = impl_->nextGdiTexture++;
        if(slot == impl_->gdiTextures.size())
            impl_->gdiTextures.push_back(-1);
        int& texture = impl_->gdiTextures[slot];
        if(texture < 0)
        {
            const std::string key = impl_->textureKey + ":gdi:" + std::to_string(slot);
            texture = Renderer()->CreateUiTexture(key.c_str(), pixels.data(), width, height);
        }
        else if(!Renderer()->UpdateUiTexture(texture, pixels.data(), width, height))
            return E_FAIL;
        if(texture < 0)
            return E_FAIL;
        bridge.drawList->Add(texture, {static_cast<float>(ink.left), static_cast<float>(ink.top),
            static_cast<float>(width), static_cast<float>(height)}, 0, 0, 1, 1, kWhite);
        return S_OK;
    }
#else
    PortableDc* portable = nullptr;
    if(!IsDc(context, &portable) || portable->surface != this)
        return E_INVALIDARG;
    const bool atlasOnly = portable->screen;
    {
        std::lock_guard<std::mutex> lock(gdiMutex);
        contexts.erase(portable);
    }
    delete portable;
    // TextOut/DrawText on a screen DC only queue glyphs; they never touch rgba.
    // Uploading that untouched, transparent full-screen bitmap both wastes
    // bandwidth and introduces an UpdateUiTexture/FlushWorld barrier.
    if(atlasOnly)
        return S_OK;
#endif
    ++impl_->revision;
    return S_OK;
}

HRESULT UiImage::MapPixels(const RECT* rectangle, UiImagePixels* description)
{
    if(!description || impl_->locked || impl_->rgba.empty())
        return E_INVALIDARG;
    RECT area = rectangle ? IntersectRectangle(*rectangle, impl_->width, impl_->height)
                          : FullRectangle(impl_->width, impl_->height);
    if(!ValidRectangle(area))
        return E_INVALIDARG;
    impl_->locked = true;
    description->width = static_cast<DWORD>(area.right - area.left);
    description->height = static_cast<DWORD>(area.bottom - area.top);
    description->pitchBytes = impl_->width * 4;
    description->pixels = impl_->rgba.data() +
        (static_cast<std::size_t>(area.top) * impl_->width + area.left) * 4u;
    return S_OK;
}

HRESULT UiImage::UnmapPixels()
{
    if(!impl_->locked)
        return E_FAIL;
    impl_->locked = false;
    ++impl_->revision;
    return S_OK;
}

HRESULT UiImage::FillRectangle(const RECT* destination, std::uint32_t fill)
{
    RECT targetArea = destination ? *destination : FullRectangle(impl_->width, impl_->height);
    targetArea = IntersectRectangle(targetArea, impl_->width, impl_->height);
    if(!ValidRectangle(targetArea))
        return S_OK;

    const unsigned char red = static_cast<unsigned char>(fill & 0xffu);
    const unsigned char green = static_cast<unsigned char>((fill >> 8u) & 0xffu);
    const unsigned char blue = static_cast<unsigned char>((fill >> 16u) & 0xffu);
    {
        for(LONG y = targetArea.top; y < targetArea.bottom; ++y)
        {
            for(LONG x = targetArea.left; x < targetArea.right; ++x)
            {
                unsigned char* pixel = impl_->rgba.data() +
                    (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
                pixel[0] = red; pixel[1] = green; pixel[2] = blue; pixel[3] = 255;
            }
        }
        ++impl_->revision;
    }
    return S_OK;
}

HRESULT UiImage::CopyRectangle(const RECT* destination, UiImage* source,
    const RECT* sourceRect, bool useColorKey)
{
    const RECT originalTarget = destination ? *destination : FullRectangle(impl_->width, impl_->height);
    const RECT targetArea = IntersectRectangle(originalTarget, impl_->width, impl_->height);
    if(!ValidRectangle(targetArea))
        return S_OK;

    if(!source || source->impl_->rgba.empty())
        return E_INVALIDARG;
    const RECT sourceArea = sourceRect ? *sourceRect : FullRectangle(source->impl_->width, source->impl_->height);
    if(!ValidRectangle(IntersectRectangle(sourceArea, source->impl_->width, source->impl_->height)))
        return E_INVALIDARG;

    Priston::Render::UiImageAxis horizontal, vertical;
    if(!Priston::Render::ClipUiImageAxis(originalTarget.left, originalTarget.right,
        sourceArea.left, sourceArea.right, impl_->width, source->impl_->width, &horizontal) ||
        !Priston::Render::ClipUiImageAxis(originalTarget.top, originalTarget.bottom,
        sourceArea.top, sourceArea.bottom, impl_->height, source->impl_->height, &vertical))
        return S_OK;

    {
        const double scaleX = (double(sourceArea.right) - sourceArea.left) /
            (double(originalTarget.right) - originalTarget.left);
        const double scaleY = (double(sourceArea.bottom) - sourceArea.top) /
            (double(originalTarget.bottom) - originalTarget.top);
        const bool keyed = useColorKey && source->impl_->colorKeyEnabled;
        for(int y = static_cast<int>(std::ceil(vertical.destinationBegin)); y < vertical.destinationEnd; ++y)
        {
            const int sourceY = std::clamp(static_cast<int>(std::floor(sourceArea.top +
                (double(y) - originalTarget.top) * scaleY)), 0, source->impl_->height - 1);
            for(int x = static_cast<int>(std::ceil(horizontal.destinationBegin)); x < horizontal.destinationEnd; ++x)
            {
                const int sourceX = std::clamp(static_cast<int>(std::floor(sourceArea.left +
                    (double(x) - originalTarget.left) * scaleX)), 0, source->impl_->width - 1);
                const unsigned char* input = source->impl_->rgba.data() +
                    (static_cast<std::size_t>(sourceY) * source->impl_->width + sourceX) * 4u;
                const DWORD rgb = static_cast<DWORD>(input[0]) |
                    (static_cast<DWORD>(input[1]) << 8u) | (static_cast<DWORD>(input[2]) << 16u);
                if(keyed && rgb >= source->impl_->colorKeyLow && rgb <= source->impl_->colorKeyHigh)
                    continue;
                unsigned char* output = impl_->rgba.data() +
                    (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
                std::memcpy(output, input, 4);
            }
        }
        ++impl_->revision;
        return S_OK;
    }
}

HRESULT RenderDevice::DrawImage(const RECT* destination, UiImage* source,
    const RECT* sourceRect, bool useColorKey)
{
    if(!IsDevice()) return E_FAIL;
    if(!source || source->impl_->rgba.empty()) return E_INVALIDARG;
    const RECT target = destination ? *destination : FullRectangle(GetScreenWidth(), GetScreenHeight());
    const RECT area = sourceRect ? *sourceRect : FullRectangle(source->Width(), source->Height());
    if(!ValidRectangle(IntersectRectangle(area, source->Width(), source->Height()))) return E_INVALIDARG;
    Priston::Render::UiImageAxis horizontal, vertical;
    if(!Priston::Render::ClipUiImageAxis(target.left, target.right, area.left, area.right,
        GetScreenWidth(), source->Width(), &horizontal) ||
        !Priston::Render::ClipUiImageAxis(target.top, target.bottom, area.top, area.bottom,
        GetScreenHeight(), source->Height(), &vertical)) return S_OK;

    if(!bridge.modern || !bridge.drawList)
        return E_FAIL;
    if(!EnsureFrame()) return E_FAIL;
    const bool keyed = useColorKey && source->impl_->colorKeyEnabled;
    if(source->impl_->textureGeneration != bridge.generation)
    {
        source->impl_->textureGeneration = bridge.generation;
        source->impl_->textureId[0] = source->impl_->textureId[1] = -1;
        source->impl_->uploadedRevision[0] = source->impl_->uploadedRevision[1] = 0;
    }
    const int variant = keyed ? 1 : 0;
    const unsigned char* uploadPixels = source->impl_->rgba.data();
    std::vector<unsigned char> keyedPixels;
    const bool needsUpload = source->impl_->textureId[variant] < 0 ||
        source->impl_->uploadedRevision[variant] != source->impl_->revision;
    if(keyed && needsUpload)
    {
        keyedPixels = source->impl_->rgba;
        for(std::size_t offset = 0; offset < keyedPixels.size(); offset += 4)
        {
            const DWORD rgb = static_cast<DWORD>(keyedPixels[offset]) |
                (static_cast<DWORD>(keyedPixels[offset + 1]) << 8u) |
                (static_cast<DWORD>(keyedPixels[offset + 2]) << 16u);
            if(rgb >= source->impl_->colorKeyLow && rgb <= source->impl_->colorKeyHigh)
                keyedPixels[offset + 3] = 0;
        }
        uploadPixels = keyedPixels.data();
    }
    if(source->impl_->textureId[variant] < 0)
    {
        const std::string key = source->impl_->textureKey + (keyed ? ":keyed" : ":opaque");
        source->impl_->textureId[variant] = Renderer()->CreateUiTexture(
            key.c_str(), uploadPixels,
            source->impl_->width, source->impl_->height);
        source->impl_->uploadedRevision[variant] = source->impl_->revision;
    }
    else if(source->impl_->uploadedRevision[variant] != source->impl_->revision)
    {
        if(!Renderer()->UpdateUiTexture(source->impl_->textureId[variant], uploadPixels,
            source->impl_->width, source->impl_->height))
            return E_FAIL;
        source->impl_->uploadedRevision[variant] = source->impl_->revision;
    }
    if(source->impl_->textureId[variant] < 0)
        return E_FAIL;

    const float inverseWidth = 1.0f / source->impl_->width;
    const float inverseHeight = 1.0f / source->impl_->height;
    bridge.drawList->Add(source->impl_->textureId[variant],
        {static_cast<float>(horizontal.destinationBegin), static_cast<float>(vertical.destinationBegin),
         static_cast<float>(horizontal.destinationEnd - horizontal.destinationBegin),
         static_cast<float>(vertical.destinationEnd - vertical.destinationBegin)},
        static_cast<float>(horizontal.sourceBegin) * inverseWidth, static_cast<float>(vertical.sourceBegin) * inverseHeight,
        static_cast<float>(horizontal.sourceEnd) * inverseWidth, static_cast<float>(vertical.sourceEnd) * inverseHeight, kWhite);
    return S_OK;
}

HRESULT UiImage::CopyAt(int x, int y, UiImage* source, const RECT* sourceRect, bool useColorKey)
{
    if(!source)
        return E_INVALIDARG;
    const RECT area = sourceRect ? *sourceRect : FullRectangle(source->impl_->width, source->impl_->height);
    RECT destination{};
    destination.left = static_cast<LONG>(x);
    destination.top = static_cast<LONG>(y);
    destination.right = destination.left + (area.right - area.left);
    destination.bottom = destination.top + (area.bottom - area.top);
    return CopyRectangle(&destination, source, sourceRect, useColorKey);
}

int UiImage::Width() const { return impl_->width; }
int UiImage::Height() const { return impl_->height; }
const char* UiImage::SourcePath() const { return impl_->sourcePath.c_str(); }

namespace
{
struct ProjectedDrawState
{
    Priston::Render::ProjectedPrimitiveState primitive;
    Priston::Render::UiBlendMode blendMode = Priston::Render::UiBlendMode::Alpha;
    Priston::Render::BlendFactor sourceBlend = Priston::Render::BlendFactor::SourceAlpha;
    Priston::Render::BlendFactor destinationBlend = Priston::Render::BlendFactor::InverseSourceAlpha;
    bool alphaBlendEnabled = false;
    bool depthTestEnabled = true;
    bool depthWriteEnabled = true;
    SkyBackdropMode skyBackdrop = SkyBackdropMode::Painted;
    bool alphaTestEnabled = false;
    float alphaReference = 0.0f;
    bool specularEnabled = false;
    bool fogEnabled = false;
    bool hasFogStart = false;
    bool hasFogEnd = false;
    bool hasFogColor = false;
    float fogStart = 0.0f;
    float fogEnd = 0.0f;
    std::uint32_t fogColor = 0; // ARGB at the game boundary.
    bool minFilterLinear[Priston::Render::kMaxMaterialTextureStages] = {};
    bool magFilterLinear[Priston::Render::kMaxMaterialTextureStages] = {};
    unsigned textureCoordinate[Priston::Render::kMaxMaterialTextureStages] = {};

    ProjectedDrawState()
    {
        for(unsigned stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
            textureCoordinate[stage] = stage;
        primitive.textureStages[0].enabled = true;
    }
};

void RefreshBlendMode(ProjectedDrawState& state)
{
    using Factor = Priston::Render::BlendFactor;
    using Mode = Priston::Render::UiBlendMode;
    if(state.sourceBlend == Factor::SourceColor && state.destinationBlend == Factor::InverseSourceColor)
        state.blendMode = Mode::Color;
    else if(state.sourceBlend == Factor::Zero && state.destinationBlend == Factor::SourceColor)
        state.blendMode = Mode::Shadow;
    else if(state.sourceBlend == Factor::SourceAlpha && state.destinationBlend == Factor::One)
        state.blendMode = Mode::Lamp;
    else if(state.sourceBlend == Factor::SourceColor && state.destinationBlend == Factor::One)
        state.blendMode = Mode::AddColor;
    else if(state.sourceBlend == Factor::Zero && state.destinationBlend == Factor::InverseSourceColor)
        state.blendMode = Mode::InverseShadow;
    else
        state.blendMode = Mode::Alpha;
}

void StoreArgb(float output[4], DWORD value)
{
	constexpr float scale = 1.0f / 255.0f;
	output[0] = static_cast<float>((value >> 16u) & 0xffu) * scale;
	output[1] = static_cast<float>((value >> 8u) & 0xffu) * scale;
	output[2] = static_cast<float>(value & 0xffu) * scale;
	output[3] = static_cast<float>((value >> 24u) & 0xffu) * scale;
}

}

namespace
{
// Legacy slots are resolved once per name assignment and render-system
// generation; per-draw path normalization, map lookups and repeated decode
// attempts for missing files are not repeated.
int ResolveProjectedTexture(Priston::Render::ModernRenderSystem& modern,
    const Priston::Render::TextureReference& texture)
{
    auto& slot = const_cast<Priston::Render::TextureReference&>(texture);
    const std::uint32_t generation = modern.UiTextureGeneration();
    if(slot.uiTextureGeneration != generation)
    {
        const std::string normalized = Priston::Platform::NormalizeAssetPath(texture.Name);
        if(static_cast<unsigned char>(texture.NameA[0]) > 1u)
        {
            const std::string opacity = Priston::Platform::NormalizeAssetPath(texture.NameA);
            slot.uiTextureId = modern.LoadUiTextureWithOpacity(normalized.c_str(), opacity.c_str());
        }
        else
        {
            slot.uiTextureId = modern.LoadUiTexture(normalized.c_str());
        }
        slot.uiTextureGeneration = generation;
    }
    int width = 0;
    int height = 0;
    if(slot.uiTextureId >= 0 && modern.UiTextureSize(slot.uiTextureId, &width, &height))
    {
        slot.Width = width;
        slot.Height = height;
    }
    return slot.uiTextureId;
}
}

struct RenderDevice::Impl
{
    Priston::Render::ModernRenderSystem modern;
    FrameThread frameThread;
    // The renderer, once no frame is in flight.
    Priston::Render::ModernRenderSystem& Modern()
    {
        frameThread.Await();
        return modern;
    }
    Priston::Render::UiDrawList legacyUi;
    std::unique_ptr<UiTextCanvas> textCanvas;
    std::unique_ptr<UiImage> measureImage;
    struct TextLabel
    {
        std::unique_ptr<UiImage> image;
        int left = 0, top = 0;
        DWORD lastFrame = 0;
    };
    std::unordered_map<std::string, TextLabel> textLabels;
    DWORD textLabelSweep = 0;
    std::uint64_t textLabelsRasterized = 0;
    bool created = false;
    bool initialized = false;
    bool frameActive = false;
    bool sceneActive = false;
    int windowMode = 1;
    int width = 0;
    int height = 0;
    DWORD flipCount = 0;
    Priston::Platform::NativeWindowHandle window{};
    // Graphics-settings revision the presentation pacing was derived from.
    unsigned int pacedRevision = ~0u;
    const Priston::Render::TextureReference* textures[Priston::Render::kMaxMaterialTextureStages] = {};
	ProjectedDrawState projectedState;
    std::vector<Priston::Render::ProjectedPrimitiveVertex> projectedScratch;
    std::vector<Priston::Render::UiSpriteVertex> uiScratch;
    enum class CaptureRequest { None, Bmp, Jpeg } captureRequest = CaptureRequest::None;
};

RenderDevice renderDevice;

namespace
{
void SaveCapture(const std::vector<unsigned char>& rgba, int width, int height, bool jpeg)
{
    const std::size_t stride = (static_cast<std::size_t>(width) * 3u + 3u) & ~std::size_t(3u);
    std::vector<std::uint8_t> bgr(stride * static_cast<std::size_t>(height), 0u);
    for(int y = 0; y < height; ++y)
    {
        const unsigned char* source = rgba.data() + static_cast<std::size_t>(y) * width * 4u;
        std::uint8_t* destination = bgr.data() + stride * static_cast<std::size_t>(y);
        for(int x = 0; x < width; ++x)
        {
            destination[x * 3 + 0] = source[x * 4 + 2];
            destination[x * 3 + 1] = source[x * 4 + 1];
            destination[x * 3 + 2] = source[x * 4 + 0];
        }
    }
    const std::string timestamp = Priston::Render::Capture::Timestamp(true);
    if(jpeg)
        Priston::Render::Capture::DrawTimestamp(bgr, width, height, timestamp);
    if(!Priston::Platform::EnsureDirectory("Capture"))
        return;
    Priston::Render::Capture::Save("Capture/" + timestamp + (jpeg ? ".jpg" : ".Bmp"), width, height, bgr, jpeg);
}
}

void Capture(HWND, int fileFormatFlag)
{
    constexpr int kCaptureBmp = 100, kCaptureJpg = 200;
    if(fileFormatFlag == kCaptureBmp || fileFormatFlag == kCaptureJpg)
        renderDevice.RequestCapture(fileFormatFlag == kCaptureJpg);
}

void RenderDevice::RequestCapture(bool jpeg)
{
    impl_->captureRequest = jpeg ? Impl::CaptureRequest::Jpeg : Impl::CaptureRequest::Bmp;
}

namespace
{
Priston::Render::FrameOverlayCallback frameOverlayCallback = nullptr;
}

void Priston::Render::SetFrameOverlayCallback(FrameOverlayCallback callback)
{
    frameOverlayCallback = callback;
}

RenderDevice::RenderDevice() : impl_(new Impl) {}

RenderDevice::~RenderDevice()
{
    Shutdown();
    delete impl_;
}

BOOL RenderDevice::Create()
{
    impl_->created = true;
    return TRUE;
}

void RenderDevice::Shutdown()
{
    impl_->frameThread.Stop();
    if(impl_->frameActive && impl_->initialized)
    {
        impl_->Modern().SubmitUi(&impl_->legacyUi);
        impl_->Modern().EndFrame(impl_->width, impl_->height);
    }
    impl_->legacyUi.Clear();
    impl_->frameActive = false;
    impl_->sceneActive = false;
    Priston::World::SetStageObjectRenderCallbacks(nullptr, nullptr);
    Priston::World::SetStageReleaseCallback(nullptr);
    smSetTextureRenderCallbacks(nullptr, nullptr, nullptr);
    ClearStageObjectResources();
    ClearWorldResources();
    if(impl_->initialized)
        impl_->Modern().Shutdown();
    impl_->initialized = false;
    impl_->created = false;
    bridge.modern = nullptr;
    bridge.frameThread = nullptr;
    Priston::Render::SetSettingsWriteGuard(nullptr);
    bridge.drawList = nullptr;
    bridge.owner = nullptr;
    impl_->textCanvas.reset();
}

BOOL RenderDevice::SetDisplayMode(void* window, DWORD width, DWORD height, DWORD)
{
    if(!impl_->created || !window || width == 0 || height == 0 ||
       width > static_cast<DWORD>(std::numeric_limits<int>::max()) ||
       height > static_cast<DWORD>(std::numeric_limits<int>::max()))
        return FALSE;
    if(impl_->initialized)
        Shutdown();
    impl_->created = true;
    impl_->width = static_cast<int>(width);
    impl_->height = static_cast<int>(height);
    auto nativeWindow = static_cast<Priston::Platform::NativeWindowHandle>(window);
    // A changed VSync or MSAA option applies on the next frame without a device reset.
    const auto& graphics = Priston::Render::CurrentGraphicsSettings();
    if(!impl_->Modern().Initialize(nativeWindow, impl_->width, impl_->height,
        graphics.vsync, graphics.MultisampleLimit()))
        return FALSE;
    impl_->window = nativeWindow;
    impl_->pacedRevision = ~0u;
    UpdatePresentationPacing();
    impl_->initialized = true;
    bridge.modern = &impl_->modern;
    bridge.frameThread = &impl_->frameThread;
    Priston::Render::SetSettingsWriteGuard(&AwaitFrame);
    bridge.drawList = &impl_->legacyUi;
    bridge.owner = this;
	bridge.projectionCache.valid = false;
	for(auto &cache : bridge.frameLightCache)
		cache.revision = std::numeric_limits<std::uint64_t>::max();
    Priston::World::SetStageObjectRenderCallbacks(&DrawStageObject, &ReleaseStageObjectResources);
	Priston::Render::projectedGeometry.dwMatDispMask = sMATS_SCRIPT_NOTVIEW;
    Priston::World::SetStageReleaseCallback(&ReleaseStageResources);
    smSetTextureRenderCallbacks(&PreloadSharedTexture, &SharedResidentTextureBytes,
        &ReloadSharedTextures);
    ++bridge.generation;
    return TRUE;
}

BOOL RenderDevice::Resize(DWORD width, DWORD height)
{
    if(!IsDevice() || width == 0 || height == 0 ||
       width > static_cast<DWORD>(std::numeric_limits<int>::max()) ||
       height > static_cast<DWORD>(std::numeric_limits<int>::max()))
        return FALSE;

    const int newWidth = static_cast<int>(width);
    const int newHeight = static_cast<int>(height);
    if(newWidth == impl_->width && newHeight == impl_->height)
        return TRUE;

    if(impl_->frameActive)
    {
        impl_->Modern().SubmitUi(&impl_->legacyUi);
        const bool presented = impl_->Modern().EndFrame(impl_->width, impl_->height);
        impl_->legacyUi.Clear();
        impl_->frameActive = false;
        impl_->sceneActive = false;
        if(!presented) return FALSE;
    }

    if(!impl_->Modern().Resize(newWidth, newHeight))
        return FALSE;

    impl_->width = newWidth;
    impl_->height = newHeight;
    impl_->legacyUi.Clear();
    return TRUE;
}

void RenderDevice::InitRender()
{
    impl_->projectedState = ProjectedDrawState{};
    std::fill(std::begin(impl_->textures), std::end(impl_->textures), nullptr);
}

bool RenderDevice::DrawModel(const std::shared_ptr<const smLib3d::Model>& model,
    const smLib3d::Pose& pose, const std::filesystem::path& directory, const POINT3D& anchor,
    const POINT3D& camera, const POINT3D& cameraAngle, bool backdrop,
    const std::vector<std::uint64_t>* meshes, std::optional<Priston::Render::BlendMode> blend,
    double presentationScale, bool persistentPose)
{
    if(!model || &pose.Source() != model.get() || (meshes && meshes->empty()) || !EnsureFrame())
        return false;
    try
    {
        const auto range = bridge.models.equal_range(model.get());
        auto found = std::find_if(range.first, range.second, [&](const auto &candidate) {
            const auto &selection = candidate.second->selection;
            return meshes ? selection && *selection == *meshes : !selection;
        });
        if(found == range.second)
        {
            auto entry = std::make_unique<BridgeState::ModelEntry>();
            entry->mesh.InitializeAsset(model, directory, meshes);
            entry->lodJob = Priston::Render::SubmitMeshLods(entry->mesh.LodInput());
            entry->directory = directory;
            if(meshes) entry->selection = *meshes;
            found = bridge.models.emplace(model.get(), std::move(entry));
        }
        auto& entry = *found->second;
        if(entry.directory != directory)
            throw smLib3d::Error("The same model was submitted with different texture roots");
        entry.lastFrame = impl_->flipCount;
        PublishActorLods(entry.mesh, entry.lodJob);
        POINT3D lightDirection{};
        smGetRendLightVect(&lightDirection);
        const DWORD time = static_cast<DWORD>(GetCurrentTime());
        // A pose that lives for one draw has no identity across frames: no LOD
        // fade state, no previous pose for motion vectors and no skinning state.
        if(backdrop || !persistentPose)
        {
            if(!impl_->Modern().UpdateActorResources(entry.resources, entry.mesh, pose, lightDirection, presentationScale, time))
                return false;
            SubmitActorResource(entry.resources, camera, cameraAngle, anchor, backdrop, time, blend);
            return true;
        }
        auto &instance = entry.instances[&pose];
        if(!impl_->Modern().UpdateActorResources(entry.resources, entry.mesh, pose, lightDirection, presentationScale, time,
            &instance.palette))
            return false;
        instance.lastFrame = impl_->flipCount;
        const auto lod = AdvanceLodView(instance.lodState, instance.lodClock);
        // The pose identifies the instance across frames for its motion vectors.
        SubmitActorResource(entry.resources, camera, cameraAngle, anchor, backdrop, time, blend, &lod, &pose);
        return true;
    }
    catch(const std::exception& error)
    {
        Log::getInstance()->output(LOG_ERROR, "Model draw failed: %s", error.what());
        return false;
    }
}

bool RenderDevice::DrawMesh(const Priston::Render::ActorFrameMesh& mesh, const smLib3d::Matrix& transform,
    const POINT3D& anchor, const POINT3D& camera, const POINT3D& cameraAngle, bool backdrop)
{
    if(mesh.Empty() || !EnsureFrame())
        return false;
    if(!bridge.dynamicMesh.UpdateTransformed(mesh, transform))
        return false;
    const DWORD time = static_cast<DWORD>(GetCurrentTime());
    if(!impl_->Modern().UpdateDynamicResources(bridge.dynamicResources, bridge.dynamicMesh, time))
        return false;
    SubmitActorResource(bridge.dynamicResources, camera, cameraAngle, anchor, backdrop, time);
    return true;
}

int RenderDevice::Flip()
{
    if(!IsDevice())
        return FALSE;
    auto& modern = impl_->Modern();
    if(!impl_->frameActive)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!modern.BeginFrame(impl_->width, impl_->height, clear))
            return FALSE;
    }
    if(frameOverlayCallback)
        frameOverlayCallback();
    modern.SubmitUi(&impl_->legacyUi);
    impl_->legacyUi.Clear();
    const auto capture = impl_->captureRequest;
    impl_->captureRequest = Impl::CaptureRequest::None;
    if(capture != Impl::CaptureRequest::None)
        modern.CaptureNextComposition(true);
    impl_->frameActive = false;
    impl_->sceneActive = false;
    // Retain culled models briefly; frame snapshots pin submitted geometry and
    // textures independently of this cache and the item's lifetime.
    for(auto it = bridge.models.begin(); it != bridge.models.end();)
    {
        if(impl_->flipCount - it->second->lastFrame <= 120)
        {
            auto &instances = it->second->instances;
            for(auto instance = instances.begin(); instance != instances.end();)
                instance = impl_->flipCount - instance->second.lastFrame > 120 ? instances.erase(instance) : std::next(instance);
            ++it;
            continue;
        }
        it->second->resources.Shutdown();
        it = bridge.models.erase(it);
    }
    const int width = impl_->width, height = impl_->height;
    impl_->frameThread.Start([&modern, capture, width, height] {
        const bool presented = modern.EndFrame(width, height);
        std::vector<unsigned char> captured;
        int capturedWidth = 0, capturedHeight = 0;
        if(capture != Impl::CaptureRequest::None && modern.CapturedComposition(captured, capturedWidth, capturedHeight))
            SaveCapture(captured, capturedWidth, capturedHeight, capture == Impl::CaptureRequest::Jpeg);
        return presented;
    });
    ++impl_->flipCount;
    return TRUE;
}

DWORD RenderDevice::GetFlipCount() const { return impl_->flipCount; }
BOOL RenderDevice::IsDevice() const
{
    // Without waiting: a frame in flight reports its failure when it finishes.
    if(!impl_->initialized)
        return FALSE;
    const bool failed = impl_->frameThread.Busy() ? impl_->frameThread.Failed() : impl_->modern.RenderingFailed();
    return failed ? FALSE : TRUE;
}

void RenderDevice::SetSourceBlend(Priston::Render::BlendFactor factor)
{
    impl_->projectedState.sourceBlend = factor;
    RefreshBlendMode(impl_->projectedState);
}

void RenderDevice::SetDestinationBlend(Priston::Render::BlendFactor factor)
{
    impl_->projectedState.destinationBlend = factor;
    RefreshBlendMode(impl_->projectedState);
}

void RenderDevice::SetAlphaReference(std::uint32_t reference)
{
    impl_->projectedState.alphaReference = static_cast<float>(std::min(reference, 255u)) / 255.0f;
}

void RenderDevice::SetCullMode(Priston::Render::CullMode mode)
{
    impl_->projectedState.primitive.cullMode = mode;
}

void RenderDevice::SetProjectedOutline(bool enabled, std::uint32_t argb)
{
    impl_->projectedState.primitive.outline = enabled;
    StoreArgb(impl_->projectedState.primitive.outlineColor, argb);
}

void RenderDevice::SetFogColor(std::uint32_t argb)
{
    impl_->projectedState.fogColor = argb;
    impl_->projectedState.hasFogColor = true;
}

std::uint32_t RenderDevice::FogColor(std::uint32_t fallback) const
{
    return impl_->projectedState.hasFogColor ? impl_->projectedState.fogColor : fallback;
}

void RenderDevice::SetDepthTestEnabled(bool enabled) { impl_->projectedState.depthTestEnabled = enabled; }
void RenderDevice::SetDepthWriteEnabled(bool enabled) { impl_->projectedState.depthWriteEnabled = enabled; }
void RenderDevice::SetAlphaTestEnabled(bool enabled) { impl_->projectedState.alphaTestEnabled = enabled; }
void RenderDevice::SetBlendEnabled(bool enabled) { impl_->projectedState.alphaBlendEnabled = enabled; }
void RenderDevice::SetSpecularEnabled(bool enabled) { impl_->projectedState.specularEnabled = enabled; }
void RenderDevice::SetFogEnabled(bool enabled) { impl_->projectedState.fogEnabled = enabled; }

bool RenderDevice::DepthWriteEnabled() const { return impl_->projectedState.depthWriteEnabled; }
void RenderDevice::SetSkyBackdrop(SkyBackdropMode mode) { impl_->projectedState.skyBackdrop = mode; }
SkyBackdropMode RenderDevice::SkyBackdrop() const { return impl_->projectedState.skyBackdrop; }
bool RenderDevice::FogEnabled() const { return impl_->projectedState.fogEnabled; }

void RenderDevice::SetFogStart(float distance)
{
    impl_->projectedState.hasFogStart = std::isfinite(distance);
    if(impl_->projectedState.hasFogStart)
        impl_->projectedState.fogStart = distance;
}

float RenderDevice::FogStart(float fallback) const
{
    return impl_->projectedState.hasFogStart ? impl_->projectedState.fogStart : fallback;
}

void RenderDevice::SetFogEnd(float distance)
{
    impl_->projectedState.hasFogEnd = std::isfinite(distance);
    if(impl_->projectedState.hasFogEnd)
        impl_->projectedState.fogEnd = distance;
}

float RenderDevice::FogEnd(float fallback) const
{
    return impl_->projectedState.hasFogEnd ? impl_->projectedState.fogEnd : fallback;
}

void RenderDevice::SetDefaultTextureAddress(Priston::Render::UiAddressMode mode)
{
    for(unsigned stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
        SetTextureAddress(stage, mode);
}

void RenderDevice::SetTextureCoordinate(unsigned stage, unsigned coordinate)
{
    if(stage < Priston::Render::kMaxMaterialTextureStages)
        impl_->projectedState.textureCoordinate[stage] = coordinate;
}

void RenderDevice::SetTextureAddress(unsigned stage, Priston::Render::UiAddressMode mode)
{
    SetTextureAddressU(stage, mode);
    SetTextureAddressV(stage, mode);
}

void RenderDevice::SetTextureAddressU(unsigned stage, Priston::Render::UiAddressMode mode)
{
    if(stage < Priston::Render::kMaxMaterialTextureStages)
        impl_->projectedState.primitive.textureStages[stage].addressU = mode;
}

void RenderDevice::SetTextureAddressV(unsigned stage, Priston::Render::UiAddressMode mode)
{
    if(stage < Priston::Render::kMaxMaterialTextureStages)
        impl_->projectedState.primitive.textureStages[stage].addressV = mode;
}

void RenderDevice::SetMaterialLayer(unsigned stage, Priston::Render::TextureOperation operation, bool enabled)
{
    if(stage >= Priston::Render::kMaxMaterialTextureStages)
        return;
    auto& target = impl_->projectedState.primitive.textureStages[stage];
    target.colorOperation = operation;
    target.enabled = enabled;
}

void RenderDevice::SetTextureMinFilter(unsigned stage, Priston::Render::UiSamplingMode mode)
{
    if(stage >= Priston::Render::kMaxMaterialTextureStages)
        return;
    auto& state = impl_->projectedState;
    state.minFilterLinear[stage] = mode == Priston::Render::UiSamplingMode::Linear;
    state.primitive.textureStages[stage].sampling = state.minFilterLinear[stage] || state.magFilterLinear[stage]
        ? Priston::Render::UiSamplingMode::Linear : Priston::Render::UiSamplingMode::Point;
}

void RenderDevice::SetTextureMagFilter(unsigned stage, Priston::Render::UiSamplingMode mode)
{
    if(stage >= Priston::Render::kMaxMaterialTextureStages)
        return;
    auto& state = impl_->projectedState;
    state.magFilterLinear[stage] = mode == Priston::Render::UiSamplingMode::Linear;
    state.primitive.textureStages[stage].sampling = state.minFilterLinear[stage] || state.magFilterLinear[stage]
        ? Priston::Render::UiSamplingMode::Linear : Priston::Render::UiSamplingMode::Point;
}

HRESULT RenderDevice::SetTexture(unsigned sampler, const Priston::Render::TextureReference* texture)
{
    if(sampler >= Priston::Render::kMaxMaterialTextureStages)
        return E_INVALIDARG;
    impl_->textures[sampler] = texture;
    return S_OK;
}

HRESULT RenderDevice::SubmitVertices(Priston::Render::PrimitiveTopology primitive,
    const Priston::Render::ScreenVertex* vertices, std::size_t vertexCount, std::size_t capacity)
{
    return SubmitTypedVertices(primitive, vertices, vertexCount, capacity);
}

HRESULT RenderDevice::SubmitVertices(Priston::Render::PrimitiveTopology primitive,
    const Priston::Render::ProjectedMeshVertex* vertices, std::size_t vertexCount, std::size_t capacity)
{
    return SubmitTypedVertices(primitive, vertices, vertexCount, capacity);
}

template<typename Vertex>
HRESULT RenderDevice::SubmitTypedVertices(Priston::Render::PrimitiveTopology primitive,
    const Vertex* vertices, std::size_t vertexCount, std::size_t capacity)
{
    std::size_t triangleVertexCount = 0;
    if(!vertices || !Priston::Render::ValidatePrimitiveCount(primitive,
        vertexCount, capacity, &triangleVertexCount))
        return E_INVALIDARG;
    if(triangleVertexCount > std::vector<Priston::Render::ProjectedPrimitiveVertex>().max_size())
        return E_INVALIDARG;
    if(!IsDevice()) return E_FAIL;
    BeginScene();
	if(!impl_->frameActive)
		return E_FAIL;
	const ProjectedDrawState &compatibility = impl_->projectedState;

	Priston::Render::ProjectedPrimitiveState projectedState = compatibility.primitive;
	int textureIds[Priston::Render::kMaxMaterialTextureStages];
	std::fill_n(textureIds, Priston::Render::kMaxMaterialTextureStages, -1);
	bool textureChainEnabled = true;
	for(DWORD stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
	{
		Priston::Render::ProjectedTextureStage &state = projectedState.textureStages[stage];
		if(!textureChainEnabled || !state.enabled)
		{
			state.enabled = false;
			textureChainEnabled = false;
			continue;
		}
		state.enabled = true;
		const Priston::Render::TextureReference *texture = impl_->textures[stage];
		if(texture && texture->Name[0])
			textureIds[stage] = ResolveProjectedTexture(impl_->modern, *texture);
		if(textureIds[stage] < 0)
		{
			// An unbound texture ends the material layers, leaving diffuse
			// color at stage zero (inventory cells and other solid UI rectangles).
			// A bound texture that failed to load still cannot produce its material.
			state.enabled = false;
			textureChainEnabled = false;
			if(stage == 0 && texture)
				return S_OK;
		}
	}

	const bool specularEnabled = compatibility.specularEnabled;
	const bool fogEnabled = compatibility.fogEnabled;
	const float fogStart = compatibility.hasFogStart
		? compatibility.fogStart : Priston::Render::projectedGeometry.m_fFogStNum;
	const float fogEnd = compatibility.hasFogEnd
		? compatibility.fogEnd : Priston::Render::projectedGeometry.m_fFogEndNum;
	const unsigned int fogColor = compatibility.hasFogColor
		? ArgbToRgba(compatibility.fogColor) : ArgbToRgba(Priston::Render::projectedGeometry.m_dwFogColor);

	// Disabled stages end the chain and are never sampled; their coordinates stay zero.
	unsigned activeStages = 1;
	while(activeStages < Priston::Render::kMaxMaterialTextureStages &&
		projectedState.textureStages[activeStages].enabled)
		++activeStages;
    std::vector<Priston::Render::ProjectedPrimitiveVertex>& triangles = impl_->projectedScratch;
	triangles.clear();
	triangles.reserve(triangleVertexCount);
    auto append = [&](std::size_t index) {
        const Vertex& input = vertices[index];

		float fogAmount = 0.0f;
		if(fogEnabled && input.rhw > std::numeric_limits<float>::epsilon())
		{
			const float viewDepth = 1.0f / input.rhw;
			if(fogEnd > fogStart)
				fogAmount = std::clamp((viewDepth - fogStart) / (fogEnd - fogStart), 0.0f, 1.0f);
			else
				fogAmount = viewDepth >= fogEnd ? 1.0f : 0.0f;
		}

		Priston::Render::ProjectedPrimitiveVertex vertex{};
		vertex.position[0] = input.sx;
		vertex.position[1] = input.sy;
		vertex.position[2] = input.sz;
		for(unsigned stage = 0; stage < activeStages; ++stage)
		{
			const auto uv = Priston::Render::ProjectedUv(input, compatibility.textureCoordinate[stage]);
			vertex.uv[stage][0] = uv[0];
			vertex.uv[stage][1] = uv[1];
		}
		vertex.diffuse = ArgbToRgba(input.color);
		vertex.specular = specularEnabled ? ArgbToRgba(input.specular) : 0;
		vertex.fogColor = fogColor;
		vertex.fogAmount = fogAmount;
		vertex.rhw = input.rhw;
		triangles.push_back(vertex);
    };
    Priston::Render::ExpandPrimitive(primitive, vertexCount, append);
	const Priston::Render::UiBlendMode blendMode = compatibility.alphaBlendEnabled
		? compatibility.blendMode : Priston::Render::UiBlendMode::Opaque;
	const bool depthTest = compatibility.depthTestEnabled;
	const bool depthWrite = depthTest && compatibility.depthWriteEnabled;
	const float alphaRef = compatibility.alphaTestEnabled
		? compatibility.alphaReference : 0.0f;
	// Several original 2D helpers set ZENABLE even though their four vertices
	// explicitly use sz=0/rhw=1. They must remain in the ordered HUD list or a
	// later panel quad will cover them. Projected smRender geometry carries a
	// real [0,1] depth and is drawn immediately into the scene depth buffer.
	const bool projectedSceneGeometry = std::any_of(triangles.begin(), triangles.end(),
		[](const Priston::Render::ProjectedPrimitiveVertex& vertex)
		{
			return vertex.position[2] > 0.000001f;
		});
	if(depthTest && projectedSceneGeometry)
	{
		impl_->Modern().DrawProjectedTriangles(triangles.data(), triangles.size(), textureIds,
			projectedState, blendMode,
			depthWrite ? Priston::Render::UiDepthMode::ReadWrite : Priston::Render::UiDepthMode::Read,
			alphaRef, impl_->width, impl_->height);
	}
	else
	{
		std::vector<Priston::Render::UiSpriteVertex>& uiTriangles = impl_->uiScratch;
		uiTriangles.clear();
		uiTriangles.reserve(triangles.size());
		for(const Priston::Render::ProjectedPrimitiveVertex &vertex : triangles)
		{
			uiTriangles.push_back({
				{vertex.position[0], vertex.position[1], vertex.position[2]},
				{vertex.uv[0][0], vertex.uv[0][1]}, vertex.diffuse, vertex.specular,
				vertex.fogColor, vertex.fogAmount, vertex.rhw});
		}
		const Priston::Render::ProjectedTextureStage &stage0 = projectedState.textureStages[0];
		impl_->legacyUi.AddTriangles(textureIds[0], uiTriangles.data(), uiTriangles.size(), blendMode,
			stage0.sampling, stage0.addressU, stage0.addressV);
	}
    return S_OK;
}


HRESULT RenderDevice::GetUiTextDC(HDC* context)
{
    if(!context) return E_INVALIDARG;
    *context = nullptr;
    if(!IsDevice()) return E_FAIL;
    if(!impl_->textCanvas)
        impl_->textCanvas = std::make_unique<UiTextCanvas>(impl_->width, impl_->height);
    if(!impl_->textCanvas->Resize(impl_->width, impl_->height)) return E_FAIL;
    return impl_->textCanvas->GetDC(context);
}

HRESULT RenderDevice::ReleaseUiTextDC(HDC context)
{
    return impl_->textCanvas ? impl_->textCanvas->ReleaseDC(context) : E_INVALIDARG;
}

HRESULT RenderDevice::GetUiMeasureDC(HDC* context)
{
    if(!context) return E_INVALIDARG;
    *context = nullptr;
    if(!impl_->measureImage)
        impl_->measureImage = std::make_unique<UiImage>(1, 1);
    return impl_->measureImage->GetDC(context);
}

HRESULT RenderDevice::ReleaseUiMeasureDC(HDC context)
{
    return impl_->measureImage ? impl_->measureImage->ReleaseDC(context) : E_INVALIDARG;
}

HRESULT RenderDevice::DrawUiTextLabel(const UiTextLabel& label)
{
    if(label.runs_.empty()) return S_OK;
    if(!IsDevice()) return E_FAIL;
    int originX = label.runs_.front().x, originY = label.runs_.front().y;
    for(const auto& run : label.runs_)
    {
        originX = std::min(originX, run.x);
        originY = std::min(originY, run.y);
    }
    std::string key;
    const auto append = [&key](const auto& value) { key.append(reinterpret_cast<const char*>(&value), sizeof(value)); };
    for(const auto& run : label.runs_)
    {
        append(run.x - originX);
        append(run.y - originY);
        append(run.font);
        append(run.color);
        append(run.text.size());
        key += run.text;
    }
    const DWORD frame = GetFlipCount();
    auto found = impl_->textLabels.find(key);
    if(found == impl_->textLabels.end())
    {
        // The label's extent, with room for glyphs that overhang their advance.
        constexpr int kOverhang = 4;
        HDC measure = nullptr;
        if(FAILED(GetUiMeasureDC(&measure)) || !measure) return E_FAIL;
        RECT bounds{std::numeric_limits<LONG>::max(), std::numeric_limits<LONG>::max(), 0, 0};
        for(const auto& run : label.runs_)
        {
            if(run.font) SelectObject(measure, run.font);
            SIZE size{};
            GetTextExtentPoint32(measure, run.text.c_str(), static_cast<int>(run.text.size()), &size);
            const LONG left = run.x - originX, top = run.y - originY;
            bounds = {std::min(bounds.left, left), std::min(bounds.top, top),
                std::max(bounds.right, left + size.cx), std::max(bounds.bottom, top + size.cy)};
        }
        ReleaseUiMeasureDC(measure);
        Impl::TextLabel entry;
        entry.left = bounds.left - kOverhang;
        entry.top = bounds.top - kOverhang;
        entry.image = std::make_unique<UiImage>(bounds.right - bounds.left + 2 * kOverhang,
            bounds.bottom - bounds.top + 2 * kOverhang);
        HDC context = nullptr;
        if(FAILED(entry.image->GetDC(&context)) || !context) return E_FAIL;
        SetBkMode(context, TRANSPARENT);
        for(const auto& run : label.runs_)
        {
            if(run.font) SelectObject(context, run.font);
            SetTextColor(context, run.color);
            TextOut(context, run.x - originX - entry.left, run.y - originY - entry.top, run.text.c_str(),
                static_cast<int>(run.text.size()));
        }
        entry.image->ReleaseDC(context);
        ++impl_->textLabelsRasterized;
        if(impl_->textLabels.size() >= kUiTextLabelLimit)
        {
            auto oldest = impl_->textLabels.begin();
            for(auto candidate = impl_->textLabels.begin(); candidate != impl_->textLabels.end(); ++candidate)
                if(frame - candidate->second.lastFrame > frame - oldest->second.lastFrame)
                    oldest = candidate;
            impl_->textLabels.erase(oldest);
        }
        found = impl_->textLabels.emplace(std::move(key), std::move(entry)).first;
    }
    found->second.lastFrame = frame;
    if(frame - impl_->textLabelSweep >= kUiTextLabelIdleFrames)
    {
        impl_->textLabelSweep = frame;
        for(auto entry = impl_->textLabels.begin(); entry != impl_->textLabels.end();)
            entry = frame - entry->second.lastFrame > kUiTextLabelIdleFrames ? impl_->textLabels.erase(entry) : std::next(entry);
    }
    // The sweep keeps the label just marked, and erasing others leaves its iterator valid.
    return DrawImageAt(originX + found->second.left, originY + found->second.top, found->second.image.get(), nullptr,
        false);
}

HRESULT RenderDevice::DrawImageAt(int x, int y,
    UiImage* source, const RECT* sourceRect, bool useColorKey)
{
    if(!source) return E_INVALIDARG;
    const RECT area = sourceRect ? *sourceRect : FullRectangle(source->Width(), source->Height());
    const RECT target{x, y, x + area.right - area.left, y + area.bottom - area.top};
    return DrawImage(&target, source, sourceRect, useColorKey);
}

HRESULT RenderDevice::FillUiRectangle(const RECT* destination, std::uint32_t fill)
{
    if(!IsDevice() || !EnsureFrame()) return E_FAIL;
    const RECT target = IntersectRectangle(destination ? *destination :
        FullRectangle(impl_->width, impl_->height), impl_->width, impl_->height);
    if(ValidRectangle(target))
        impl_->legacyUi.AddRect(-1, {float(target.left), float(target.top),
            float(target.right - target.left), float(target.bottom - target.top)}, 0xff000000u | fill);
    return S_OK;
}

void RenderDevice::UpdatePresentationPacing()
{
    const unsigned int revision = Priston::Render::GraphicsSettingsRevision();
    if(revision == impl_->pacedRevision)
        return;
    impl_->pacedRevision = revision;
    // VSync that the driver refused still presents at the display rate.
    const bool refused = Priston::Render::CurrentGraphicsSettings().vsync && impl_->Modern().SwapInterval() == 0;
    Priston::Render::SetPresentationPacingRate(refused ? Priston::Platform::DisplayRefreshRate(impl_->window) : 0);
}

void RenderDevice::ClearViewport(Priston::Render::ClearTarget target)
{
    if(!IsDevice())
        return;
    if(target == Priston::Render::ClearTarget::ColorAndDepth)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!impl_->frameActive)
        {
            if(!impl_->Modern().BeginFrame(impl_->width, impl_->height, clear))
                return;
            impl_->frameActive = true;
            UpdatePresentationPacing();
        }
        else
        {
            if(!impl_->Modern().ClearScene(impl_->width, impl_->height, clear))
                return;
        }
        impl_->legacyUi.Clear();
    }
    else if(target == Priston::Render::ClearTarget::Depth)
    {
        if(!EnsureFrame()) return;
        impl_->Modern().ClearDepth();
    }
}

void RenderDevice::BeginScene()
{
    if(!IsDevice())
        return;
    if(!impl_->frameActive)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!impl_->Modern().BeginFrame(impl_->width, impl_->height, clear))
            return;
        impl_->frameActive = true;
    }
    impl_->sceneActive = true;
}

void RenderDevice::EndScene() { impl_->sceneActive = false; }

void RenderDevice::CompleteWorld()
{
    if(impl_->initialized && impl_->frameActive)
        impl_->Modern().CompleteWorld();
}

void RenderDevice::DrawRain(const Priston::Render::RainFrame& rain, const POINT3D& camera, const POINT3D& cameraAngle)
{
    if(!impl_->initialized || !impl_->frameActive)
        return;
    const Priston::Render::StageShaderConstants constants = BuildSceneConstants(camera, cameraAngle);
    // The drops' boxes stand ahead of the eye along its level facing.
    const POINT3D forward = RotateLocation(0, 0, fONE, 0, cameraAngle.y, 0);
    const float length = std::max(std::hypot(static_cast<float>(forward.x), static_cast<float>(forward.z)), 1.0f);
    const float centre[3] = {
        constants.cameraPosition[0] + Priston::Render::kRainVolumeAhead * static_cast<float>(forward.x) / length,
        constants.cameraPosition[1],
        constants.cameraPosition[2] + Priston::Render::kRainVolumeAhead * static_cast<float>(forward.z) / length};
    impl_->Modern().DrawRain(rain, constants.worldViewProjection, constants.cameraPosition, centre,
        0.5f / std::tan(kSceneFieldOfView * 0.5f), impl_->width, impl_->height);
}

void RenderDevice::SetEnvironmentLightingFrame(
    const Priston::Render::EnvironmentLightingFrame* frame)
{
    if(impl_)
        impl_->Modern().SetEnvironmentLightingFrame(frame);
}

void RenderDevice::SetDirectionalShadowFrame(
    const Priston::Render::DirectionalShadowFrame* frame)
{
    if(impl_->initialized)
        impl_->Modern().SetDirectionalShadowFrame(frame);
}

void RenderDevice::SetPointShadowFocus(const POINT3D* focus)
{
    if(impl_->initialized)
        impl_->Modern().SetPointShadowFocus(focus);
}

void RenderDevice::SetViewFocus(const POINT3D* focus)
{
    bridge.viewFocusValid = focus != nullptr;
    if(focus)
        bridge.viewFocus = *focus;
    if(impl_->initialized)
        impl_->Modern().SetViewFocus(focus);
}

bool RenderDevice::DirectionalShadowsActive() const
{
    return impl_->initialized && impl_->Modern().DirectionalShadowsActive();
}

bool RenderDevice::DirectionalShadowsReady() const
{
    return impl_->initialized && impl_->Modern().DirectionalShadowsReady();
}

void RenderDevice::FlushUi()
{
    if(!impl_->initialized)
        return;
    if(!impl_->frameActive)
        BeginScene();
    impl_->Modern().SubmitUi(&impl_->legacyUi);
    impl_->legacyUi.Clear();
    impl_->Modern().FlushUi(impl_->width, impl_->height);
}

float RenderDevice::TestDepthVisibility(std::uintptr_t key, float centerX,
	float centerY, float depth)
{
	if(!impl_->initialized || impl_->width <= 0 || impl_->height <= 0)
		return 1.0f;
	if(!impl_->frameActive)
		BeginScene();
	return impl_->Modern().TestDepthVisibility(static_cast<std::uint64_t>(key),
		centerX, centerY, depth, impl_->width, impl_->height);
}

void RenderDevice::SetSceneScissor(bool enabled, int left, int top, int right, int bottom)
{
	if(!impl_->initialized)
		return;
	impl_->Modern().SetScissorRect(enabled, left, top, right, bottom);
}

int RenderDevice::GetWindowMode() const { return impl_->windowMode; }
void RenderDevice::SetWindowMode(int mode) { impl_->windowMode = mode; }
int RenderDevice::GetTextureBPP() const { return 32; }
Priston::Render::RenderDiagnostics RenderDevice::GetRenderDiagnostics() const
{
    auto diagnostics = impl_->Modern().Diagnostics();
    diagnostics.frameRateLimit = Priston::Render::CurrentPresentationSettings().pacingRate;
    diagnostics.textLabelsCached = impl_->textLabels.size();
    diagnostics.textLabelsRasterized = impl_->textLabelsRasterized;
    return diagnostics;
}

void RenderDevice::SetRenderDiagnosticsEnabled(bool enabled)
{
    impl_->Modern().SetDiagnosticsEnabled(enabled);
}

int RenderDevice::GetScreenWidth() const { return impl_->width; }
int RenderDevice::GetScreenHeight() const { return impl_->height; }

bool RenderDevice::PreloadStage(Priston::World::Stage &stage, bool wait)
{
    if (!impl_->initialized || !stage.Model()) return false;
    try
    {
        auto &entry = bridge.stages[&stage];
        if (!entry) entry = std::make_unique<BridgeState::StageEntry>();
        const auto preload = [&] {
            bool ready = impl_->Modern().PreloadAssetTextures(*stage.Model(), stage.Directory(), entry.get());
            for (const auto &object : stage.Objects().Objects())
            {
                auto &prop = bridge.stageObjects[object.get()];
                if (!prop) prop = std::make_unique<BridgeState::StageObjectEntry>();
                if (!impl_->Modern().PreloadAssetTextures(*object->Model(), object->Directory(), prop.get())) ready = false;
            }
            return ready;
        };
        if (preload()) return true;
        if (!wait) return false;
        // Loading waits for the stage's prepared textures instead of letting them pop in.
        impl_->Modern().FinishAssetTextures();
        return preload();
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Stage preload failed: %s", error.what());
        return false;
    }
}

bool RenderDevice::PreloadTexture(const Priston::Render::TextureReference* texture)
{
    return impl_->initialized && impl_->Modern().PreloadTexture(texture, texture);
}

void RenderDevice::ReloadTextures()
{
    if(impl_->initialized)
        impl_->Modern().ReloadTextures();
}

std::size_t RenderDevice::ResidentTextureBytes() const
{
    return impl_->initialized ? impl_->Modern().ResidentTextureBytes() : 0;
}

int RenderDevice::LoadUiTexture(const char* path)
{
    if(!impl_->initialized || !path || !path[0])
        return -1;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    return impl_->Modern().LoadUiTexture(normalized.c_str());
}

int RenderDevice::CreateUiTexture(const char* key, const unsigned char* rgba,
    int width, int height)
{
    if(!impl_->initialized || !key || !key[0] || !rgba || width <= 0 || height <= 0)
        return -1;
    return impl_->Modern().CreateUiTexture(key, rgba, width, height);
}

void RenderDevice::AddUiQuad(int textureId, float x, float y, float width, float height,
    float u0, float v0, float u1, float v1, DWORD color, float additive)
{
    if(!impl_->initialized || width <= 0.0f || height <= 0.0f)
        return;
    impl_->legacyUi.Add(textureId, {x, y, width, height}, u0, v0, u1, v1,
        color, additive);
}

void RenderDevice::ConfigurePostEffects(bool motionBlur, DWORD motionAlpha,
    bool brightContrast, DWORD brightContrastAlpha)
{
    if(impl_->initialized)
        impl_->Modern().ConfigurePostEffects(motionBlur, motionAlpha, brightContrast, brightContrastAlpha);
}

UiImageHandle LoadUiImage(const char* filename)
{
    if(!filename || !filename[0])
        return nullptr;
    auto* surface = new UiImage(0, 0, filename);
    if(surface->Width() <= 0 || surface->Height() <= 0)
    {
        delete surface;
        Log::getInstance()->output(LOG_ERROR, "Offscreen image load failed: %s", filename);
        return nullptr;
    }
    return surface;
}


Priston::Render::ModernRenderSystem* Priston::Render::GetModernRenderSystem()
{
    return Renderer();
}

void Priston::Render::SetLegacyTextColor(DWORD color)
{
    legacyTextColor = color;
#ifndef _WIN32
    std::lock_guard<std::mutex> lock(gdiMutex);
    for(PortableDc* context : contexts)
        context->color = color;
#endif
}

#ifndef _WIN32
HFONT CreateFont(int height, int, int, int, int weight, DWORD, DWORD, DWORD,
    DWORD, DWORD, DWORD, DWORD, DWORD, const char* faceName)
{
    FT_Library library = FontLibrary();
    if(!library)
        return nullptr;
    const std::string path = FindFontPath(faceName, weight);
    if(path.empty())
        return nullptr;
    auto* font = new PortableFont;
    font->pixelHeight = std::max(1, std::abs(height));
    if(FT_New_Face(library, path.c_str(), 0, &font->face) != 0 ||
       FT_Set_Pixel_Sizes(font->face, 0, static_cast<FT_UInt>(font->pixelHeight)) != 0)
    {
        if(font->face)
            FT_Done_Face(font->face);
        delete font;
        return nullptr;
    }
    font->ascent = static_cast<int>(font->face->size->metrics.ascender >> 6);
    font->descent = static_cast<int>(-(font->face->size->metrics.descender >> 6));
    font->lineHeight = std::max(1, static_cast<int>(font->face->size->metrics.height >> 6));
    font->textureKey = "font:" + std::to_string(reinterpret_cast<std::uintptr_t>(font));
    if(!BuildAtlas(font))
    {
        FT_Done_Face(font->face);
        delete font;
        return nullptr;
    }
    std::lock_guard<std::mutex> lock(gdiMutex);
    fonts.insert(font);
    return static_cast<HFONT>(font);
}

BOOL DeleteObject(HGDIOBJ object)
{
    PortableFont* font = nullptr;
    if(!IsFont(object, &font))
        return FALSE;
    {
        std::lock_guard<std::mutex> lock(gdiMutex);
        fonts.erase(font);
    }
    FT_Done_Face(font->face);
    delete font;
    return TRUE;
}

HGDIOBJ SelectObject(HDC handle, HGDIOBJ object)
{
    PortableDc* context = nullptr;
    PortableFont* font = nullptr;
    if(!IsDc(handle, &context) || !IsFont(object, &font))
        return nullptr;
    HGDIOBJ previous = static_cast<HGDIOBJ>(context->font);
    context->font = font;
    return previous;
}

int SetBkMode(HDC handle, int mode)
{
    PortableDc* context = nullptr;
    if(!IsDc(handle, &context))
        return 0;
    const int previous = context->backgroundMode;
    context->backgroundMode = mode;
    return previous;
}

COLORREF SetTextColor(HDC handle, COLORREF color)
{
    PortableDc* context = nullptr;
    if(IsDc(handle, &context))
    {
        const COLORREF previous = context->color;
        context->color = color;
        return previous;
    }
    return 0;
}

BOOL TextOut(HDC handle, int x, int y, const char* text, int count)
{
    PortableDc* context = nullptr;
    if(!IsDc(handle, &context) || !text)
        return FALSE;
    PortableFont* font = context->font ? context->font : DefaultFont();
    if(!font || !BuildAtlas(font))
        return FALSE;
    if(count < 0)
        count = static_cast<int>(std::strlen(text));
    if(context->screen)
    {
        if(!EnsureFrame()) return FALSE;
        const int texture = EnsureFontTexture(font);
        if(texture < 0 || !bridge.drawList)
            return FALSE;
        int pen = x;
        const int baseline = y + font->ascent;
        const DWORD color = ColorRefToRgba(context->color);
        for(int index = 0; index < count && text[index]; ++index)
        {
            const Glyph& glyph = font->glyphs[static_cast<unsigned char>(text[index])];
            if(glyph.width > 0 && glyph.height > 0)
            {
                bridge.drawList->Add(texture,
                    {static_cast<float>(pen + glyph.bearingX), static_cast<float>(baseline - glyph.bearingY),
                     static_cast<float>(glyph.width), static_cast<float>(glyph.height)},
                    static_cast<float>(glyph.x) / font->atlasWidth,
                    static_cast<float>(glyph.y) / font->atlasHeight,
                    static_cast<float>(glyph.x + glyph.width) / font->atlasWidth,
                    static_cast<float>(glyph.y + glyph.height) / font->atlasHeight,
                    color);
            }
            pen += glyph.advance;
        }
        return TRUE;
    }

    int pen = x;
    const int baseline = y + font->ascent;
    for(int index = 0; index < count && text[index]; ++index)
    {
        const Glyph& glyph = font->glyphs[static_cast<unsigned char>(text[index])];
        BlendGlyph(context, font, glyph, pen + glyph.bearingX, baseline - glyph.bearingY);
        pen += glyph.advance;
    }
    return TRUE;
}

int DrawText(HDC handle, const char* text, int count, RECT* rectangle, UINT format)
{
    if(!rectangle || !text)
        return 0;
    PortableDc* context = nullptr;
    if(!IsDc(handle, &context))
        return 0;
    PortableFont* font = context->font ? context->font : DefaultFont();
    if(!font)
        return 0;
    if(count < 0)
        count = static_cast<int>(std::strlen(text));
    const int width = TextWidth(font, text, count);
    int x = rectangle->left;
    if(format & DT_RIGHT)
        x = rectangle->right - width;
    else if(format & DT_CENTER)
        x = rectangle->left + ((rectangle->right - rectangle->left) - width) / 2;
    return TextOut(handle, x, rectangle->top, text, count) ? font->lineHeight : 0;
}

BOOL GetTextExtentPoint(HDC handle, const char* text, int count, SIZE* size)
{
    if(!size || !text)
        return FALSE;
    PortableDc* context = nullptr;
    if(!IsDc(handle, &context))
        return FALSE;
    PortableFont* font = context->font ? context->font : DefaultFont();
    if(!font)
        return FALSE;
    size->cx = TextWidth(font, text, count);
    size->cy = font->lineHeight;
    return TRUE;
}

BOOL GetTextMetrics(HDC handle, TEXTMETRIC* metrics)
{
    if(!metrics)
        return FALSE;
    PortableDc* context = nullptr;
    if(!IsDc(handle, &context))
        return FALSE;
    PortableFont* font = context->font ? context->font : DefaultFont();
    if(!font)
        return FALSE;
    std::memset(metrics, 0, sizeof(*metrics));
    metrics->tmHeight = font->lineHeight;
    metrics->tmAscent = font->ascent;
    metrics->tmDescent = font->descent;
    metrics->tmAveCharWidth = TextWidth(font, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52) / 52;
    metrics->tmMaxCharWidth = font->pixelHeight;
    metrics->tmWeight = static_cast<LONG>(font->face->style_flags & FT_STYLE_FLAG_BOLD ? 700 : 400);
    metrics->tmFirstChar = 32;
    metrics->tmLastChar = 126;
    metrics->tmDefaultChar = '?';
    metrics->tmBreakChar = ' ';
    return TRUE;
}
#endif
