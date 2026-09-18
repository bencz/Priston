#include "compat/render/GameRenderDevice.h"

#include "core/diagnostics/Log.h"
#include "assets/textures/ImageDecode.h"
#include "render/scene/RenderMath.h"
#include "render/scene/RenderSystem.h"
#include "presentation/ui/UiDrawList.h"
#include "presentation/PresentationSettings.h"
#include "smLib3d/smd3d.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <string>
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
int DrawLegacyObject(smOBJ3D* object, const POINT3D* camera, const POINT3D* cameraAngle);
int DrawModernPattern(smPAT3D* pattern, const POINT3D* camera,
    const POINT3D* cameraAngle, smPAT3D* talkPattern, SMotionStEndInfo* frameInfo,
    const Priston::Render::PatternObjectSelection* selection = nullptr);
int DrawModernStage(smSTAGE3D* stage, const POINT3D& camera,
	const POINT3D& cameraAngle, bool drawObjects, const smEMATRIX* cameraMatrix = nullptr);
int DrawStageObject(smSTAGE_OBJ3D* object, const POINT3D* camera,
    const POINT3D* cameraAngle, DWORD renderTime);
Priston::Render::ModernActorResources* PrepareStageObjectResources(
	smSTAGE_OBJ3D* object, DWORD renderTime);
}

int smOBJ3D::RenderD3D(POINT3D* camera, POINT3D* angle)
{
    return DrawLegacyObject(this, camera, angle);
}

int smPAT3D::RenderD3D(POINT3D* camera, POINT3D* angle,
    smPAT3D* talkPattern, SMotionStEndInfo* frameInfo)
{
    return DrawModernPattern(this, camera, angle, talkPattern, frameInfo);
}

int smPAT3D::RenderD3D(POINT3D* camera, POINT3D* angle,
    SMotionStEndInfo* frameInfo)
{
    return DrawModernPattern(this, camera, angle, nullptr, frameInfo);
}

namespace
{
int DrawSelectedPatternObjects(smPAT3D* pattern, POINT3D* camera, POINT3D* angle,
    char** nodeNames, int nodeCount, smPAT3D* talkPattern, SMotionStEndInfo* frameInfo)
{
    if(!pattern || !camera || !angle || !nodeNames || nodeCount <= 0)
        return FALSE;

    Priston::Render::PatternObjectSelection selection;
    for(int nameIndex = 0; nameIndex < nodeCount; ++nameIndex)
    {
        if(!nodeNames[nameIndex])
            continue;
        for(int objectIndex = 0; objectIndex < pattern->nObj3d; ++objectIndex)
        {
            smOBJ3D* object = pattern->obj3d[objectIndex];
            if(object && lstrcmpi(nodeNames[nameIndex], object->NodeName) == 0)
                selection.Add(objectIndex);
        }
    }
    if(selection.Empty())
        return FALSE;

    return DrawModernPattern(pattern, camera, angle, talkPattern, frameInfo, &selection);
}
}

int smPAT3D::ChoiseRenderD3D(POINT3D* camera, POINT3D* angle,
    char** nodeNames, int nodeCount, smPAT3D* talkPattern, SMotionStEndInfo* frameInfo)
{
    return DrawSelectedPatternObjects(this, camera, angle, nodeNames, nodeCount,
        talkPattern, frameInfo);
}

int smPAT3D::ChoiseRenderD3D(POINT3D* camera, POINT3D* angle,
    char** nodeNames, int nodeCount, SMotionStEndInfo* frameInfo)
{
    return DrawSelectedPatternObjects(this, camera, angle, nodeNames, nodeCount,
        nullptr, frameInfo);
}

int smSTAGE3D::DrawStage(int x, int y, int z, int angX, int angY, int angZ,
	smEMATRIX* cameraMatrix)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
	return DrawModernStage(this, camera, angle, true, cameraMatrix);
}

int smSTAGE3D::DrawStage2(int x, int y, int z, int angX, int angY, int angZ,
	smEMATRIX* cameraMatrix)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
	return DrawModernStage(this, camera, angle, false, cameraMatrix);
}

int smSTAGE3D::DrawOpeningStage(int x, int y, int z, int angX, int angY,
    int angZ, int frameStep)
{
    const POINT3D camera = {x, y, z};
    const POINT3D angle = {angX, angY, angZ};
    if(!DrawModernStage(this, camera, angle, false))
        return FALSE;

    if(StageObject)
    {
        StageObject->Camera = camera;
        StageObject->CameraAngle = angle;
        for(int index = 0; index < StageObject->nObj; ++index)
        {
            smSTAGE_OBJ3D& object = StageObject->mObj[index];
            if(!object.Pattern)
                continue;
            const int maxFrame = object.Pattern->TmParent
                ? object.Pattern->TmParent->MaxFrame : object.Pattern->MaxFrame;
            object.Pattern->Frame = maxFrame > 0
                ? std::min(frameStep, maxFrame - 1) : frameStep;
            DrawStageObject(&object, &camera, &angle,
                static_cast<DWORD>(GetCurrentTime()));
            object.sum = StageObject->SumCnt;
        }
        ++StageObject->SumCnt;
    }
    return TRUE;
}

namespace
{
constexpr DWORD kWhite = 0xffffffffu;

struct BridgeState
{
    struct PatternResourceKey
    {
        smPAT3D* pattern = nullptr;
        Priston::Render::PatternObjectSelection selection{};

        bool operator==(const PatternResourceKey& other) const
        {
            return pattern == other.pattern && selection == other.selection;
        }
    };
    struct PatternResourceKeyHash
    {
        std::size_t operator()(const PatternResourceKey& key) const
        {
            std::size_t hash = std::hash<smPAT3D*>{}(key.pattern);
            hash ^= std::hash<std::uint64_t>{}(key.selection.words[0]) +
                0x9e3779b97f4a7c15ull + (hash << 6u) + (hash >> 2u);
            hash ^= std::hash<std::uint64_t>{}(key.selection.words[1]) +
                0x9e3779b97f4a7c15ull + (hash << 6u) + (hash >> 2u);
            return hash;
        }
    };

    Priston::Render::ModernRenderSystem* modern = nullptr;
    Priston::Render::UiDrawList* drawList = nullptr;
    RenderDevice* owner = nullptr;
    std::uint64_t generation = 0;
    std::unordered_map<smSTAGE_OBJ3D*, std::unique_ptr<Priston::Render::ModernActorResources>> stageObjects;
    std::unordered_map<PatternResourceKey,
        std::unique_ptr<Priston::Render::ModernActorResources>,
        PatternResourceKeyHash> patterns;
    struct StageEntry
    {
        Priston::Render::StageMesh mesh;
        Priston::Render::ModernStageResources resources;
        const smSTAGE_VERTEX* vertices = nullptr;
        const smSTAGE_FACE* faces = nullptr;
        int vertexCount = 0;
        int faceCount = 0;
    };
    std::unordered_map<smSTAGE3D*, std::unique_ptr<StageEntry>> stages;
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
std::atomic<std::uint64_t> nextSurfaceId{1};

bool PreloadSharedTexture(const smTEXTUREHANDLE* texture)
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

void EnsureFrame()
{
    if(bridge.owner)
        bridge.owner->BeginScene();
}

void ReleaseStageObjectResources(smSTAGE_OBJ3D* object)
{
    const auto found = bridge.stageObjects.find(object);
    if(found == bridge.stageObjects.end())
        return;
    found->second->Shutdown();
    bridge.stageObjects.erase(found);
}

void ClearStageObjectResources()
{
    for(auto& resource : bridge.stageObjects)
        resource.second->Shutdown();
    bridge.stageObjects.clear();
}

void ReleasePatternResources(smPAT3D* pattern)
{
    for(auto it = bridge.patterns.begin(); it != bridge.patterns.end();)
    {
        if(it->first.pattern != pattern)
        {
            ++it;
            continue;
        }
        it->second->Shutdown();
        it = bridge.patterns.erase(it);
    }
}

void ReleaseStageResources(smSTAGE3D* stage)
{
    const auto found = bridge.stages.find(stage);
    if(found == bridge.stages.end())
        return;
    found->second->resources.Shutdown();
    bridge.stages.erase(found);
}

void ClearWorldResources()
{
    for(auto& resource : bridge.patterns)
        resource.second->Shutdown();
    bridge.patterns.clear();
    for(auto& resource : bridge.stages)
        resource.second->resources.Shutdown();
    bridge.stages.clear();
}

Priston::Render::StageShaderConstants BuildSceneConstants(
	const POINT3D& camera, const POINT3D& cameraAngle,
	const smEMATRIX* cameraMatrix = nullptr)
{
	// The former 4000-unit projection clipped large backdrop meshes and wide
	// views. World visibility remains controlled by the scene's own culling.
	constexpr float farPlane = Priston::Render::kSceneFarPlane;
    GetMoveLocation(0, 0, fONE, cameraAngle.x, cameraAngle.y, cameraAngle.z);
    const POINT3D target = {
        camera.x + GeoResult_X,
        camera.y + GeoResult_Y,
        camera.z + GeoResult_Z
    };

    Priston::Render::StageShaderConstants constants{};
    constexpr float kPi = 3.14159265358979323846f;
	const int width = bridge.owner->GetScreenWidth();
	const int height = bridge.owner->GetScreenHeight();
	const int projectionMode = cameraMatrix ? 2 : (smRender.CameraPosiMask ? 1 : 0);
	smMATRIX projectionCamera{};
	if(cameraMatrix)
	{
		static_assert(sizeof(projectionCamera) == sizeof(*cameraMatrix), "Legacy camera matrix layouts differ");
		std::memcpy(&projectionCamera, cameraMatrix, sizeof(projectionCamera));
	}
	else if(projectionMode == 1)
	{
		projectionCamera = smRender.mCamera;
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
			kPi / 4.4f, 20.0f, farPlane);
	}
	else if(projectionMode == 1)
	{
		Priston::Render::BuildWorldViewProjectionFromLegacyCamera(
			constants.worldViewProjection, camera, projectionCamera,
			static_cast<float>(1 << (FLOATNS + 3)), width, height,
			kPi / 4.4f, 20.0f, farPlane);
	}
	else
	{
		Priston::Render::BuildWorldViewProjection(constants.worldViewProjection,
			camera, target, width, height,
			kPi / 4.4f, 20.0f, farPlane);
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
	constants.colorAdjustment[0] = static_cast<float>(smRender.Color_R);
	constants.colorAdjustment[1] = static_cast<float>(smRender.Color_G);
	constants.colorAdjustment[2] = static_cast<float>(smRender.Color_B);
	constants.colorAdjustment[3] = static_cast<float>(smRender.Color_A);

	const DWORD fogPacked = bridge.owner->GetRenderState(D3DRENDERSTATE_FOGCOLOR, smRender.m_dwFogColor);
	constants.fogColor[0] = static_cast<float>((fogPacked >> 16u) & 0xffu) * kByteScale;
	constants.fogColor[1] = static_cast<float>((fogPacked >> 8u) & 0xffu) * kByteScale;
	constants.fogColor[2] = static_cast<float>(fogPacked & 0xffu) * kByteScale;
	constants.fogColor[3] = static_cast<float>((fogPacked >> 24u) & 0xffu) * kByteScale;
	const bool fogEnabled = bridge.owner->GetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE) != FALSE &&
		bridge.owner->GetRenderState(D3DRENDERSTATE_FOGTABLEMODE, 0u) == D3DFOG_LINEAR;
	const float fogStart = smRender.m_fFogStNum;
	const float fogEnd = smRender.m_fFogEndNum;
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
	constants.alphaRef = static_cast<float>(std::min<DWORD>(smRender.AlphaTestDepth, 255u)) * kByteScale;
    return constants;
}

const Priston::Render::FramePointLights& CaptureFramePointLights()
{
	const bool includeObjectLights = smRender.bApplyRendObjLight != FALSE;
	BridgeState::FrameLightCache &cache = bridge.frameLightCache[includeObjectLights ? 1 : 0];
	const std::uint64_t revision = smRender.LightStateRevision();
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
		}
	};

	append(smRender.smRendLight, smRender.nRendLight);
	if(includeObjectLights)
		append(smRender.smRendObjLight, smRender.nRendObjLight);
	cache.revision = revision;
	return cache.lights;
}

int DrawModernPattern(smPAT3D* pattern, const POINT3D* camera,
    const POINT3D* cameraAngle, smPAT3D* talkPattern, SMotionStEndInfo* frameInfo,
    const Priston::Render::PatternObjectSelection* requestedSelection)
{
    if(!pattern || !camera || !cameraAngle || !bridge.modern || !bridge.owner)
        return FALSE;

    EnsureFrame();
    const Priston::Render::PatternObjectSelection selection = requestedSelection
        ? *requestedSelection : Priston::Render::SelectAllPatternObjects(*pattern);
    const BridgeState::PatternResourceKey key{pattern, selection};
    auto found = bridge.patterns.find(key);
    if(found == bridge.patterns.end())
        found = bridge.patterns.emplace(key,
            std::make_unique<Priston::Render::ModernActorResources>()).first;

    const DWORD renderTime = static_cast<DWORD>(GetCurrentTime());
    Priston::Render::ModernActorResources& resource = *found->second;
    POINT3D lightDirection{};
    smGetRendLightVect(&lightDirection);
    const float renderScale = smRender.ObjectVertexScale
        ? static_cast<float>(smRender.ObjectVertexScale) / static_cast<float>(fONE)
        : 1.0f;
    if(!bridge.modern->UpdateActorResources(resource, *pattern, selection, pattern->Posi,
        pattern->Angle, lightDirection, renderScale, frameInfo, talkPattern, renderTime))
        return FALSE;

    bool backdrop = !selection.Empty();
    for(int index = 0; index < pattern->nObj3d; ++index)
    {
        if(!selection.Contains(index))
            continue;
        const smOBJ3D* object = pattern->obj3d[index];
        if(!object || object->ColorEffect != FALSE)
            backdrop = false;
    }
    auto constants = BuildSceneConstants(*camera, *cameraAngle);
    // The same models also disable distance-colour clipping in the legacy path.
    if(backdrop)
        constants.colorClipParameters[0] = 0.0f;
    const auto &frameLights = CaptureFramePointLights();
    const float worldAnchor[3] = {
        static_cast<float>(pattern->Posi.x) / static_cast<float>(fONE),
        static_cast<float>(pattern->Posi.y) / static_cast<float>(fONE),
        static_cast<float>(pattern->Posi.z) / static_cast<float>(fONE)
    };
    const bool depthWriteEnabled = bridge.owner->GetRenderState(
        D3DRENDERSTATE_ZWRITEENABLE, TRUE) != FALSE;
    bridge.modern->DrawMesh(resource, constants, frameLights, worldAnchor,
        renderTime, depthWriteEnabled, backdrop);
    return TRUE;
}

int DrawLegacyObject(smOBJ3D* object, const POINT3D* camera, const POINT3D* cameraAngle)
{
    if(!object || !camera || !cameraAngle || object->nVertex <= 0 || object->nFace <= 0)
        return FALSE;

    const int x = (object->Posi.x - camera->x) >> FLOATNS;
    const int y = (object->Posi.y - camera->y) >> FLOATNS;
    const int z = (object->Posi.z - camera->z) >> FLOATNS;
    if(object->TestRotate(x, y, z, &object->Angle, const_cast<POINT3D*>(cameraAngle)) != TRUE)
        return FALSE;

    if(smObjFixPos)
        object->CameraPosi = *camera;
    else
        object->CameraPosi = {camera->x - object->Posi.x,
            camera->y - object->Posi.y, camera->z - object->Posi.z};

    std::vector<smVERTEX> transformed(static_cast<std::size_t>(object->nVertex));
    if(!object->WorldForm(transformed.data(), object->nVertex))
        return FALSE;

    smRender.SetCameraPosi(object->CameraPosi.x, object->CameraPosi.y,
        object->CameraPosi.z, cameraAngle->x, cameraAngle->y, cameraAngle->z);
    smRender.Init();
    for(int index = 0; index < object->nVertex; ++index)
        smRender.AddObjectVertex(&transformed[index], object->HasNormalEndpoints() ? OBJ_HEAD_TYPE_NEW_NORMAL : 0);
    for(int index = 0; index < object->nFace; ++index)
        smRender.AddObjectFace(&object->Face[index]);
    smRender.SetClipStates(object->ClipStates);
    smRender.ClipRendFace();
    smRender.GeomVertex2D(object->ColorEffect);
    smRender.RenderD3D();
    return TRUE;
}

int DrawModernStage(smSTAGE3D* stage, const POINT3D& camera,
	const POINT3D& cameraAngle, bool drawObjects, const smEMATRIX* cameraMatrix)
{
    if(!stage || !stage->Head || !stage->Vertex || !stage->Face ||
       !bridge.modern || !bridge.owner)
        return FALSE;

    constexpr int kStageRectLimit = 30 * 64 * fONE;
    if(camera.z < stage->StageMapRect.top - kStageRectLimit ||
       camera.z > stage->StageMapRect.bottom + kStageRectLimit ||
       camera.x < stage->StageMapRect.left - kStageRectLimit ||
       camera.x > stage->StageMapRect.right + kStageRectLimit)
        return FALSE;

    EnsureFrame();
    auto found = bridge.stages.find(stage);
    if(found == bridge.stages.end())
        found = bridge.stages.emplace(stage, std::make_unique<BridgeState::StageEntry>()).first;
    BridgeState::StageEntry& entry = *found->second;
    if(entry.vertices != stage->Vertex || entry.faces != stage->Face ||
       entry.vertexCount != stage->nVertex || entry.faceCount != stage->nFace)
    {
        entry.resources.Shutdown();
        entry.mesh.Clear();
        if(!entry.mesh.BuildFromStage(*stage) ||
           !bridge.modern->UploadStageResources(entry.resources, entry.mesh))
            return FALSE;
        entry.vertices = stage->Vertex;
        entry.faces = stage->Face;
        entry.vertexCount = stage->nVertex;
        entry.faceCount = stage->nFace;
    }

    const DWORD renderTime = static_cast<DWORD>(GetCurrentTime());
    if(!bridge.modern->UpdateStageTextures(entry.resources, renderTime))
        return FALSE;
    const auto constants = BuildSceneConstants(camera, cameraAngle, cameraMatrix);
    const auto &frameLights = CaptureFramePointLights();
    const bool depthWriteEnabled = bridge.owner->GetRenderState(
        D3DRENDERSTATE_ZWRITEENABLE, TRUE) != FALSE;
    bridge.modern->DrawMesh(entry.resources, constants, frameLights,
        renderTime, depthWriteEnabled);

    ++stage->SumCount;
    if(drawObjects && stage->StageObject)
    {
		const int visibleGeneration = stage->StageObject->SumCnt;
        stage->StageObject->Draw(camera.x, camera.y, camera.z,
            cameraAngle.x, cameraAngle.y, cameraAngle.z);

		// Camera-cell visibility is insufficient for shadow casters: a building
		// may leave the screen while its shadow still crosses the visible ground.
		// Retain nearby off-camera stage objects for the light pass and let the
		// cascade frustum reject their batches. The radius covers the play view plus
		// long building shadows without updating every object in a loaded map.
		constexpr std::int64_t kOffCameraShadowRadius = 2800LL * fONE;
		const std::int64_t radiusSquared =
			kOffCameraShadowRadius * kOffCameraShadowRadius;
		for(int index = 0; index < stage->StageObject->nObj; ++index)
		{
			smSTAGE_OBJ3D &object = stage->StageObject->mObj[index];
			if(!object.Pattern || object.sum == visibleGeneration)
				continue;
			const std::int64_t dx = static_cast<std::int64_t>(object.Posi.x) - camera.x;
			const std::int64_t dz = static_cast<std::int64_t>(object.Posi.z) - camera.z;
			if(dx * dx + dz * dz > radiusSquared)
				continue;
			smAdvanceStageObjectFrame(&object, renderTime);
			Priston::Render::ModernActorResources *resource =
				PrepareStageObjectResources(&object, renderTime);
			if(!resource)
				continue;
			const float worldAnchor[3] = {
				static_cast<float>(object.Posi.x) / static_cast<float>(fONE),
				static_cast<float>(object.Posi.y) / static_cast<float>(fONE),
				static_cast<float>(object.Posi.z) / static_cast<float>(fONE)};
			bridge.modern->CaptureActorShadow(*resource, worldAnchor, renderTime,
				constants.alphaRef);
		}
    }
    return TRUE;
}

Priston::Render::ModernActorResources* PrepareStageObjectResources(
	smSTAGE_OBJ3D* object, DWORD renderTime)
{
	if(!object || !object->Pattern || !bridge.modern || !bridge.owner)
		return nullptr;
	auto found = bridge.stageObjects.find(object);
	if(found == bridge.stageObjects.end())
	{
		auto inserted = bridge.stageObjects.emplace(
			object, std::make_unique<Priston::Render::ModernActorResources>());
		found = inserted.first;
	}
	Priston::Render::ModernActorResources& resource = *found->second;
	POINT3D lightDirection{};
	smGetRendLightVect(&lightDirection);
	const float renderScale = smRender.ObjectVertexScale
		? static_cast<float>(smRender.ObjectVertexScale) / static_cast<float>(fONE)
		: 1.0f;
	if(!bridge.modern->UpdateStageObjectResources(resource, *object,
		lightDirection, renderScale, renderTime))
		return nullptr;
	return &resource;
}

int DrawStageObject(smSTAGE_OBJ3D* object, const POINT3D* camera,
    const POINT3D* cameraAngle, DWORD renderTime)
{
    if(!object || !object->Pattern || !camera || !cameraAngle ||
       !bridge.modern || !bridge.owner)
    {
        return FALSE;
    }

	EnsureFrame();
	Priston::Render::ModernActorResources *resource =
		PrepareStageObjectResources(object, renderTime);
	if(!resource)
		return FALSE;

    auto constants = BuildSceneConstants(*camera, *cameraAngle);
    const auto &frameLights = CaptureFramePointLights();
    const float worldAnchor[3] = {
        static_cast<float>(object->Posi.x) / static_cast<float>(fONE),
        static_cast<float>(object->Posi.y) / static_cast<float>(fONE),
        static_cast<float>(object->Posi.z) / static_cast<float>(fONE)
    };
    const bool depthWriteEnabled = bridge.owner->GetRenderState(
        D3DRENDERSTATE_ZWRITEENABLE, TRUE) != FALSE;
	bridge.modern->DrawMesh(*resource, constants, frameLights, worldAnchor,
        renderTime, depthWriteEnabled);
    return TRUE;
}
}

struct GameSurface::Impl
{
    Kind kind;
    int width;
    int height;
    std::string sourcePath;
    std::vector<unsigned char> rgba;
    bool lost = false;
    bool locked = false;
    // Exposing CPU storage conservatively retains bitmap presentation. Linux
    // screen text otherwise goes straight to the font atlas/draw list.
    bool cpuPixelsExposed = false;
    bool colorKeyEnabled = false;
    DWORD colorKeyLow = 0;
    DWORD colorKeyHigh = 0;
    std::uint64_t revision = 1;
    std::uint64_t uploadedRevision[2] = {};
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

GameSurface::GameSurface(Kind kind, int width, int height, const char* sourcePath) :
    impl_(new Impl)
{
    impl_->kind = kind;
    impl_->width = std::max(width, 0);
    impl_->height = std::max(height, 0);
    impl_->sourcePath = sourcePath ? Priston::Platform::NormalizeAssetPath(sourcePath) : "";
    impl_->textureKey = "surface:" + std::to_string(nextSurfaceId.fetch_add(1, std::memory_order_relaxed));

    if(!impl_->sourcePath.empty())
    {
        Priston::Render::DecodedImage image;
        if(Priston::Render::DecodeImageFile(impl_->sourcePath.c_str(), &image))
        {
            impl_->width = image.width;
            impl_->height = image.height;
            impl_->rgba = std::move(image.rgba);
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

    if(kind == Kind::Image)
    {
        // new_LoadBmpSurfaceOffscreen used black as the source color key for every
        // UI bitmap. Preserve that default while retaining per-surface overrides.
        impl_->colorKeyEnabled = true;
    }
}

GameSurface::~GameSurface()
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

bool GameSurface::Resize(int width, int height)
{
    if(width <= 0 || height <= 0 || impl_->kind == Kind::Image || impl_->locked)
        return false;
    if(width == impl_->width && height == impl_->height)
        return true;

    const std::uint64_t pixels = static_cast<std::uint64_t>(width) *
        static_cast<std::uint64_t>(height);
    if(pixels > std::numeric_limits<std::size_t>::max() / 4u)
        return false;

    std::vector<unsigned char> replacement;
    try
    {
        replacement.assign(static_cast<std::size_t>(pixels) * 4u, 0);
    }
    catch(const std::bad_alloc&)
    {
        return false;
    }

#ifdef _WIN32
    if(impl_->memoryDc)
    {
        if(impl_->oldBitmap)
            SelectObject(impl_->memoryDc, impl_->oldBitmap);
        DeleteDC(impl_->memoryDc);
        impl_->memoryDc = nullptr;
        impl_->oldBitmap = nullptr;
    }
    if(impl_->bitmap)
    {
        DeleteObject(impl_->bitmap);
        impl_->bitmap = nullptr;
    }
    impl_->dibPixels = nullptr;
    // Release the old high-water buffer when the surface dimensions change.
    std::vector<unsigned char>().swap(impl_->gdiUploadPixels);
#endif

    impl_->width = width;
    impl_->height = height;
    impl_->rgba = std::move(replacement);
    impl_->cpuPixelsExposed = false;
    impl_->lost = false;
    impl_->uploadedRevision[0] = impl_->uploadedRevision[1] = 0;
    ++impl_->revision;
    return true;
}

std::uint32_t GameSurface::Release()
{
    delete this;
    return 0;
}

HRESULT GameSurface::SetColorKey(DWORD, const void* colorKey)
{
    impl_->colorKeyEnabled = true;
    if(colorKey)
    {
        const auto* key = static_cast<const DDCOLORKEY*>(colorKey);
        impl_->colorKeyLow = key->dwColorSpaceLowValue & 0x00ffffffu;
        impl_->colorKeyHigh = key->dwColorSpaceHighValue & 0x00ffffffu;
    }
    else
    {
        impl_->colorKeyLow = 0;
        impl_->colorKeyHigh = 0;
    }
    ++impl_->revision;
    return S_OK;
}

HRESULT GameSurface::GetSurfaceDesc(DDSURFACEDESC2* description) const
{
    if(!description)
        return E_INVALIDARG;
    impl_->cpuPixelsExposed = true;
    description->dwSize = sizeof(*description);
    description->dwWidth = static_cast<DWORD>(impl_->width);
    description->dwHeight = static_cast<DWORD>(impl_->height);
    description->lPitch = impl_->width * 4;
    description->lpSurface = impl_->rgba.empty() ? nullptr : impl_->rgba.data();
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
    GameSurface* surface = nullptr;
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
    font->textureId = bridge.modern->CreateUiTexture(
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

HRESULT GameSurface::GetDC(HDC* context)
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
    }
    impl_->gdiTransient = (impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer) &&
        !impl_->cpuPixelsExposed;
    // A name/chat label can occupy a few hundred pixels on a two-million-pixel
    // screen. Clear/copy only the last DC's damage, not the entire screen per label.
    const RECT copyArea = impl_->gdiTransient ? impl_->gdiDirty : FullRectangle(impl_->width, impl_->height);
    for(int y = copyArea.top; y < copyArea.bottom; ++y)
    {
        for(int x = copyArea.left; x < copyArea.right; ++x)
        {
            unsigned char* source = impl_->rgba.data() + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            unsigned char* destination = impl_->dibPixels + (static_cast<std::size_t>(y) * impl_->width + x) * 4u;
            if(impl_->gdiTransient)
                std::memset(source, 0, 4);
            destination[0] = source[2];
            destination[1] = source[1];
            destination[2] = source[0];
            // GDI clears this reserved byte on painted pixels. A sentinel also
            // detects black glyphs, whose RGB matches the transparent background.
            destination[3] = 255;
        }
    }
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
    portable->screen = impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer;
    {
        std::lock_guard<std::mutex> lock(gdiMutex);
        contexts.insert(portable);
    }
    *context = static_cast<HDC>(portable);
#endif
    return S_OK;
}

HRESULT GameSurface::ReleaseDC(HDC context)
{
#ifdef _WIN32
    if(context != impl_->memoryDc || !impl_->dibPixels)
        return E_INVALIDARG;
    GdiFlush(); // Finish batched GDI writes before reading the DIB directly.
    RECT copyArea = FullRectangle(impl_->width, impl_->height);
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
    impl_->gdiDirty = copyArea;
    RECT ink{impl_->width, impl_->height, 0, 0};
    for(int y = copyArea.top; y < copyArea.bottom; ++y)
    {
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
    if((impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer) &&
        bridge.owner && bridge.modern && bridge.drawList)
    {
        ++impl_->revision;
        if(!ValidRectangle(ink))
            return S_OK;
        EnsureFrame();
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
        const std::size_t slot = impl_->nextGdiTexture++;
        if(slot == impl_->gdiTextures.size())
            impl_->gdiTextures.push_back(-1);
        int& texture = impl_->gdiTextures[slot];
        if(texture < 0)
        {
            const std::string key = impl_->textureKey + ":gdi:" + std::to_string(slot);
            texture = bridge.modern->CreateUiTexture(key.c_str(), pixels.data(), width, height);
        }
        else if(!bridge.modern->UpdateUiTexture(texture, pixels.data(), width, height))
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
    const bool atlasOnly = portable->screen && !impl_->cpuPixelsExposed;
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
    if((impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer) && bridge.modern && bridge.drawList)
        return Blt(nullptr, this, nullptr, 0, nullptr);
    return S_OK;
}

HRESULT GameSurface::IsLost() const
{
    if(impl_->lost || ((impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer) && !bridge.modern))
        return DDERR_SURFACELOST;
    return S_OK;
}

HRESULT GameSurface::Restore()
{
    if((impl_->kind == Kind::Primary || impl_->kind == Kind::BackBuffer) && !bridge.modern)
        return DDERR_SURFACELOST;
    impl_->lost = false;
    impl_->uploadedRevision[0] = impl_->uploadedRevision[1] = 0;
    return S_OK;
}

HRESULT GameSurface::Lock(RECT* rectangle, DDSURFACEDESC2* description, DWORD, void*)
{
    if(!description || impl_->locked || impl_->rgba.empty())
        return E_INVALIDARG;
    RECT area = rectangle ? IntersectRectangle(*rectangle, impl_->width, impl_->height)
                          : FullRectangle(impl_->width, impl_->height);
    if(!ValidRectangle(area))
        return E_INVALIDARG;
    impl_->locked = true;
    impl_->cpuPixelsExposed = true;
    description->dwSize = sizeof(*description);
    description->dwWidth = static_cast<DWORD>(area.right - area.left);
    description->dwHeight = static_cast<DWORD>(area.bottom - area.top);
    description->lPitch = impl_->width * 4;
    description->lpSurface = impl_->rgba.data() +
        (static_cast<std::size_t>(area.top) * impl_->width + area.left) * 4u;
    return S_OK;
}

HRESULT GameSurface::Unlock(RECT*)
{
    if(!impl_->locked)
        return E_FAIL;
    impl_->locked = false;
    ++impl_->revision;
    return S_OK;
}

HRESULT GameSurface::Blt(RECT* destination, GameSurface* source, RECT* sourceRect, DWORD flags, DDBLTFX* effects)
{
    RECT targetArea = destination ? *destination : FullRectangle(impl_->width, impl_->height);
    targetArea = IntersectRectangle(targetArea, impl_->width, impl_->height);
    if(!ValidRectangle(targetArea))
        return S_OK;

    if(flags & DDBLT_COLORFILL)
    {
        const DWORD fill = effects ? effects->dwFillColor : 0;
        const unsigned char red = static_cast<unsigned char>(fill & 0xffu);
        const unsigned char green = static_cast<unsigned char>((fill >> 8u) & 0xffu);
        const unsigned char blue = static_cast<unsigned char>((fill >> 16u) & 0xffu);
        if(impl_->kind == Kind::Image || impl_->kind == Kind::Dynamic)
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
        else if(bridge.drawList)
        {
            EnsureFrame();
            bridge.drawList->AddRect(-1,
                {static_cast<float>(targetArea.left), static_cast<float>(targetArea.top),
                 static_cast<float>(targetArea.right - targetArea.left), static_cast<float>(targetArea.bottom - targetArea.top)},
                0xff000000u | (static_cast<DWORD>(blue) << 16u) |
                (static_cast<DWORD>(green) << 8u) | red);
        }
        return S_OK;
    }

    if(!source || source->impl_->rgba.empty())
        return E_INVALIDARG;
    RECT sourceArea = sourceRect ? *sourceRect : FullRectangle(source->impl_->width, source->impl_->height);
    sourceArea = IntersectRectangle(sourceArea, source->impl_->width, source->impl_->height);
    if(!ValidRectangle(sourceArea))
        return E_INVALIDARG;

    if(impl_->kind == Kind::Image || impl_->kind == Kind::Dynamic)
    {
        const int destinationWidth = targetArea.right - targetArea.left;
        const int destinationHeight = targetArea.bottom - targetArea.top;
        const int sourceWidth = sourceArea.right - sourceArea.left;
        const int sourceHeight = sourceArea.bottom - sourceArea.top;
        const bool keyed = (flags & (DDBLT_KEYSRC | DDBLTFAST_SRCCOLORKEY)) != 0 && source->impl_->colorKeyEnabled;
        for(int y = 0; y < destinationHeight; ++y)
        {
            const int sourceY = sourceArea.top + y * sourceHeight / destinationHeight;
            for(int x = 0; x < destinationWidth; ++x)
            {
                const int sourceX = sourceArea.left + x * sourceWidth / destinationWidth;
                const unsigned char* input = source->impl_->rgba.data() +
                    (static_cast<std::size_t>(sourceY) * source->impl_->width + sourceX) * 4u;
                const DWORD rgb = static_cast<DWORD>(input[0]) |
                    (static_cast<DWORD>(input[1]) << 8u) | (static_cast<DWORD>(input[2]) << 16u);
                if(keyed && rgb >= source->impl_->colorKeyLow && rgb <= source->impl_->colorKeyHigh)
                    continue;
                unsigned char* output = impl_->rgba.data() +
                    (static_cast<std::size_t>(targetArea.top + y) * impl_->width + targetArea.left + x) * 4u;
                std::memcpy(output, input, 4);
            }
        }
        ++impl_->revision;
        return S_OK;
    }

    if(!bridge.modern || !bridge.drawList)
        return DDERR_SURFACELOST;
    EnsureFrame();
    const bool keyed = (flags & (DDBLT_KEYSRC | DDBLTFAST_SRCCOLORKEY)) != 0 && source->impl_->colorKeyEnabled;
    const int variant = keyed ? 1 : 0;
    const unsigned char* uploadPixels = source->impl_->rgba.data();
    std::vector<unsigned char> keyedPixels;
    if(keyed)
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
        source->impl_->textureId[variant] = bridge.modern->CreateUiTexture(
            key.c_str(), uploadPixels,
            source->impl_->width, source->impl_->height);
        source->impl_->uploadedRevision[variant] = source->impl_->revision;
    }
    else if(source->impl_->uploadedRevision[variant] != source->impl_->revision)
    {
        if(!bridge.modern->UpdateUiTexture(source->impl_->textureId[variant], uploadPixels,
            source->impl_->width, source->impl_->height))
            return E_FAIL;
        source->impl_->uploadedRevision[variant] = source->impl_->revision;
    }
    if(source->impl_->textureId[variant] < 0)
        return E_FAIL;

    const float inverseWidth = 1.0f / source->impl_->width;
    const float inverseHeight = 1.0f / source->impl_->height;
    bridge.drawList->Add(source->impl_->textureId[variant],
        {static_cast<float>(targetArea.left), static_cast<float>(targetArea.top),
         static_cast<float>(targetArea.right - targetArea.left), static_cast<float>(targetArea.bottom - targetArea.top)},
        sourceArea.left * inverseWidth, sourceArea.top * inverseHeight,
        sourceArea.right * inverseWidth, sourceArea.bottom * inverseHeight, kWhite);
    return S_OK;
}

HRESULT GameSurface::BltFast(DWORD x, DWORD y, GameSurface* source, RECT* sourceRect, DWORD flags)
{
    if(!source)
        return E_INVALIDARG;
    const RECT area = sourceRect ? *sourceRect : FullRectangle(source->impl_->width, source->impl_->height);
    RECT destination{};
    destination.left = static_cast<LONG>(x);
    destination.top = static_cast<LONG>(y);
    destination.right = destination.left + (area.right - area.left);
    destination.bottom = destination.top + (area.bottom - area.top);
    DWORD bltFlags = flags;
    if(flags & DDBLTFAST_SRCCOLORKEY)
        bltFlags |= DDBLT_KEYSRC;
    return Blt(&destination, source, sourceRect, bltFlags, nullptr);
}

HRESULT GameSurface::Flip(GameSurface*, DWORD)
{
    return renderDevice.Flip() ? S_OK : E_FAIL;
}

GameSurface::Kind GameSurface::SurfaceKind() const { return impl_->kind; }
int GameSurface::Width() const { return impl_->width; }
int GameSurface::Height() const { return impl_->height; }
const char* GameSurface::SourcePath() const { return impl_->sourcePath.c_str(); }

namespace
{
struct ProjectedCompatibilityState
{
	Priston::Render::ProjectedPrimitiveState primitive;
	Priston::Render::UiBlendMode blendMode = Priston::Render::UiBlendMode::Alpha;
	DWORD sourceBlend = D3DBLEND_SRCALPHA;
	DWORD destinationBlend = D3DBLEND_INVSRCALPHA;
	bool alphaBlendEnabled = false;
	bool depthTestEnabled = true;
	bool depthWriteEnabled = true;
	bool alphaTestEnabled = false;
	float alphaReference = 0.0f;
	bool specularEnabled = false;
	bool fogEnabled = false;
	bool linearFog = false;
	bool hasFogStart = false;
	bool hasFogEnd = false;
	bool hasFogColor = false;
	float fogStart = 0.0f;
	float fogEnd = 0.0f;
	std::uint32_t fogColor = 0;
	Priston::Render::UiAddressMode defaultAddress = Priston::Render::UiAddressMode::Wrap;
	Priston::Render::UiAddressMode combinedAddress[Priston::Render::kMaxMaterialTextureStages] = {};
	bool hasCombinedAddress[Priston::Render::kMaxMaterialTextureStages] = {};
	bool hasAddressU[Priston::Render::kMaxMaterialTextureStages] = {};
	bool hasAddressV[Priston::Render::kMaxMaterialTextureStages] = {};
	bool minFilterLinear[Priston::Render::kMaxMaterialTextureStages] = {};
	bool magFilterLinear[Priston::Render::kMaxMaterialTextureStages] = {};
	std::uint32_t textureCoordinate[Priston::Render::kMaxMaterialTextureStages] = {};

	ProjectedCompatibilityState()
	{
		for(unsigned int stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			textureCoordinate[stage] = stage;
			combinedAddress[stage] = Priston::Render::UiAddressMode::Wrap;
		}
		primitive.textureStages[0].enabled = true;
		primitive.textureStages[0].colorOperation =
			Priston::Render::ProjectedTextureOperation::Modulate;
		primitive.textureStages[0].alphaOperation =
			Priston::Render::ProjectedTextureOperation::Modulate;
	}
};

Priston::Render::UiAddressMode TranslateAddressMode(DWORD value)
{
	switch(value)
	{
	case D3DTADDRESS_MIRROR: return Priston::Render::UiAddressMode::Mirror;
	case D3DTADDRESS_CLAMP: return Priston::Render::UiAddressMode::Clamp;
	case D3DTADDRESS_WRAP:
	default: return Priston::Render::UiAddressMode::Wrap;
	}
}

Priston::Render::ProjectedTextureOperation TranslateTextureOperation(DWORD value)
{
	using Operation = Priston::Render::ProjectedTextureOperation;
	switch(value)
	{
	case D3DTOP_DISABLE: return Operation::Disable;
	case D3DTOP_SELECTARG1: return Operation::SelectArgument1;
	case D3DTOP_SELECTARG2: return Operation::SelectArgument2;
	case D3DTOP_MODULATE2X: return Operation::Modulate2X;
	case D3DTOP_MODULATE4X: return Operation::Modulate4X;
	case D3DTOP_ADD: return Operation::Add;
	case D3DTOP_ADDSIGNED: return Operation::AddSigned;
	case D3DTOP_ADDSIGNED2X: return Operation::AddSigned2X;
	case D3DTOP_SUBTRACT: return Operation::Subtract;
	case D3DTOP_MODULATE:
	default: return Operation::Modulate;
	}
}

Priston::Render::ProjectedTextureArgument TranslateTextureArgument(DWORD value)
{
	using Source = Priston::Render::ProjectedTextureArgumentSource;
	Priston::Render::ProjectedTextureArgument result;
	switch(value & 0x0fu)
	{
	case D3DTA_DIFFUSE: result.source = Source::Diffuse; break;
	case D3DTA_TEXTURE: result.source = Source::Texture; break;
	case D3DTA_TFACTOR: result.source = Source::TextureFactor; break;
	case D3DTA_CURRENT:
	default: result.source = Source::Current; break;
	}
	result.complement = (value & D3DTA_COMPLEMENT) != 0;
	result.alphaReplicate = (value & D3DTA_ALPHAREPLICATE) != 0;
	return result;
}

void RefreshBlendMode(ProjectedCompatibilityState &state)
{
	if(state.sourceBlend == D3DBLEND_SRCCOLOR &&
		state.destinationBlend == D3DBLEND_INVSRCCOLOR)
		state.blendMode = Priston::Render::UiBlendMode::Color;
	else if(state.sourceBlend == D3DBLEND_ZERO &&
		state.destinationBlend == D3DBLEND_SRCCOLOR)
		state.blendMode = Priston::Render::UiBlendMode::Shadow;
	else if(state.sourceBlend == D3DBLEND_SRCALPHA &&
		state.destinationBlend == D3DBLEND_ONE)
		state.blendMode = Priston::Render::UiBlendMode::Lamp;
	else if(state.sourceBlend == D3DBLEND_SRCCOLOR &&
		state.destinationBlend == D3DBLEND_ONE)
		state.blendMode = Priston::Render::UiBlendMode::AddColor;
	else if(state.sourceBlend == D3DBLEND_ZERO &&
		state.destinationBlend == D3DBLEND_INVSRCCOLOR)
		state.blendMode = Priston::Render::UiBlendMode::InverseShadow;
	else
		state.blendMode = Priston::Render::UiBlendMode::Alpha;
}

void StoreArgb(float output[4], DWORD value)
{
	constexpr float scale = 1.0f / 255.0f;
	output[0] = static_cast<float>((value >> 16u) & 0xffu) * scale;
	output[1] = static_cast<float>((value >> 8u) & 0xffu) * scale;
	output[2] = static_cast<float>(value & 0xffu) * scale;
	output[3] = static_cast<float>((value >> 24u) & 0xffu) * scale;
}

bool DecodeFloatState(DWORD bits, float *output)
{
	if(!output)
		return false;
	float value = 0.0f;
	static_assert(sizeof(value) == sizeof(bits),
		"Legacy floating-point render state must retain its 32-bit representation");
	std::memcpy(&value, &bits, sizeof(value));
	if(!std::isfinite(value))
		return false;
	*output = value;
	return true;
}
}

struct RenderDevice::Impl
{
    Priston::Render::ModernRenderSystem modern;
    Priston::Render::UiDrawList legacyUi;
    bool created = false;
    bool initialized = false;
    bool frameActive = false;
    bool sceneActive = false;
    bool postComposition = false;
    int windowMode = 1;
    int width = 0;
    int height = 0;
    DWORD flipCount = 0;
    const smTEXTUREHANDLE* textures[Priston::Render::kMaxMaterialTextureStages] = {};
    D3DMATRIX projection{};
    std::unordered_map<DWORD, DWORD> renderStates;
	ProjectedCompatibilityState projectedState;
};

RenderDevice renderDevice;
RenderDevice* lpD3DDevice = &renderDevice;
DIRECTDRAWSURFACE lpDDSPrimary = nullptr;
DIRECTDRAWSURFACE lpDDSBack = nullptr;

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
    ReleaseD3D();
    delete impl_;
}

BOOL RenderDevice::CreateD3D()
{
    impl_->created = true;
    return TRUE;
}

void RenderDevice::ReleaseD3D()
{
    if(impl_->frameActive && impl_->initialized)
    {
        impl_->modern.SubmitUi(&impl_->legacyUi);
        impl_->modern.EndFrame(impl_->width, impl_->height);
    }
    impl_->legacyUi.Clear();
    impl_->frameActive = false;
    impl_->sceneActive = false;
    smSetStageObjectRenderCallbacks(nullptr, nullptr);
    smSetPatternReleaseCallback(nullptr);
    smSetStageReleaseCallback(nullptr);
    smSetTextureRenderCallbacks(nullptr, nullptr, nullptr);
    ClearStageObjectResources();
    ClearWorldResources();
    if(impl_->initialized)
        impl_->modern.Shutdown();
    impl_->initialized = false;
    impl_->created = false;
    bridge.modern = nullptr;
    bridge.drawList = nullptr;
    bridge.owner = nullptr;
    delete lpDDSBack;
    delete lpDDSPrimary;
    lpDDSBack = lpDDSPrimary = nullptr;
    this->lpDDSBack = this->lpDDSPrimary = nullptr;
    ::lpDDSBack = ::lpDDSPrimary = nullptr;
}

BOOL RenderDevice::SetDisplayMode(void* window, DWORD width, DWORD height, DWORD)
{
    if(!impl_->created || !window || width == 0 || height == 0 ||
       width > static_cast<DWORD>(std::numeric_limits<int>::max()) ||
       height > static_cast<DWORD>(std::numeric_limits<int>::max()))
        return FALSE;
    if(impl_->initialized)
        ReleaseD3D();
    impl_->created = true;
    impl_->width = static_cast<int>(width);
    impl_->height = static_cast<int>(height);
    auto nativeWindow = static_cast<Priston::Platform::NativeWindowHandle>(window);
    if(!impl_->modern.Initialize(nativeWindow, impl_->width, impl_->height,
        Priston::Presentation::CurrentPresentationSettings().UsesVsync()))
        return FALSE;
    impl_->initialized = true;
    this->lpDDSPrimary = new GameSurface(GameSurface::Kind::Primary, impl_->width, impl_->height);
    this->lpDDSBack = new GameSurface(GameSurface::Kind::BackBuffer, impl_->width, impl_->height);
    ::lpDDSPrimary = this->lpDDSPrimary;
    ::lpDDSBack = this->lpDDSBack;
    bridge.modern = &impl_->modern;
    bridge.drawList = &impl_->legacyUi;
    bridge.owner = this;
	bridge.projectionCache.valid = false;
	for(auto &cache : bridge.frameLightCache)
		cache.revision = std::numeric_limits<std::uint64_t>::max();
    smSetStageObjectRenderCallbacks(&DrawStageObject, &ReleaseStageObjectResources);
    smSetPatternReleaseCallback(&ReleasePatternResources);
    smSetStageReleaseCallback(&ReleaseStageResources);
    smSetTextureRenderCallbacks(&PreloadSharedTexture, &SharedResidentTextureBytes,
        &ReloadSharedTextures);
    ++bridge.generation;
    return TRUE;
}

BOOL RenderDevice::Resize(DWORD width, DWORD height)
{
    if(!impl_->initialized || width == 0 || height == 0 ||
       width > static_cast<DWORD>(std::numeric_limits<int>::max()) ||
       height > static_cast<DWORD>(std::numeric_limits<int>::max()))
        return FALSE;

    const int newWidth = static_cast<int>(width);
    const int newHeight = static_cast<int>(height);
    if(newWidth == impl_->width && newHeight == impl_->height)
        return TRUE;
    if(!lpDDSPrimary || !lpDDSBack)
        return FALSE;

    if(impl_->frameActive)
    {
        impl_->modern.SubmitUi(&impl_->legacyUi);
        impl_->modern.EndFrame(impl_->width, impl_->height);
        impl_->legacyUi.Clear();
        impl_->frameActive = false;
        impl_->sceneActive = false;
    }

    const int oldWidth = impl_->width;
    const int oldHeight = impl_->height;
    if(!lpDDSPrimary->Resize(newWidth, newHeight))
        return FALSE;
    if(!lpDDSBack->Resize(newWidth, newHeight))
    {
        lpDDSPrimary->Resize(oldWidth, oldHeight);
        return FALSE;
    }
    if(!impl_->modern.Resize(newWidth, newHeight))
    {
        lpDDSBack->Resize(oldWidth, oldHeight);
        lpDDSPrimary->Resize(oldWidth, oldHeight);
        return FALSE;
    }

    impl_->width = newWidth;
    impl_->height = newHeight;
    impl_->legacyUi.Clear();
    return TRUE;
}

void RenderDevice::InitRender()
{
	impl_->renderStates.clear();
	impl_->projectedState = ProjectedCompatibilityState{};
	SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE);
	SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
	SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
	SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
	SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, 0xffffffffu);
	for(DWORD stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
	{
		impl_->textures[stage] = nullptr;
		SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
		SetTextureStageState(stage, D3DTSS_COLOROP,
			stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE);
		SetTextureStageState(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		SetTextureStageState(stage, D3DTSS_COLORARG2, D3DTA_CURRENT);
		SetTextureStageState(stage, D3DTSS_ALPHAOP,
			stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE);
		SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		SetTextureStageState(stage, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
		SetTextureStageState(stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		SetTextureStageState(stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		SetTextureStageState(stage, D3DTSS_MINFILTER, D3DTFN_POINT);
		SetTextureStageState(stage, D3DTSS_MAGFILTER, D3DTFG_POINT);
	}
}

int RenderDevice::Flip()
{
    if(!impl_->initialized)
        return FALSE;
    if(!impl_->frameActive)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!impl_->modern.BeginFrame(impl_->width, impl_->height, clear))
            return FALSE;
    }
    if(frameOverlayCallback)
        frameOverlayCallback();
    impl_->modern.SubmitUi(&impl_->legacyUi);
    impl_->legacyUi.Clear();
    impl_->modern.EndFrame(impl_->width, impl_->height);
    impl_->frameActive = false;
    impl_->sceneActive = false;
    ++impl_->flipCount;
    return TRUE;
}

DWORD RenderDevice::GetFlipCount() const { return impl_->flipCount; }
BOOL RenderDevice::IsDevice() const { return impl_->initialized ? TRUE : FALSE; }

void RenderDevice::SetRenderState(D3DRENDERSTATETYPE state, DWORD value)
{
    impl_->renderStates[state] = value;
	ProjectedCompatibilityState &projected = impl_->projectedState;
	switch(state)
	{
	case D3DRENDERSTATE_ZENABLE:
		projected.depthTestEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_ZWRITEENABLE:
		projected.depthWriteEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_ALPHATESTENABLE:
		projected.alphaTestEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_ALPHAREF:
		projected.alphaReference = static_cast<float>(value & 0xffu) / 255.0f;
		break;
	case D3DRENDERSTATE_ALPHABLENDENABLE:
		projected.alphaBlendEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_SRCBLEND:
		projected.sourceBlend = value;
		RefreshBlendMode(projected);
		break;
	case D3DRENDERSTATE_DESTBLEND:
		projected.destinationBlend = value;
		RefreshBlendMode(projected);
		break;
	case D3DRENDERSTATE_CULLMODE:
		projected.primitive.cullMode = value == D3DCULL_NONE
			? Priston::Render::CullMode::None : Priston::Render::CullMode::Back;
		break;
	case D3DRENDERSTATE_SPECULARENABLE:
		projected.specularEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_FOGENABLE:
		projected.fogEnabled = value != FALSE;
		break;
	case D3DRENDERSTATE_FOGTABLEMODE:
		projected.linearFog = value == D3DFOG_LINEAR;
		break;
	case D3DRENDERSTATE_FOGTABLESTART:
		projected.hasFogStart = DecodeFloatState(value, &projected.fogStart);
		break;
	case D3DRENDERSTATE_FOGTABLEEND:
		projected.hasFogEnd = DecodeFloatState(value, &projected.fogEnd);
		break;
	case D3DRENDERSTATE_FOGCOLOR:
		projected.hasFogColor = true;
		projected.fogColor = ArgbToRgba(value);
		break;
	case D3DRENDERSTATE_TEXTUREFACTOR:
		StoreArgb(projected.primitive.textureFactor, value);
		break;
	case D3DRENDERSTATE_TEXTUREADDRESS:
		projected.defaultAddress = TranslateAddressMode(value);
		for(unsigned int stageIndex = 0;
			stageIndex < Priston::Render::kMaxMaterialTextureStages; ++stageIndex)
		{
			Priston::Render::ProjectedTextureStage &textureStage =
				projected.primitive.textureStages[stageIndex];
			if(!projected.hasAddressU[stageIndex] &&
				!projected.hasCombinedAddress[stageIndex])
				textureStage.addressU = projected.defaultAddress;
			if(!projected.hasAddressV[stageIndex] &&
				!projected.hasCombinedAddress[stageIndex])
				textureStage.addressV = projected.defaultAddress;
		}
		break;
	default:
		break;
	}
}

DWORD RenderDevice::GetRenderState(D3DRENDERSTATETYPE state, DWORD fallback) const
{
	const auto found = impl_->renderStates.find(state);
	return found != impl_->renderStates.end() ? found->second : fallback;
}

void RenderDevice::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value)
{
	if(stage >= Priston::Render::kMaxMaterialTextureStages)
		return;
	ProjectedCompatibilityState &projected = impl_->projectedState;
	Priston::Render::ProjectedTextureStage &textureStage = projected.primitive.textureStages[stage];
	switch(state)
	{
	case D3DTSS_COLOROP:
		textureStage.colorOperation = TranslateTextureOperation(value);
		textureStage.enabled = textureStage.colorOperation !=
			Priston::Render::ProjectedTextureOperation::Disable;
		break;
	case D3DTSS_COLORARG1:
		textureStage.colorArgument1 = TranslateTextureArgument(value);
		break;
	case D3DTSS_COLORARG2:
		textureStage.colorArgument2 = TranslateTextureArgument(value);
		break;
	case D3DTSS_ALPHAOP:
		textureStage.alphaOperation = TranslateTextureOperation(value);
		break;
	case D3DTSS_ALPHAARG1:
		textureStage.alphaArgument1 = TranslateTextureArgument(value);
		break;
	case D3DTSS_ALPHAARG2:
		textureStage.alphaArgument2 = TranslateTextureArgument(value);
		break;
	case D3DTSS_TEXCOORDINDEX:
		projected.textureCoordinate[stage] = value & 0xffffu;
		break;
	case D3DTSS_ADDRESS:
		projected.hasCombinedAddress[stage] = true;
		projected.combinedAddress[stage] = TranslateAddressMode(value);
		if(!projected.hasAddressU[stage])
			textureStage.addressU = projected.combinedAddress[stage];
		if(!projected.hasAddressV[stage])
			textureStage.addressV = projected.combinedAddress[stage];
		break;
	case D3DTSS_ADDRESSU:
		projected.hasAddressU[stage] = true;
		textureStage.addressU = TranslateAddressMode(value);
		break;
	case D3DTSS_ADDRESSV:
		projected.hasAddressV[stage] = true;
		textureStage.addressV = TranslateAddressMode(value);
		break;
	case D3DTSS_MINFILTER:
		projected.minFilterLinear[stage] = value == D3DTFN_LINEAR;
		textureStage.sampling = projected.minFilterLinear[stage] || projected.magFilterLinear[stage]
			? Priston::Render::UiSamplingMode::Linear : Priston::Render::UiSamplingMode::Point;
		break;
	case D3DTSS_MAGFILTER:
		projected.magFilterLinear[stage] = value == D3DTFG_LINEAR;
		textureStage.sampling = projected.minFilterLinear[stage] || projected.magFilterLinear[stage]
			? Priston::Render::UiSamplingMode::Linear : Priston::Render::UiSamplingMode::Point;
		break;
	default:
		break;
	}
}

HRESULT RenderDevice::SetTexture(DWORD sampler, DRZTEXTURE2 texture)
{
    if(sampler >= Priston::Render::kMaxMaterialTextureStages)
        return E_INVALIDARG;
    impl_->textures[sampler] = texture;
    return S_OK;
}

HRESULT RenderDevice::DrawPrimitive(D3DPRIMITIVETYPE primitive, DWORD vertexFormat,
    const void* vertices, DWORD vertexCount, DWORD)
{
    if(!impl_->initialized || !vertices || vertexCount < 3 ||
       (vertexFormat & D3DFVF_XYZRHW) == 0)
        return E_INVALIDARG;
    BeginScene();
	const ProjectedCompatibilityState &compatibility = impl_->projectedState;
	const auto operationUsesArgument = [](Priston::Render::ProjectedTextureOperation operation, bool first)
	{
		using Operation = Priston::Render::ProjectedTextureOperation;
		if(operation == Operation::Disable)
			return false;
		if(operation == Operation::SelectArgument1)
			return first;
		if(operation == Operation::SelectArgument2)
			return !first;
		return true;
	};
	const auto isTextureArgument = [](const Priston::Render::ProjectedTextureArgument &argument)
	{
		return argument.source == Priston::Render::ProjectedTextureArgumentSource::Texture;
	};

	Priston::Render::ProjectedPrimitiveState projectedState = compatibility.primitive;
	int textureIds[Priston::Render::kMaxMaterialTextureStages];
	std::fill_n(textureIds, Priston::Render::kMaxMaterialTextureStages, -1);
	bool textureChainEnabled = true;
	for(DWORD stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
	{
		Priston::Render::ProjectedTextureStage &state = projectedState.textureStages[stage];
		if(!textureChainEnabled ||
			state.colorOperation == Priston::Render::ProjectedTextureOperation::Disable)
		{
			state.enabled = false;
			textureChainEnabled = false;
			continue;
		}
		state.enabled = true;
		const bool needsTexture =
			(operationUsesArgument(state.colorOperation, true) && isTextureArgument(state.colorArgument1)) ||
			(operationUsesArgument(state.colorOperation, false) && isTextureArgument(state.colorArgument2)) ||
			(operationUsesArgument(state.alphaOperation, true) && isTextureArgument(state.alphaArgument1)) ||
			(operationUsesArgument(state.alphaOperation, false) && isTextureArgument(state.alphaArgument2));
		const smTEXTUREHANDLE *texture = impl_->textures[stage];
		if(texture && texture->Name[0])
		{
			const std::string normalized = Priston::Platform::NormalizeAssetPath(texture->Name);
			if(static_cast<unsigned char>(texture->NameA[0]) > 1u)
			{
				const std::string opacity = Priston::Platform::NormalizeAssetPath(texture->NameA);
				textureIds[stage] = impl_->modern.LoadUiTextureWithOpacity(
					normalized.c_str(), opacity.c_str());
			}
			else
			{
				textureIds[stage] = impl_->modern.LoadUiTexture(normalized.c_str());
			}
			if(textureIds[stage] >= 0)
			{
				int textureWidth = 0;
				int textureHeight = 0;
				if(impl_->modern.UiTextureSize(textureIds[stage], &textureWidth, &textureHeight))
				{
					smTEXTUREHANDLE *legacyTexture = const_cast<smTEXTUREHANDLE *>(texture);
					legacyTexture->Width = textureWidth;
					legacyTexture->Height = textureHeight;
				}
			}
		}
		if(needsTexture && textureIds[stage] < 0)
		{
			// An unbound texture ends the fixed-function chain, leaving diffuse
			// color at stage zero (inventory cells and other solid UI rectangles).
			// A bound texture that failed to load still cannot produce its material.
			state.enabled = false;
			textureChainEnabled = false;
			if(stage == 0 && texture)
				return S_OK;
		}
	}

    // D3D7's pre-transformed FVF is a packed byte contract. In particular, the
    // smLib3d renderer sends between zero and eight texture-coordinate pairs, so
    // treating every input as a one-texture D3DTLVERTEX changes the stride and
    // reads the next vertex from the middle of the current one.
    const bool hasDiffuse = (vertexFormat & D3DFVF_DIFFUSE) != 0;
    const bool hasSpecular = (vertexFormat & D3DFVF_SPECULAR) != 0;
    const DWORD textureCoordinateCount =
        (vertexFormat & D3DFVF_TEXCOUNT_MASK) >> 8u;
    if(textureCoordinateCount > 8)
        return E_INVALIDARG;

    std::size_t vertexStride = sizeof(float) * 4;
    if(hasDiffuse)
        vertexStride += sizeof(DWORD);
    if(hasSpecular)
        vertexStride += sizeof(DWORD);
    vertexStride += static_cast<std::size_t>(textureCoordinateCount) * sizeof(float) * 2;

    const auto* source = static_cast<const std::uint8_t*>(vertices);
	const bool specularEnabled = hasSpecular && compatibility.specularEnabled;
	const bool fogEnabled = compatibility.fogEnabled && compatibility.linearFog;
	const float fogStart = compatibility.hasFogStart
		? compatibility.fogStart : smRender.m_fFogStNum;
	const float fogEnd = compatibility.hasFogEnd
		? compatibility.fogEnd : smRender.m_fFogEndNum;
	const unsigned int fogColor = compatibility.hasFogColor
		? compatibility.fogColor : ArgbToRgba(smRender.m_dwFogColor);

    std::vector<Priston::Render::ProjectedPrimitiveVertex> triangles;
	triangles.reserve(vertexCount);
    auto append = [&](DWORD index) {
        const std::uint8_t* input = source + static_cast<std::size_t>(index) * vertexStride;
        float position[4] = {};
        std::memcpy(position, input, sizeof(position));
        std::size_t offset = sizeof(position);

        DWORD diffuse = 0xffffffffu;
        if(hasDiffuse)
        {
            std::memcpy(&diffuse, input + offset, sizeof(diffuse));
            offset += sizeof(diffuse);
        }

        DWORD specular = 0;
        if(hasSpecular)
        {
            if(specularEnabled)
                std::memcpy(&specular, input + offset, sizeof(specular));
            offset += sizeof(specular);
        }

		float sourceUv[Priston::Render::kMaxMaterialTextureStages][2] = {};
		if(textureCoordinateCount != 0)
			std::memcpy(sourceUv, input + offset,
				static_cast<std::size_t>(textureCoordinateCount) * sizeof(sourceUv[0]));

		float fogAmount = 0.0f;
		if(fogEnabled && position[3] > std::numeric_limits<float>::epsilon())
		{
			const float viewDepth = 1.0f / position[3];
			if(fogEnd > fogStart)
				fogAmount = std::clamp((viewDepth - fogStart) / (fogEnd - fogStart), 0.0f, 1.0f);
			else
				fogAmount = viewDepth >= fogEnd ? 1.0f : 0.0f;
		}

		Priston::Render::ProjectedPrimitiveVertex vertex{};
		vertex.position[0] = position[0];
		vertex.position[1] = position[1];
		vertex.position[2] = position[2];
		for(DWORD stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			const DWORD coordinate = compatibility.textureCoordinate[stage];
			if(coordinate < textureCoordinateCount)
			{
				vertex.uv[stage][0] = sourceUv[coordinate][0];
				vertex.uv[stage][1] = sourceUv[coordinate][1];
			}
		}
		vertex.diffuse = ArgbToRgba(diffuse);
		vertex.specular = ArgbToRgba(specular);
		vertex.fogColor = fogColor;
		vertex.fogAmount = fogAmount;
		vertex.rhw = position[3];
		triangles.push_back(vertex);
    };
    switch(primitive)
    {
    case D3DPT_TRIANGLELIST:
        for(DWORD index = 0; index + 2 < vertexCount; index += 3)
        {
            append(index); append(index + 1); append(index + 2);
        }
        break;
    case D3DPT_TRIANGLESTRIP:
        for(DWORD index = 2; index < vertexCount; ++index)
        {
            if(index & 1u) { append(index - 1); append(index - 2); }
            else { append(index - 2); append(index - 1); }
            append(index);
        }
        break;
    case D3DPT_TRIANGLEFAN:
        for(DWORD index = 2; index < vertexCount; ++index)
        {
            append(0); append(index - 1); append(index);
        }
        break;
    default:
        return E_INVALIDARG;
    }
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
		impl_->modern.DrawProjectedTriangles(triangles.data(), triangles.size(), textureIds,
			projectedState, blendMode,
			depthWrite ? Priston::Render::UiDepthMode::ReadWrite : Priston::Render::UiDepthMode::Read,
			alphaRef, impl_->width, impl_->height);
	}
	else
	{
		std::vector<Priston::Render::UiSpriteVertex> uiTriangles;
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

HRESULT RenderDevice::SetTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix)
{
    if(type != D3DTRANSFORMSTATE_PROJECTION || !matrix)
        return E_INVALIDARG;
    impl_->projection = *matrix;
    return S_OK;
}

HRESULT RenderDevice::Blt(DIRECTDRAWSURFACE target, RECT* destination,
    DIRECTDRAWSURFACE source, RECT* sourceRect, DWORD flags, DDBLTFX* effects)
{
    return target ? target->Blt(destination, source, sourceRect, flags, effects) : E_INVALIDARG;
}

HRESULT RenderDevice::BltFast(DIRECTDRAWSURFACE target, DWORD x, DWORD y,
    DIRECTDRAWSURFACE source, RECT* sourceRect, DWORD flags)
{
    return target ? target->BltFast(x, y, source, sourceRect, flags) : E_INVALIDARG;
}

void RenderDevice::ClearViewport(DWORD flags)
{
    if(!impl_->initialized)
        return;
    if(flags & D3DCLEAR_TARGET)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!impl_->frameActive)
        {
            if(!impl_->modern.BeginFrame(impl_->width, impl_->height, clear))
                return;
            impl_->frameActive = true;
        }
        else
        {
            if(!impl_->modern.ClearScene(impl_->width, impl_->height, clear))
                return;
        }
        impl_->legacyUi.Clear();
    }
    else if(flags & D3DCLEAR_ZBUFFER)
    {
        if(!impl_->frameActive)
            BeginScene();
        impl_->modern.ClearDepth();
    }
}

void RenderDevice::BeginScene()
{
    if(!impl_->initialized)
        return;
    if(!impl_->frameActive)
    {
        const float clear[4] = {0, 0, 0, 1};
        if(!impl_->modern.BeginFrame(impl_->width, impl_->height, clear))
            return;
        impl_->frameActive = true;
    }
    impl_->sceneActive = true;
}

void RenderDevice::EndScene() { impl_->sceneActive = false; }

void RenderDevice::CompleteWorld()
{
    if(impl_->initialized && impl_->frameActive)
        impl_->modern.CompleteWorld();
}

void RenderDevice::SetDirectionalShadowFrame(
    const Priston::Render::DirectionalShadowFrame* frame)
{
    if(impl_->initialized)
        impl_->modern.SetDirectionalShadowFrame(frame);
}

bool RenderDevice::DirectionalShadowsActive() const
{
    return impl_->initialized && impl_->modern.DirectionalShadowsActive();
}

bool RenderDevice::DirectionalShadowsReady() const
{
    return impl_->initialized && impl_->modern.DirectionalShadowsReady();
}

void RenderDevice::FlushUi()
{
    if(!impl_->initialized)
        return;
    if(!impl_->frameActive)
        BeginScene();
    impl_->modern.SubmitUi(&impl_->legacyUi);
    impl_->legacyUi.Clear();
    impl_->modern.FlushUi(impl_->width, impl_->height);
}

float RenderDevice::TestDepthVisibility(std::uintptr_t key, float centerX,
	float centerY, float depth)
{
	if(!impl_->initialized || impl_->width <= 0 || impl_->height <= 0)
		return 1.0f;
	if(!impl_->frameActive)
		BeginScene();
	return impl_->modern.TestDepthVisibility(static_cast<std::uint64_t>(key),
		centerX, centerY, depth, impl_->width, impl_->height);
}

void RenderDevice::SetSceneScissor(bool enabled, int left, int top, int right, int bottom)
{
	if(!impl_->initialized)
		return;
	impl_->modern.SetScissorRect(enabled, left, top, right, bottom);
}

int RenderDevice::GetWindowMode() const { return impl_->windowMode; }
void RenderDevice::SetWindowMode(int mode) { impl_->windowMode = mode; }
int RenderDevice::GetTextureBPP() const { return 32; }
Priston::Render::RenderDiagnostics RenderDevice::GetRenderDiagnostics() const
{
    auto diagnostics = impl_->modern.Diagnostics();
    const auto& settings = Priston::Presentation::CurrentPresentationSettings();
    diagnostics.frameRateLimit = settings.UsesManualPacing() ? settings.frameRateLimit : 0;
    return diagnostics;
}

void RenderDevice::SetRenderDiagnosticsEnabled(bool enabled)
{
    impl_->modern.SetDiagnosticsEnabled(enabled);
}

int RenderDevice::GetScreenWidth() const { return impl_->width; }
int RenderDevice::GetScreenHeight() const { return impl_->height; }
BOOL RenderDevice::GetDeviceDesc_IsHardware() const { return impl_->initialized ? TRUE : FALSE; }
DWORD RenderDevice::GetDeviceDesc_MaxTextureWidth() const { return 16384; }
DWORD RenderDevice::GetDeviceDesc_MaxTextureHeight() const { return 16384; }
DWORD RenderDevice::GetDeviceDesc_TextureFilterCaps() const { return D3DPTFILTERCAPS_LINEARMIPLINEAR; }
DWORD RenderDevice::GetDeviceDesc_TextureCaps() const { return 0; }
DWORD RenderDevice::GetDeviceDesc_RasterCaps() const { return D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_WFOG; }

bool RenderDevice::PreloadTexture(const smTEXTUREHANDLE* texture)
{
    return impl_->initialized && impl_->modern.PreloadTexture(texture, texture);
}

void RenderDevice::ReloadTextures()
{
    if(impl_->initialized)
        impl_->modern.ReloadTextures();
}

std::size_t RenderDevice::ResidentTextureBytes() const
{
    return impl_->initialized ? impl_->modern.ResidentTextureBytes() : 0;
}

int RenderDevice::LoadUiTexture(const char* path)
{
    if(!impl_->initialized || !path || !path[0])
        return -1;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    return impl_->modern.LoadUiTexture(normalized.c_str());
}

int RenderDevice::CreateUiTexture(const char* key, const unsigned char* rgba,
    int width, int height)
{
    if(!impl_->initialized || !key || !key[0] || !rgba || width <= 0 || height <= 0)
        return -1;
    return impl_->modern.CreateUiTexture(key, rgba, width, height);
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
        impl_->modern.ConfigurePostEffects(motionBlur, motionAlpha, brightContrast, brightContrastAlpha);
}

void RenderDevice::SetPostCompositionState(bool enabled)
{
    impl_->postComposition = enabled;
    if(enabled)
        BeginScene();
}

DIRECTDRAWSURFACE LoadDibSurfaceOffscreen(const char* filename)
{
    if(!filename || !filename[0])
        return nullptr;
    auto* surface = new GameSurface(GameSurface::Kind::Image, 0, 0, filename);
    if(surface->Width() <= 0 || surface->Height() <= 0)
    {
        delete surface;
        Log::getInstance()->output(LOG_ERROR, "Offscreen image load failed: %s", filename);
        return nullptr;
    }
    return surface;
}

void D3D_SetProjectionMatrix(D3DMATRIX& matrix, float fieldOfView, float aspect,
    float nearPlane, float farPlane)
{
    std::memset(&matrix, 0, sizeof(matrix));
    if(std::fabs(farPlane - nearPlane) < 0.01f || std::fabs(std::sin(fieldOfView * 0.5f)) < 0.01f || aspect <= 0.0f)
    {
        matrix._11 = matrix._22 = matrix._33 = matrix._44 = 1.0f;
        return;
    }
    const float cotangent = std::cos(fieldOfView * 0.5f) / std::sin(fieldOfView * 0.5f);
    const float depth = farPlane / (farPlane - nearPlane);
    matrix._11 = aspect * cotangent;
    matrix._22 = cotangent;
    matrix._33 = depth;
    matrix._34 = 1.0f;
    matrix._43 = -depth * nearPlane;
}

Priston::Render::ModernRenderSystem* Priston::Render::GetModernRenderSystem()
{
    return bridge.modern;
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
        EnsureFrame();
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
