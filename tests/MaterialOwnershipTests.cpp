#include "smLib3d/smd3d.h"

#include <cstdio>
#include <cstring>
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

	void SetName(char (&destination)[64], const char *source)
	{
		std::strncpy(destination, source, sizeof(destination) - 1);
		destination[sizeof(destination) - 1] = 0;
	}

	void TestMaterialCapacity()
	{
		smMATERIAL_GROUP group(1);
		ASE_MATERIAL source = {};
		source.TextureCounter = 1;
		SetName(source.BITMAP[0], "capacity.bmp");
		Require(group.AddMaterial(&source) == 0, "first material was not added");
		Require(group.AddMaterial(&source) == -1, "material capacity overflow was accepted");
		Require(group.MaterialCount == 1, "material capacity failure changed count");
	}

	void TestAnimationValidationAndRollback()
	{
		smMATERIAL material = {};
		material.InUse = 7;
		material.TextureType = 99;
		material.AnimTexCounter = 0;
		char first[] = "rollback-first.bmp";
		char *nullSecond[] = {first, nullptr};

		smMATERIAL_GROUP group(1);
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
		smMATERIAL material = {};
		char oldFirst[] = "old-first.bmp";
		char oldSecond[] = "old-second.bmp";
		char newFirst[] = "new-first.bmp";
		char newSecond[] = "new-second.bmp";
		char *oldFrames[] = {oldFirst, oldSecond};
		char *newFrames[] = {newFirst, newSecond};
		smMATERIAL_GROUP group(1);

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
}

int main()
{
	try
	{
		TestMaterialCapacity();
		TestAnimationValidationAndRollback();
		TestAnimationReplacement();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
