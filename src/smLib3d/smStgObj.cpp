
#include "smd3d.h"
#include "smLib3d/LegacyLoadContext.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace
{
smStageObjectDrawCallback stageObjectDrawCallback = nullptr;
smStageObjectReleaseCallback stageObjectReleaseCallback = nullptr;
}

void smSetStageObjectRenderCallbacks(smStageObjectDrawCallback drawCallback,
	smStageObjectReleaseCallback releaseCallback)
{
	stageObjectDrawCallback = drawCallback;
	stageObjectReleaseCallback = releaseCallback;
}

void smAdvanceStageObjectFrame(smSTAGE_OBJ3D *object, DWORD now)
{
	if(!object || !object->Pattern)
		return;
	const DWORD elapsed = now - static_cast<DWORD>(object->LastDrawTime);
	const int maxFrame = object->Pattern->TmParent
		? object->Pattern->TmParent->MaxFrame
		: object->Pattern->MaxFrame;
	if(maxFrame <= 0)
	{
		// Texture animation uses renderTime separately. A static mesh must not
		// become a different deformation/upload just because a frame elapsed.
		object->Pattern->Frame = 0;
		object->LastDrawTime = static_cast<int>(now);
		return;
	}
	std::int64_t frame = static_cast<std::int64_t>(object->Pattern->Frame) +
		(static_cast<std::int64_t>(elapsed) << 1);
	if(maxFrame > 0 && frame > maxFrame)
	{
		frame -= maxFrame;
		if(frame >= maxFrame)
			frame = 160;
		if(frame < 160)
			frame += 160;
	}
	if(frame > std::numeric_limits<int>::max())
		frame = maxFrame > 0 ? 160 : std::numeric_limits<int>::max();
	object->Pattern->Frame = static_cast<int>(frame);
	object->LastDrawTime = static_cast<int>(now);
}


smSTAGE_OBJECT::smSTAGE_OBJECT()
{
	int x, y;
	nObj = 0;

	for(y = 0; y < MAP_SIZE; y++)
	{
		for(x = 0; x < MAP_SIZE; x++)
		{
			ObjectMap[x][y] = 0;
		}
	}

	SumCnt = 0;
}

smSTAGE_OBJECT::~smSTAGE_OBJECT()
{
	int cnt;

	for(cnt = nObj - 1; cnt >= 0; cnt--)
	{
		if(stageObjectReleaseCallback)
			stageObjectReleaseCallback(&mObj[cnt]);
		if(mObj[cnt].Pattern) delete mObj[cnt].Pattern;
	}

}

int smSTAGE_OBJECT::AddObject(smPAT3D *Pat, int x, int y, int z, int angX, int angY, int angZ)
{
	int w, h;
	smSTAGE_OBJ3D *obj;

	if(nObj >= MAX_STAGEOBJ) return FALSE;

	mObj[nObj].Pattern = Pat;

	mObj[nObj].Posi.x = x;
	mObj[nObj].Posi.y = y;
	mObj[nObj].Posi.z = z;

	mObj[nObj].Angle.x = angX;
	mObj[nObj].Angle.y = angY;
	mObj[nObj].Angle.z = angZ;

	mObj[nObj].sum = 0;
	mObj[nObj].LinkObj = 0;
	mObj[nObj].LastDrawTime = GetCurrentTime();

	w = (x >> (6 + FLOATNS)) & 0xFF;
	h = (z >> (6 + FLOATNS)) & 0xFF;

	if(ObjectMap[w][h] == 0)
	{
		ObjectMap[w][h] = &mObj[nObj];
	}
	else
	{
		obj = ObjectMap[w][h];
		while(obj != 0)
		{
			if(obj->LinkObj == 0) break;
			obj = obj->LinkObj;
		}
		obj->LinkObj = &mObj[nObj];
	}

	nObj++;

	return TRUE;
}


int smSTAGE_OBJECT::AddObject(smPAT3D *Pat)
{
	int w, h;
	smSTAGE_OBJ3D *obj;
	int x, y, z;

	if(nObj >= MAX_STAGEOBJ) return FALSE;

	mObj[nObj].Pattern = Pat;

	x = Pat->obj3d[0]->Tm._41;
	y = Pat->obj3d[0]->Tm._43;
	z = Pat->obj3d[0]->Tm._42;

	mObj[nObj].Posi.x = x;
	mObj[nObj].Posi.y = y;
	mObj[nObj].Posi.z = z;

	mObj[nObj].Angle.x = 0;
	mObj[nObj].Angle.y = 0;
	mObj[nObj].Angle.z = 0;

	mObj[nObj].sum = 0;
	mObj[nObj].LinkObj = 0;
	mObj[nObj].LastDrawTime = GetCurrentTime();

	w = (x >> (6 + FLOATNS)) & 0xFF;
	h = (z >> (6 + FLOATNS)) & 0xFF;

	if(ObjectMap[w][h] == 0)
	{
		ObjectMap[w][h] = &mObj[nObj];
	}
	else
	{
		obj = ObjectMap[w][h];
		while(obj != 0)
		{
			if(obj->LinkObj == 0) break;
			obj = obj->LinkObj;
		}
		obj->LinkObj = &mObj[nObj];
	}

	nObj++;

	return TRUE;
}



int smSTAGE_OBJECT::AddObjectFile(char *szFile, char *szBipFile)
{
	Priston::LegacyLoadScope loadScope;
	int w, h;
	smSTAGE_OBJ3D *obj;
	smPAT3D *Pat;
	smPAT3D *BipPat;
	int x, y, z;

	if(nObj >= MAX_STAGEOBJ) return FALSE;

	if(szBipFile)
	{


		smASE_SetPhysique(0);


		BipPat = smASE_ReadBone(szBipFile);
		smASE_SetPhysique(BipPat);
		if(!BipPat) return FALSE;
	}
	else
	{
		smASE_SetPhysique(0);
		BipPat = 0;
	}

	Pat = smASE_Read(szFile);
	if(!Pat)
	{
		if(BipPat)
		{
			delete BipPat;
			BipPat = 0;
		}
		return FALSE;
	}

	mObj[nObj].Pattern = Pat;
	mObj[nObj].BipPattern = BipPat;

	x = Pat->obj3d[0]->Tm._41;
	y = Pat->obj3d[0]->Tm._43;
	z = Pat->obj3d[0]->Tm._42;

	mObj[nObj].Posi.x = x;
	mObj[nObj].Posi.y = y;
	mObj[nObj].Posi.z = z;

	mObj[nObj].Angle.x = 0;
	mObj[nObj].Angle.y = 0;
	mObj[nObj].Angle.z = 0;

	mObj[nObj].sum = 0;
	mObj[nObj].LinkObj = 0;
	mObj[nObj].LastDrawTime = GetCurrentTime();

	w = (x >> (6 + FLOATNS)) & 0xFF;
	h = (z >> (6 + FLOATNS)) & 0xFF;

	if(ObjectMap[w][h] == 0)
	{
		ObjectMap[w][h] = &mObj[nObj];
	}
	else
	{
		obj = ObjectMap[w][h];
		while(obj != 0)
		{
			if(obj->LinkObj == 0) break;
			obj = obj->LinkObj;
		}
		obj->LinkObj = &mObj[nObj];
	}

	nObj++;

	return TRUE;
}

int smSTAGE_OBJECT::Draw(smSTAGE_OBJ3D *object)
{
	if(!object || !object->Pattern)
		return FALSE;

	const DWORD now = static_cast<DWORD>(GetCurrentTime());
	smAdvanceStageObjectFrame(object, now);
	object->sum = SumCnt;

	if(!stageObjectDrawCallback)
		return FALSE;
	return stageObjectDrawCallback(object, &Camera, &CameraAngle, now);
}

int smSTAGE_OBJECT::Draw(int x, int y, int z, int ax, int ay, int az)
{
	Camera = {x, y, z};
	CameraAngle = {ax, ay, az};

	// Modern stage rendering no longer builds the software renderer's global
	// MapPosi scanlines. Visit each prop once and let the shared render path cull
	// its current animated bounds independently in camera and light views.
	for(int index = 0; index < nObj; ++index)
		Draw(&mObj[index]);
	++SumCnt;
	return TRUE;
}
