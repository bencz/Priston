#include "smLib3d/smd3d.h"
#include "presentation/environment/StageLighting.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>

extern int MatLight[4];
extern int DrawLightCnt;
extern int WinSizeX, WinSizeY;
void InitStageLightMaterials();
int DrawLightImage(smSTAGE3D*, int, int, int);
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
    smRender.CreateRenderBuff(0);
    smRender.SetMaterialGroup(smMaterialGroup);
    WinSizeX = 800; WinSizeY = 600; MidX = 400; MidY = 300;
    SetDxProjection(0.75f, 800, 600, 16, 7000);
    smRender.SetCameraPosi(0, 0, 0, 0, 0, 0);
    auto stage = std::make_unique<smSTAGE3D>();
    stage->nLight = 2;
    stage->smLight = new smLIGHT3D[2]{};
    for(int i = 0; i < 2; ++i)
    {
        auto& light = stage->smLight[i];
        light.type = smLIGHT_TYPE_LENS;
        light.z = (400 + 200*i) * fONE;
        light.r = 116; light.g = 108; light.b = 79;
    }
    for(int autoWrite : {FALSE, TRUE})
    for(bool depthWrite : {false, true})
    {
        smRender.ZWriteAuto = autoWrite;
        renderDevice.SetDepthWriteEnabled(depthWrite);
        DrawLightCnt = 0;
        DrawLightImage(stage.get(), 0, 0, 0);
        Require(DrawLightCnt == 2, "Overlapping front/back lamp rejected");
        // Glows are emission, not surfaces receiving illumination from another lamp.
        smRender.Color_R = 240; smRender.Color_G = 160; smRender.Color_B = 80;
        DrawLightImage();
        Require(smRender.ZWriteAuto == autoWrite && renderDevice.DepthWriteEnabled() == depthWrite,
            "Lamp pass leaked automatic/explicit depth-write state");
        Require(smRender.nRendFace == 8, "Lamp layers were not submitted");
        std::vector<Priston::Render::ProjectedMeshVertex> packed;
        for(int layer = 0; layer < 2; ++layer)
        {
            const auto glow = Priston::Presentation::ResolveLampGlow(1, 1);
            const int expected = int(std::lround((layer ? glow.coreAmplitude : glow.haloAmplitude)*255));
            const auto tint = Priston::Presentation::LampGlowTint(116, 108, 79);
            const auto count = smRender.BuildProjectedVertices(packed, MatLight[layer], FALSE);
            Require(count == 12, "Lamp production material lost a billboard");
            for(int i = 0; i < count; ++i)
                Require(int((packed[i].color >> 16) & 255) == expected &&
                    int((packed[i].color >> 8) & 255) == int(std::lround(expected*tint[1])) &&
                    int(packed[i].color & 255) == int(std::lround(expected*tint[2])) && packed[i].specular == 0,
                    "Lamp color was changed by surface lighting or buffer packing");
        }
    }
    smRender.Color_R = smRender.Color_G = smRender.Color_B = 0;
    smRender.nMaterial = 0;
    CloseMaterial();
    smMaterial = nullptr;
}
void CheckAnchoredBillboard()
{
    // Exercise the actual smLib3d quad builder and projection, not a duplicate
    // formula. Large Q8 world translations must cancel before projection.
    auto renderer = std::make_unique<smRENDER3D>();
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
            Require(renderer->AddFace2D(&face, smRENDER3D::BillboardDepth::Source) != nullptr,
                "visible anchored billboard was clipped");
            float projectedCenter[2]{};
            for(int vertex = 0; vertex < 4; ++vertex)
            {
                auto& v = renderer->RendVertex[vertex];
                DxProjectionWork(&v);
                for(int axis = 0; axis < 2; ++axis) projectedCenter[axis] += v.xy[axis] * 0.25f;
            }
            Require(std::fabs(projectedCenter[0] - center.x) < 1.01f &&
                std::fabs(projectedCenter[1] - center.y) < 1.01f,
                "lamp billboard drifts away from its source/visibility probe as camera moves");
            Require(renderer->RendVertex[0].tz == sourceDepth, "anchored billboard changed emitter depth");
            if(distance > 32)
            {
                renderer->Init();
                Require(renderer->AddFace2D(&face) != nullptr &&
                    renderer->RendVertex[0].tz == sourceDepth - 24 * fONE,
                    "source anchoring changed the existing particle offset");
            }
        }
    }
    MidX = oldX; MidY = oldY;
}

}
int RunLampProjectionTests()
{
    try { initSinCos(); CheckAnchoredBillboard(); CheckProductionGlow(); std::puts("lamp anchoring/compositing passed"); return 0; }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
