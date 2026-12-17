#include "render/materials/EffectMaterials.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }

DWORD GetSpeedSum(char *)
{
	return 0;
}

namespace
{
	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	void TestMaterialCapacity()
	{
		Priston::Render::EffectMaterialGroup group(1);
		char name[] = "capacity.bmp";
		Require(group.CreateTextureMaterial(name, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA) == 0,
			"first procedural material was not added");
		Require(group.CreateTextureMaterial(name, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA) == -1,
			"material capacity overflow was accepted");
		Require(group.MaterialCount == 1, "material capacity failure changed count");
		Require(group.smMaterial[0].smTexture[0]->UseCounter == 1,
			"material capacity failure retained a texture reference");
	}

	void TestAnimationValidationAndRollback()
	{
		Priston::Render::EffectMaterial material = {};
		material.InUse = 7;
		material.TextureType = 99;
		material.AnimTexCounter = 0;
		char first[] = "rollback-first.bmp";
		char *nullSecond[] = {first, nullptr};

		Priston::Render::EffectMaterialGroup group(1);
		Require(group.ChangeMaterialToAnimation(&material, nullSecond, 0, SMMAT_BLEND_ALPHA, TRUE) == FALSE,
			"zero animation count was accepted");
		Require(group.ChangeMaterialToAnimation(&material, nullSecond, 33, SMMAT_BLEND_ALPHA, TRUE) == FALSE,
			"oversized animation count was accepted");
		Require(material.InUse == 7 && material.TextureType == 99 && material.AnimTexCounter == 0,
			"invalid animation count changed material");
		Require(group.ChangeMaterialToAnimation(&material, nullSecond, 2, SMMAT_BLEND_ALPHA, TRUE) == FALSE,
			"null animation frame was accepted");
		Require(smTexture.Find(0, first) == -1, "failed conversion retained a new texture reference");
		Require(material.InUse == 7 && material.TextureType == 99 && material.AnimTexCounter == 0,
			"failed conversion changed material");
		Require(group.CreateAnimationMaterial(nullSecond, 2, SMMAT_BLEND_ALPHA, TRUE) == -1,
			"failed animation material consumed a material slot");
		Require(group.MaterialCount == 0, "failed animation material changed count");
	}

	void TestAnimationReplacement()
	{
		Priston::Render::EffectMaterial material = {};
		char oldFirst[] = "old-first.bmp";
		char oldSecond[] = "old-second.bmp";
		char newFirst[] = "new-first.bmp";
		char newSecond[] = "new-second.bmp";
		char *oldFrames[] = {oldFirst, oldSecond};
		char *newFrames[] = {newFirst, newSecond};
		Priston::Render::EffectMaterialGroup group(1);

		Require(group.ChangeMaterialToAnimation(&material, oldFrames, 2, SMMAT_BLEND_ALPHA, TRUE) == TRUE,
			"initial animation conversion failed");
		Require(group.ChangeMaterialToAnimation(&material, newFrames, 2, SMMAT_BLEND_ALPHA, TRUE) == TRUE,
			"replacement animation conversion failed");
		Require(smTexture.Find(0, oldFirst) == -1 && smTexture.Find(0, oldSecond) == -1,
			"replaced animation retained old texture references");
		Require(material.AnimTexCounter == 2 && material.smAnimTexture[0] && material.smAnimTexture[1],
			"replacement animation did not commit new frames");
		for(DWORD index = 0; index < material.AnimTexCounter; ++index)
			smTexture.Delete(material.smAnimTexture[index]);
	}

	void TestTextureLayerBounds()
	{
		Priston::Render::EffectMaterialGroup group(1);
		char name[] = "layers.bmp";
		Require(group.CreateTextureMaterial(name, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA) == 0,
			"layer fixture material was not created");
		for(int layer = 1; layer < 8; ++layer)
			Require(group.AddTexture(0, name) == TRUE, "valid texture layer was rejected");
		const auto* texture = group.smMaterial[0].smTexture[0];
		Require(texture->UseCounter == 8, "texture layer references were not retained");
		Require(group.AddTexture(0, name) == FALSE && group.AddTexture(-1, name) == FALSE &&
			group.AddTexture(1, name) == FALSE, "invalid material/layer append was accepted");
		Require(group.MaterialCount == 1 && group.smMaterial[0].TextureCounter == 8 &&
			texture->UseCounter == 8, "rejected layer changed material or texture ownership");
		group.Close();
		Require(smTexture.Find(0, name) == -1, "closing layered material retained texture leases");
	}

	int preloaded = 0;
	bool CountPreload(const Priston::Render::TextureReference *)
	{
		++preloaded;
		return true;
	}

	// One material's textures load without visiting the others, and the group's serial names its set of slots.
	void TestMaterialReadsAndSerial()
	{
		smSetTextureRenderCallbacks(CountPreload, nullptr, nullptr);
		Priston::Render::EffectMaterialGroup group(4);
		char first[] = "serial-first.bmp", second[] = "serial-second.bmp";
		const int a = group.CreateTextureMaterial(first, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA);
		const int b = group.CreateTextureMaterial(second, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA);
		Require(a == 0 && b == 1 && group.AddTexture(b, second) == TRUE, "serial fixture materials were not created");

		preloaded = 0;
		Require(group.ReadMaterialTextures(b) == 1 && preloaded == 1,
			"a material read visited other materials or read its shared texture twice");
		preloaded = 0;
		Require(group.ReadMaterialTextures(4) == 0 && group.ReadMaterialTextures(-1) == 0 && preloaded == 0,
			"a read past the materials loaded something");
		preloaded = 0;
		Require(group.ReadTextures() == 1 && preloaded == 1, "the group read missed a material or read one again");

		const auto serial = group.Serial;
		group.Close();
		Require(group.Serial != serial, "closing the materials kept their serial");
		const auto closed = group.Serial;
		group.Init(4);
		Require(group.Serial != closed && group.Serial != serial, "new material slots kept an old serial");
		Priston::Render::EffectMaterialGroup other(1);
		Require(other.Serial != group.Serial, "two groups share a serial");
		smSetTextureRenderCallbacks(nullptr, nullptr, nullptr);
	}

	void TestRegistryReset()
	{
		auto registry = std::make_unique<Priston::Render::TextureRegistry>();
		char first[] = "first.bmp", second[] = "second.bmp";
		Require(registry->Add(first) != nullptr, "texture registry insert failed");
		registry->Remove();
		registry->Init();
		Require(registry->Find(0, first) == -1 && registry->Add(second) != nullptr,
			"texture registry reset lost its reusable storage/lock");
		Require(registry->Find(0, second) >= 0, "texture registry lookup failed after reset");
	}
}

namespace
{
	int reloadCalls = 0;

	void CountReload()
	{
		++reloadCalls;
	}

	// ReadTextures asks the renderer only for the textures named since the last read, and every texture again once
	// the renderer dropped its images.
	void TestPendingTextureReads()
	{
		smTexture.Init();
		smSetTextureRenderCallbacks(&CountPreload, nullptr, &CountReload);
		char first[] = "pending-a.bmp", second[] = "pending-b.bmp", third[] = "pending-c.bmp";
		Priston::Render::TextureReference *a = smTexture.Add(first);
		smTexture.Add(second);
		preloaded = 0;
		Require(ReadTextures() == 2 && preloaded == 2, "the named textures were not read");
		Require(ReadTextures() == 0 && preloaded == 2, "a texture already read was read again");
		smTexture.Add(first);
		Require(ReadTextures() == 0 && preloaded == 2, "naming a texture again read it again");
		smTexture.Add(third);
		Require(ReadTextures() == 1 && preloaded == 3, "a newly named texture was not read alone");
		smTexture.Delete(a);
		smTexture.Delete(a);
		char fourth[] = "pending-d.bmp";
		smTexture.Add(fourth);
		Require(ReadTextures() == 1 && preloaded == 4, "a reused slot's new texture was not read");
		Require(RestoreTextures() == 3 && reloadCalls == 1 && preloaded == 7,
			"restored textures were not all read again");

		Priston::Render::EffectMaterialGroup group(4);
		char fifth[] = "pending-e.bmp";
		const int material = group.CreateTextureMaterial(fifth, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA);
		const int shared = group.CreateTextureMaterial(third, nullptr, FALSE, TRUE, FALSE, SMMAT_BLEND_ALPHA);
		Require(group.ReadMaterialTextures(shared) == 0 && group.ReadMaterialTextures(material) == 1 &&
				preloaded == 8 && ReadTextures() == 0 && preloaded == 8,
			"a material's read did not take its pending texture alone");
		smSetTextureRenderCallbacks(nullptr, nullptr, nullptr);
		smTexture.Init();
	}
}

int main()
{
	try
	{
		TestPendingTextureReads();
		TestMaterialCapacity();
		TestAnimationValidationAndRollback();
		TestAnimationReplacement();
		TestTextureLayerBounds();
		TestMaterialReadsAndSerial();
		TestRegistryReset();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
