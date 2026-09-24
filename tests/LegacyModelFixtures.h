#pragma once

#include "core/GameUnits.h"
#include "platform/Types.h"
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace Priston::LegacyFormat
{
// fPT's model exporter changes the signature, not the 32-bit object layout.
inline constexpr unsigned char ModelSignature[24] = {
    0xA5, 0x82, 0xAC, 0x58, 0x15, 0x98, 0x29, 0x8C,
    0x85, 0x9F, 0x12, 0xC8, 0x84, 0x1F, 0x74, 0x8C,
    0x8F, 0x42, 0x8F, 0xA8, 0x1B, 0x84, 0xAA, 0x00
};
inline bool IsModel(const char (&signature)[24])
{
    return std::memcmp(signature, "SMD Model data Ver 0.62", 23) == 0 ||
           std::memcmp(signature, ModelSignature, sizeof(ModelSignature)) == 0;
}
inline bool IsStage(const char (&signature)[24])
{
    return std::memcmp(signature, "SMD Stage data Ver 0.72", 23) == 0 ||
           std::memcmp(signature, "SMD Stage data Ver 0.73", 23) == 0;
}
}

#pragma pack(push, 4)

struct smVERTEX_FILE32
{
	int x, y, z;
	int nx, ny, nz;
};

struct smTM_ROT_FILE32
{
	int frame;
	float x, y, z, w;
};

struct smTM_POS_FILE32
{
	int   frame;
	float x, y, z;
};

struct smTM_SCALE_FILE32
{
	int frame;
	int x, y, z;
};

struct smFRAME_POS
{
	int StartFrame;
	int EndFrame;
	int PosNum;
	int PosCnt;
};

struct smDFILE_HEADER
{
	char szHeader[24];
	int ObjCounter;
	int MatCounter;
	int MatFilePoint;
	int First_ObjInfoPoint;
	int TmFrameCounter;
	smFRAME_POS TmFrame[32];
};

struct smDFILE_OBJINFO
{
	char szNodeName[32];
	int Length;
	int ObjFilePoint;
};





struct smTEXLINK_FILE32
{
	float u[3];
	float v[3];
	DWORD hTexture;
	DWORD NextTex;
};

struct smFACE_FILE32
{
	WORD v[4];
	struct { float u, v; } t[3];
	DWORD lpTexLink;
};

struct smSTAGE_VERTEX_FILE32
{
	DWORD sum;
	DWORD lpRendVertex;
	int x;
	int y;
	int z;
	short sDef_Color[4];
};

struct smSTAGE_FACE_FILE32
{
	DWORD sum;
	int CalcSum;
	WORD Vertex[4];
	DWORD lpTexLink;
	short VectNormal[4];
};

struct smMATERIAL_GROUP_FILE32
{
	DWORD Head;
	DWORD smMaterial;
	DWORD MaterialCount;
	int ReformTexture;
	int MaxMaterial;
	int LastSearchMaterial;
	char szLastSearchName[64];
};

struct smMATERIAL_FILE32
{
	DWORD InUse;
	DWORD TextureCounter;
	DWORD smTexture[8];
	DWORD TextureStageState[8];
	DWORD TextureFormState[8];
	int ReformTexture;
	int MapOpacity;
	DWORD TextureType;
	DWORD BlendType;
	DWORD Shade;
	DWORD TwoSide;
	DWORD SerialNum;
	struct { float r, g, b; } Diffuse;
	float Transparency;
	float SelfIllum;
	int TextureSwap;
	int MatFrame;
	int TextureClip;
	int UseState;
	int MeshState;
	int WindMeshBottom;
	DWORD smAnimTexture[32];
	DWORD AnimTexCounter;
	DWORD FrameMask;
	DWORD Shift_FrameSpeed;
	DWORD AnimationFrame;
};

struct smOBJ3D_FILE32
{
	DWORD Head;
	DWORD Vertex;
	DWORD Face;
	DWORD TexLink;
	DWORD Physique;
	smVERTEX_FILE32 ZeroVertex;
	int maxZ;
	int minZ;
	int maxY;
	int minY;
	int maxX;
	int minX;
	int dBound;
	int Bound;
	int MaxVertex;
	int MaxFace;
	int nVertex;
	int nFace;
	int nTexLink;
	int ColorEffect;
	DWORD ClipStates;
	POINT3D Posi;
	POINT3D CameraPosi;
	POINT3D Angle;
	int Trig[8];
	char NodeName[32];
	char NodeParent[32];
	DWORD pParent;
	smMATRIX Tm;
	smMATRIX TmInvert;
	smFMATRIX TmResult;
	smMATRIX TmRotate;
	smMATRIX mWorld;
	smMATRIX mLocal;
	int lFrame;
	float qx;
	float qy;
	float qz;
	float qw;
	int sx;
	int sy;
	int sz;
	int px;
	int py;
	int pz;
	DWORD TmRot;
	DWORD TmPos;
	DWORD TmScale;
	DWORD TmPrevRot;
	int TmRotCnt;
	int TmPosCnt;
	int TmScaleCnt;
	smFRAME_POS TmRotFrame[32];
	smFRAME_POS TmPosFrame[32];
	smFRAME_POS TmScaleFrame[32];
	int TmFrameCnt;
};

struct smSTAGE3D_FILE32
{
	DWORD Head;
	DWORD StageArea[256][256];
	DWORD AreaList;
	int AreaListCnt;
	int MemMode;
	DWORD SumCount;
	int CalcSumCount;
	DWORD Vertex;
	DWORD Face;
	DWORD TexLink;
	DWORD smLight;
	DWORD smMaterialGroup;
	DWORD StageObject;
	DWORD smMaterial;
	int nVertex;
	int nFace;
	int nTexLink;
	int nLight;
	int nVertColor;
	int Contrast;
	int Bright;
	POINT3D VectLight;
	DWORD lpwAreaBuff;
	int wAreaSize;
	RECT StageMapRect;
};

#pragma pack(pop)

static_assert(sizeof(smTEXLINK_FILE32) == 32, "Unexpected smTEXLINK file layout");
static_assert(sizeof(smFACE_FILE32) == 36, "Unexpected smFACE file layout");
static_assert(sizeof(smSTAGE_VERTEX_FILE32) == 28, "Unexpected smSTAGE_VERTEX file layout");
static_assert(sizeof(smSTAGE_FACE_FILE32) == 28, "Unexpected smSTAGE_FACE file layout");
static_assert(sizeof(smMATERIAL_GROUP_FILE32) == 88, "Unexpected smMATERIAL_GROUP file layout");
static_assert(sizeof(smMATERIAL_FILE32) == 320, "Unexpected smMATERIAL file layout");

// Frozen 32-bit asset layouts: native runtime pointers must never enter these
// structures. Values agree with the original SMD/SMB files and smtoase layouts.
static_assert(sizeof(smOBJ3D_FILE32) == 2236, "Unexpected model object file layout");
static_assert(offsetof(smOBJ3D_FILE32, TexLink) == 12, "Model texture relocation offset changed");
static_assert(offsetof(smOBJ3D_FILE32, TmRot) == 668, "Model animation file offset changed");
static_assert(offsetof(smOBJ3D_FILE32, TmRotFrame) == 696, "Model frame table file offset changed");
static_assert(sizeof(smSTAGE3D_FILE32) == 262260, "Unexpected stage file layout");
static_assert(offsetof(smSTAGE3D_FILE32, lpwAreaBuff) == 262236, "Stage area buffer file offset changed");

static_assert(sizeof(smVERTEX_FILE32) == 24);
static_assert(sizeof(smTM_ROT_FILE32) == 20 && sizeof(smTM_POS_FILE32) == 16 && sizeof(smTM_SCALE_FILE32) == 16);
