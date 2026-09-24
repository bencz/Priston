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

int main()
{
	try
	{
		TestMaterialCapacity();
		TestAnimationValidationAndRollback();
		TestAnimationReplacement();
		TestTextureLayerBounds();
		TestRegistryReset();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
