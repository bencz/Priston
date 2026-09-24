#include "render/scene/WorldBatchState.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

DWORD dwPlayTime = 0;

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }

namespace
{
void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

bool SameFloat(float left, float right)
{
    return std::fabs(left - right) < 0.00001f;
}

Priston::Render::MeshBatch MakeBatch(Priston::Render::EffectMaterial *material, unsigned int textureCount)
{
    Priston::Render::MeshBatch batch = {};
    batch.boundsMin[0] = -6.0f;
    batch.boundsMax[2] = 9.0f;
    batch.hasBounds = true;
    batch.materialIndex = 7;
    batch.firstIndex = 18;
    batch.indexCount = 12;
    batch.legacyMaterial = material;
    batch.descriptor.textureCount = textureCount;
    batch.descriptor.writesDepth = true;
    batch.descriptor.latePass = true;
    batch.descriptor.renderLatter = true;
    return batch;
}

void TestFrozenAnimatedMaterialState()
{
    std::unique_ptr<Priston::Render::EffectMaterial> material(new Priston::Render::EffectMaterial{});
    std::unique_ptr<Priston::Render::TextureReference> first(new Priston::Render::TextureReference{});
    std::unique_ptr<Priston::Render::TextureReference> second(new Priston::Render::TextureReference{});
    std::strcpy(first->Name, "first.bmp");
    std::strcpy(second->Name, "second.tga");
    material->TextureType = SMTEX_TYPE_ANIMATION;
    material->AnimTexCounter = 2;
    material->FrameMask = 1;
    material->Shift_FrameSpeed = 6;
    material->AnimationFrame = SMTEX_AUTOANIMATION;
    material->smAnimTexture[0] = first.get();
    material->smAnimTexture[1] = second.get();
    Priston::Render::MeshBatch batch = MakeBatch(material.get(), 1);
    batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;

    const DWORD renderTime = 64;
    float expectedU = 0.0f;
    float expectedV = 0.0f;
    Priston::Render::BatchTextureOffset(batch, 0, renderTime, &expectedU, &expectedV);
    const auto state = Priston::Render::CaptureWorldBatchState(batch, renderTime);
    Require(state.geometry.legacyMaterial == nullptr, "world snapshot retained material pointer");
    Require(state.geometry.firstIndex == batch.firstIndex &&
        state.geometry.indexCount == batch.indexCount && state.geometry.hasBounds == batch.hasBounds,
        "world snapshot lost batch geometry");
    Require(state.texturePresent[0] && state.alphaTest &&
        SameFloat(state.uvOffset[0][0], expectedU) && SameFloat(state.uvOffset[0][1], expectedV),
        "animated world material state was not captured");
    Require(state.geometry.descriptor.latePass && state.geometry.descriptor.renderLatter &&
        state.geometry.descriptor.writesDepth, "world ordering flags were not preserved");

    material->TextureType = SMTEX_TYPE_MULTIMIX;
    material->smAnimTexture[1] = nullptr;
    second->MapOpacity = 0;
    std::strcpy(second->Name, "changed.bmp");
    Require(state.texturePresent[0] && state.alphaTest && SameFloat(state.uvOffset[0][0], expectedU),
        "world snapshot changed after source mutation");
    material.reset();
    first.reset();
    second.reset();
    Require(state.geometry.legacyMaterial == nullptr && state.texturePresent[0] && state.alphaTest,
        "world snapshot read destroyed legacy storage");
}

void TestMultiTextureResolution()
{
    Priston::Render::EffectMaterial material = {};
    Priston::Render::TextureReference base = {};
    Priston::Render::TextureReference color = {};
    Priston::Render::TextureReference opacity = {};
    std::strcpy(base.Name, "base.bmp");
    std::strcpy(color.Name, "color.bmp");
    std::strcpy(opacity.Name, "opacity.bmp");
    opacity.MapOpacity = 1;
    material.smTexture[0] = &base;
    material.smTexture[1] = &color;
    material.smTexture[2] = &opacity;
    Priston::Render::MeshBatch batch = MakeBatch(&material, 3);
    batch.descriptor.mapOpacity = true;
    batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;
    batch.descriptor.textureFormState[1] = smTEXSTATE_FS_SCROLL2;
    batch.descriptor.textureFormState[2] = smTEXSTATE_FS_SCROLLSLOW1;

    const DWORD renderTime = 128;
    const auto state = Priston::Render::CaptureWorldBatchState(batch, renderTime);
    Require(state.texturePresent[0] && state.texturePresent[1] && state.texturePresent[2],
        "world snapshot lost a material texture stage");
    Require(state.baseTextureCount == Priston::Render::BatchBaseTextureStageCount(batch) &&
        state.opacityStage == Priston::Render::BatchSecondaryOpacityStage(batch) && state.opacityStage == 2,
        "world snapshot did not preserve base/opacity stage selection");
    Require(state.alphaTest == Priston::Render::BatchUsesAlphaTest(batch,
        Priston::Render::ResolveBatchTexture(batch, renderTime, 0)),
        "world snapshot alpha-test selection differs from live material");
    for(unsigned int stage = 0; stage < 3; ++stage)
    {
        float expectedU = 0.0f;
        float expectedV = 0.0f;
        Priston::Render::BatchTextureOffset(batch, stage, renderTime, &expectedU, &expectedV);
        Require(SameFloat(state.uvOffset[stage][0], expectedU) &&
            SameFloat(state.uvOffset[stage][1], expectedV), "world snapshot UV offset differs");
    }
}
}

int main()
{
    try
    {
        TestFrozenAnimatedMaterialState();
        TestMultiTextureResolution();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
