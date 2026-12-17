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
#include "game/world/Stage.h"
#include "presentation/environment/StageLighting.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>

extern int MatLight[4];
extern int DrawLightCnt;
extern int WinSizeX, WinSizeY;
void InitStageLightMaterials();
int DrawLightImage(Priston::World::Stage*, int, int, int);
int DrawLightImage();

namespace
{
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }
void CheckProductionGlow()
{
    InitMaterial();
    InitStageLightMaterials();
    for(int layer = 0; layer < 2; ++layer)
        Require(MatLight[layer] >= 0 && smMaterial[MatLight[layer]].SelfIllum == 0,
            "Lamp material overwrites visibility/exposure RGB with white");
    Priston::Render::projectedGeometry.CreateRenderBuff(0);
    Priston::Render::projectedGeometry.SetMaterialGroup(smMaterialGroup);
    WinSizeX = 800; WinSizeY = 600; MidX = 400; MidY = 300;
    SetDxProjection(0.75f, 800, 600, 16, 7000);
    Priston::Render::projectedGeometry.SetCameraPosi(0, 0, 0, 0, 0, 0);
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    asset.lights.resize(2);
    for(int i = 0; i < 2; ++i)
    {
        auto& light = asset.lights[i];
        light.flags = smLib3d::LightLens;
        light.position.z = 400 + 200*i;
        light.color = {116/255.0, 108/255.0, 79/255.0};
    }
    auto stage = std::make_unique<Priston::World::Stage>(std::make_shared<const smLib3d::Model>(std::move(asset)), std::filesystem::path{});
    for(int autoWrite : {FALSE, TRUE})
    for(bool depthWrite : {false, true})
    {
        Priston::Render::projectedGeometry.ZWriteAuto = autoWrite;
        renderDevice.SetDepthWriteEnabled(depthWrite);
        DrawLightCnt = 0;
        DrawLightImage(stage.get(), 0, 0, 0);
        Require(DrawLightCnt == 2, "Overlapping front/back lamp rejected");
        // Glows are emission, not surfaces receiving illumination from another lamp.
        Priston::Render::projectedGeometry.Color_R = 240; Priston::Render::projectedGeometry.Color_G = 160; Priston::Render::projectedGeometry.Color_B = 80;
        DrawLightImage();
        Require(Priston::Render::projectedGeometry.ZWriteAuto == autoWrite && renderDevice.DepthWriteEnabled() == depthWrite,
            "Lamp pass leaked automatic/explicit depth-write state");
        Require(Priston::Render::projectedGeometry.nRendFace == 8, "Lamp layers were not submitted");
        std::vector<Priston::Render::ProjectedMeshVertex> packed;
        for(int layer = 0; layer < 2; ++layer)
        {
            const auto glow = Priston::Presentation::ResolveLampGlow(1, 1);
            const int expected = int(std::lround((layer ? glow.coreAmplitude : glow.haloAmplitude)*255));
            const auto tint = Priston::Presentation::LampGlowTint(116, 108, 79);
            const auto count = Priston::Render::projectedGeometry.BuildProjectedVertices(packed, MatLight[layer], FALSE);
            Require(count == 12, "Lamp production material lost a billboard");
            for(int i = 0; i < count; ++i)
                Require(int((packed[i].color >> 16) & 255) == expected &&
                    int((packed[i].color >> 8) & 255) == int(std::lround(expected*tint[1])) &&
                    int(packed[i].color & 255) == int(std::lround(expected*tint[2])) && packed[i].specular == 0,
                    "Lamp color was changed by surface lighting or buffer packing");
        }
    }
    Priston::Render::projectedGeometry.Color_R = Priston::Render::projectedGeometry.Color_G = Priston::Render::projectedGeometry.Color_B = 0;
    Priston::Render::projectedGeometry.nMaterial = 0;
    CloseMaterial();
    smMaterial = nullptr;
}
void CheckAnchoredBillboard()
{
    // Exercise the actual smLib3d quad builder and projection, not a duplicate
    // formula. Large Q8 world translations must cancel before projection.
    auto renderer = std::make_unique<Priston::Render::ProjectedGeometry>();
    renderer->CreateRenderBuff(0);
    renderer->nMaterial = 0;
    const int oldX = MidX, oldY = MidY;
    for(int width : {800, 1920, 2560})
    {
        MidX = width / 2; MidY = 540;
        SetDxProjection(0.75f, width, 1080, 16, 7000);
        for(int origin : {0, 40000, -40000})
        for(int cameraStep = -4; cameraStep <= 4; ++cameraStep)
        for(int angle : {-256, 0, 256})
        for(int distance : {100, 400, 1200, 32})
        {
            renderer->Init();
            renderer->SetCameraPosi((origin + cameraStep) * fONE, origin * fONE,
                origin * fONE, angle, angle, 0);
            smFACE2D face{};
            face.x = (origin + distance / 5) * fONE;
            face.y = (origin + distance / 8) * fONE;
            face.z = (origin + distance) * fONE;
            face.width = face.height = 24 * fONE;
            face.TexRect.right = face.TexRect.bottom = 1;
            face.r = face.g = face.b = face.Transparency = 255;
            RECT rect{}; POINT center{};
            const int sourceDepth = renderer->GetRect2D(face.x, face.y, face.z, 0, 0, &rect, &center);
            Require(renderer->AddFace2D(&face, Priston::Render::ProjectedGeometry::BillboardDepth::Source) != nullptr,
                "visible anchored billboard was clipped");
            float projectedCenter[2]{};
            for(int vertex = 0; vertex < 4; ++vertex)
            {
                auto& v = renderer->VertexAt(vertex);
                DxProjectionWork(&v);
                for(int axis = 0; axis < 2; ++axis) projectedCenter[axis] += v.xy[axis] * 0.25f;
            }
            Require(std::fabs(projectedCenter[0] - center.x) < 1.01f &&
                std::fabs(projectedCenter[1] - center.y) < 1.01f,
                "lamp billboard drifts away from its source/visibility probe as camera moves");
            Require(renderer->VertexAt(0).tz == sourceDepth, "anchored billboard changed emitter depth");
            if(distance > 32)
            {
                renderer->Init();
                Require(renderer->AddFace2D(&face) != nullptr &&
                    renderer->VertexAt(0).tz == sourceDepth - 24 * fONE,
                    "source anchoring changed the existing particle offset");
            }
        }
    }
    MidX = oldX; MidY = oldY;
}

// Far effects, bright lamps and faces whose material failed to load: no
// overflow, no wrapped light and no material table access out of range.
void CheckProjectedLimits()
{
    auto renderer = std::make_unique<Priston::Render::ProjectedGeometry>();
    renderer->CreateRenderBuff(0);
    renderer->nMaterial = 0;
    renderer->Init();
    renderer->SetCameraPosi(0, 0, 0, 0, 0, 0);
    const int nearDepth = renderer->GetDepthZ(0, 0, 1000 * fONE);
    const int farDepth = renderer->GetDepthZ(0, 0, 24000 * fONE);
    Require(nearDepth > 0 && std::abs(farDepth - 24 * nearDepth) <= 24,
        "the depth of an effect 24000 units away overflowed");

    smRENDVERTEX vertex{};
    vertex.sLight[SMC_R] = 32000;
    vertex.sLight[SMC_G] = -32000;
    renderer->AddLight(&vertex, 2000, -2000, 0, 0);
    Require(vertex.sLight[SMC_R] == 32767 && vertex.sLight[SMC_G] == -32768,
        "vertex light wrapped instead of saturating");

    smFACE2D face{};
    face.z = 400 * fONE;
    face.width = face.height = 24 * fONE;
    face.TexRect.right = face.TexRect.bottom = 1;
    face.r = face.g = face.b = face.Transparency = 255;
    face.MatNum = -1;
    smRENDFACE *added = renderer->AddFace2D(&face);
    Require(added != nullptr, "the probe face was not added");
    renderer->ClipRendFace();
    Require((added->ClipStatus & SMCLIP_DISPLAYOUT) != 0, "a face without a material was kept for drawing");
}

// A particle sequence builds nothing when its particles' sphere lies past the near, far or a side plane the vertices
// clip against; a sphere reaching into the view is kept.
void CheckSphereInView()
{
    auto renderer = std::make_unique<Priston::Render::ProjectedGeometry>();
    renderer->CreateRenderBuff(0);
    renderer->SetCameraPosi(0, 0, 0, 0, 0, 0);
    Require(renderer->SphereInView(0, 0, 400 * fONE, 10 * fONE), "a sphere ahead was culled");
    Require(!renderer->SphereInView(0, 0, -400 * fONE, 10 * fONE), "a sphere behind the camera was kept");
    Require(renderer->SphereInView(0, 0, -5 * fONE, 40 * fONE) && !renderer->SphereInView(0, 0, -5 * fONE, 10 * fONE),
        "a sphere around the camera was culled, or one short of the near plane kept");
    Require(!renderer->SphereInView(0, 0, 900000 * fONE, 10 * fONE), "a sphere past the far plane was kept");
    Require(!renderer->SphereInView(4000 * fONE, 0, 400 * fONE, 10 * fONE) &&
        !renderer->SphereInView(0, 4000 * fONE, 400 * fONE, 10 * fONE), "a sphere beside the view was kept");
    Require(renderer->SphereInView(4000 * fONE, 0, 400 * fONE, 4000 * fONE) &&
        renderer->SphereInView(0, -4000 * fONE, 400 * fONE, 4000 * fONE), "a sphere reaching into the view was culled");
}
}
int RunLampProjectionTests()
{
    try { initSinCos(); CheckAnchoredBillboard(); CheckProductionGlow(); CheckProjectedLimits(); CheckSphereInView();
        std::puts("lamp anchoring/compositing passed"); return 0; }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
