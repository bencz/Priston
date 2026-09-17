#include "render/scene/ShadowBatchState.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

// Link-only game hooks from the legacy mesh translation unit.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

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

	Priston::Render::MeshBatch MakeBatch(smMATERIAL *material, unsigned int textureCount)
	{
		Priston::Render::MeshBatch batch = {};
		batch.boundsMin[0] = -4.0f;
		batch.boundsMax[2] = 8.0f;
		batch.hasBounds = true;
		batch.materialIndex = 11;
		batch.firstIndex = 12;
		batch.indexCount = 18;
		batch.legacyMaterial = material;
		batch.descriptor.textureCount = textureCount;
		batch.descriptor.writesDepth = true;
		return batch;
	}

	void VerifySnapshot(const Priston::Render::ShadowBatchState &state,
		const Priston::Render::MeshBatch &source, bool hasBaseTexture,
		bool alphaTest, unsigned int alphaStage, float expectedU, float expectedV)
	{
		Require(state.geometry.legacyMaterial == nullptr,
			"shadow snapshot retained a legacy material pointer");
		Require(state.geometry.firstIndex == source.firstIndex &&
			state.geometry.indexCount == source.indexCount &&
			state.geometry.materialIndex == source.materialIndex &&
			state.geometry.hasBounds == source.hasBounds,
			"shadow snapshot did not preserve draw geometry");
		Require(state.hasBaseTexture == hasBaseTexture && state.alphaTest == alphaTest &&
			state.alphaStage == alphaStage, "shadow snapshot material state differs from capture");
		Require(SameFloat(state.uvOffset[0], expectedU) && SameFloat(state.uvOffset[1], expectedV),
			"shadow snapshot UV offset differs from capture");
	}

	void TestAutomaticAnimationSurvivesSourceDestruction()
	{
		std::unique_ptr<smMATERIAL> material(new smMATERIAL{});
		std::unique_ptr<smTEXTUREHANDLE> first(new smTEXTUREHANDLE{});
		std::unique_ptr<smTEXTUREHANDLE> second(new smTEXTUREHANDLE{});
		std::strcpy(first->Name, "frame0.bmp");
		std::strcpy(second->Name, "frame1.tga");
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
		const smTEXTUREHANDLE *base = Priston::Render::ResolveBatchTexture(batch, renderTime, 0);
		const bool alpha = Priston::Render::BatchUsesAlphaTest(batch, base);
		float expectedU = 0.0f;
		float expectedV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 0, renderTime, &expectedU, &expectedV);
		const Priston::Render::ShadowBatchState snapshot =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		VerifySnapshot(snapshot, batch, base != nullptr, alpha, 0, expectedU, expectedV);

		material->TextureType = SMTEX_TYPE_MULTIMIX;
		material->smAnimTexture[1] = nullptr;
		second->MapOpacity = 0;
		std::strcpy(second->Name, "mutated.bmp");
		VerifySnapshot(snapshot, batch, true, true, 0, expectedU, expectedV);
		material.reset();
		first.reset();
		second.reset();
		VerifySnapshot(snapshot, batch, true, true, 0, expectedU, expectedV);
	}

	void TestCaptureUsesCurrentAnimationFrameAndTime()
	{
		smMATERIAL material = {};
		smTEXTUREHANDLE opaque = {};
		smTEXTUREHANDLE cutout = {};
		std::strcpy(opaque.Name, "opaque.bmp");
		std::strcpy(cutout.Name, "cutout.bmp");
		cutout.MapOpacity = 1;
		material.TextureType = SMTEX_TYPE_ANIMATION;
		material.AnimTexCounter = 2;
		material.FrameMask = 1;
		material.Shift_FrameSpeed = 6;
		material.AnimationFrame = SMTEX_AUTOANIMATION;
		material.smAnimTexture[0] = &opaque;
		material.smAnimTexture[1] = &cutout;
		Priston::Render::MeshBatch batch = MakeBatch(&material, 1);
		batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;

		const DWORD opaqueTime = 0;
		const DWORD cutoutTime = 64;
		const smTEXTUREHANDLE *opaqueBase = Priston::Render::ResolveBatchTexture(batch, opaqueTime, 0);
		const smTEXTUREHANDLE *cutoutBase = Priston::Render::ResolveBatchTexture(batch, cutoutTime, 0);
		float opaqueU = 0.0f;
		float opaqueV = 0.0f;
		float cutoutU = 0.0f;
		float cutoutV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 0, opaqueTime, &opaqueU, &opaqueV);
		Priston::Render::BatchTextureOffset(batch, 0, cutoutTime, &cutoutU, &cutoutV);
		const Priston::Render::ShadowBatchState opaqueSnapshot =
			Priston::Render::CaptureShadowBatchState(batch, opaqueTime);
		const Priston::Render::ShadowBatchState cutoutSnapshot =
			Priston::Render::CaptureShadowBatchState(batch, cutoutTime);
		VerifySnapshot(opaqueSnapshot, batch, opaqueBase != nullptr,
			Priston::Render::BatchUsesAlphaTest(batch, opaqueBase), 0, 0.0f, 0.0f);
		VerifySnapshot(cutoutSnapshot, batch, cutoutBase != nullptr,
			Priston::Render::BatchUsesAlphaTest(batch, cutoutBase), 0, cutoutU, cutoutV);
		Require(!opaqueSnapshot.alphaTest && cutoutSnapshot.alphaTest &&
			!SameFloat(opaqueU, cutoutU),
			"automatic animation frame or capture-time UV state was not frozen");
	}

	void TestSecondaryOpacityAndMissingBase()
	{
		smMATERIAL material = {};
		smTEXTUREHANDLE base = {};
		smTEXTUREHANDLE opacity = {};
		std::strcpy(base.Name, "base.bmp");
		std::strcpy(opacity.Name, "mask.bmp");
		opacity.MapOpacity = 1;
		material.smTexture[0] = &base;
		material.smTexture[1] = &opacity;
		Priston::Render::MeshBatch batch = MakeBatch(&material, 2);
		batch.descriptor.mapOpacity = true;
		batch.descriptor.textureFormState[1] = smTEXSTATE_FS_SCROLL2;
		const DWORD renderTime = 128;
		float expectedU = 0.0f;
		float expectedV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 1, renderTime, &expectedU, &expectedV);
		const Priston::Render::ShadowBatchState secondary =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		VerifySnapshot(secondary, batch, true, true, 1, expectedU, expectedV);

		material.smTexture[0] = nullptr;
		const Priston::Render::ShadowBatchState missing =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		Require(!missing.hasBaseTexture && !missing.alphaTest && missing.alphaStage == 0 &&
			SameFloat(missing.uvOffset[0], 0.0f) && SameFloat(missing.uvOffset[1], 0.0f),
			"missing base texture was not captured as absent");
		Require(missing.geometry.legacyMaterial == nullptr,
			"missing-base snapshot retained legacy material pointer");
	}
}

int main()
{
	try
	{
		TestAutomaticAnimationSurvivesSourceDestruction();
		TestCaptureUsesCurrentAnimationFrameAndTime();
		TestSecondaryOpacityAndMissingBase();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
