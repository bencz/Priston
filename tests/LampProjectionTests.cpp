#include "smLib3d/smd3d.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }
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
    try { initSinCos(); CheckAnchoredBillboard(); std::puts("lamp anchoring passed"); return 0; }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
