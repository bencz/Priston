#pragma once

#include "platform/Platform.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>

#define		SQUARE_MODE					1
#define		NOSQUARE_MODE				2

extern int MipMapModeCreate;
extern int TextureSwapMode;

#define MAX_TEXTURE 5000

#define smTEXSTATE_FS_NONE		0
#define smTEXSTATE_FS_FORMX		1
#define smTEXSTATE_FS_FORMY		2
#define smTEXSTATE_FS_FORMZ		3
#define smTEXSTATE_FS_SCROLL	4
#define smTEXSTATE_FS_REFLEX	5

#define smTEXSTATE_FS_SCROLL2	6
#define smTEXSTATE_FS_SCROLL3	7
#define smTEXSTATE_FS_SCROLL4	8
#define smTEXSTATE_FS_SCROLL5	9
#define smTEXSTATE_FS_SCROLL6	10
#define smTEXSTATE_FS_SCROLL7	11
#define smTEXSTATE_FS_SCROLL8	12
#define smTEXSTATE_FS_SCROLL9	13
#define smTEXSTATE_FS_SCROLL10	14

#define smTEXSTATE_FS_SCROLLSLOW1	15
#define smTEXSTATE_FS_SCROLLSLOW2	16
#define smTEXSTATE_FS_SCROLLSLOW3	17
#define smTEXSTATE_FS_SCROLLSLOW4	18

#define SMTEX_TYPE_MULTIMIX		0x0000
#define SMTEX_TYPE_ANIMATION	0x0001

#define SMTEX_AUTOANIMATION		0x100

#define SMMAT_STAT_CHECK_FACE	0x00000001

#define SMMAT_BLEND_NONE		0x00
#define SMMAT_BLEND_ALPHA		0x01
#define SMMAT_BLEND_COLOR		0x02
#define SMMAT_BLEND_SHADOW		0x03
#define SMMAT_BLEND_LAMP		0x04
#define SMMAT_BLEND_ADDCOLOR	0x05
#define SMMAT_BLEND_INVSHADOW	0x06

namespace Priston::Render
{
struct MaterialColor
{
	float	r, g, b;
};

struct TextureReference
{
	char Name[64];
	char NameA[64];

	int Width, Height;
	int UsedTime;

	int UseCounter;

	int	MapOpacity;

	DWORD	TexSwapMode;

	TextureReference *TexChild;

	DWORD loadingFailed;

	// Presentation texture resolved from Name/NameA, including a failed load (-1).
	// Valid only while uiTextureGeneration equals the render system's generation.
	int uiTextureId;
	std::uint32_t uiTextureGeneration;
};

struct EffectMaterial
{
	DWORD			InUse;
	DWORD			TextureCounter;
	TextureReference	*smTexture[8];

	DWORD			TextureStageState[8];
	DWORD			TextureFormState[8];
	int				ReformTexture;

	int				MapOpacity;

	DWORD			TextureType;
	DWORD			BlendType;

	DWORD			Shade;
	DWORD			TwoSide;
	DWORD			SerialNum;

	MaterialColor		Diffuse;
	float			Transparency;
	float			SelfIllum;

	int				TextureSwap;
	int				MatFrame;
	int				TextureClip;

	int				UseState;
	int				MeshState;

	int				WindMeshBottom;

	TextureReference	*smAnimTexture[32];
	DWORD			AnimTexCounter;
	DWORD			FrameMask;
	DWORD			Shift_FrameSpeed;
	DWORD			AnimationFrame;

};

class TextureRegistry
{
public:

	DWORD			TexSpeedSum[MAX_TEXTURE];

	TextureReference Texture[MAX_TEXTURE];

	std::recursive_mutex cTextureSection;

	int LastTextureCnt;
	int TextureCnt;

	// Acceleration structures so Find()/Add() are O(1) average instead of scanning
	// all MAX_TEXTURE slots. codeIndex_ maps a name hash to every occupied slot
	// sharing it (collisions resolved by name compare in Find). freeSlots_ recycles
	// indices released by Delete(); highWater_ hands out never-used slots.
	std::unordered_multimap<DWORD, int> codeIndex_;
	std::vector<int> freeSlots_;
	int highWater_;
	// Slots whose image the renderer has not been asked for since it was named (or its images were dropped):
	// ReadTextures asks for these alone. queued_ marks the slots in pending_; a slot asked for meanwhile through its
	// material leaves the list when it is reached.
	std::vector<int> pending_;
	std::vector<unsigned char> queued_ = std::vector<unsigned char>(MAX_TEXTURE);

	TextureRegistry();
	~TextureRegistry() = default;
	TextureRegistry(const TextureRegistry&) = delete;
	TextureRegistry& operator=(const TextureRegistry&) = delete;

	void Init();
	int	 Remove();

	int Find(DWORD dwCode, char *Name);

	TextureReference *Add(char *name, char *nameA = 0);

	int Delete(TextureReference *lpTex);

	// With cTextureSection held.
	void Queue(int index);
	// Every named slot in use queued again (the renderer dropped its images).
	void QueueAll();
	// Whether the slot was waiting to be asked for; it no longer is.
	bool TakeQueued(int index);
};

class EffectMaterialGroup
{
public:
	EffectMaterial *smMaterial;
	DWORD MaterialCount;

	int ReformTexture;

	int MaxMaterial;

	int LastSearchMaterial;
	char szLastSearchName[64];

	// Changes whenever the material slots are created or released, so an index kept by another registry is
	// known to belong to this set of slots.
	std::uint64_t Serial = 0;

	EffectMaterialGroup();
	EffectMaterialGroup(int MaterialMax);
	~EffectMaterialGroup();

	// Owns material slots and their references in the shared texture registry.
	// Copying would release the same references twice.
	EffectMaterialGroup(const EffectMaterialGroup &) = delete;
	EffectMaterialGroup &operator=(const EffectMaterialGroup &) = delete;

	void Init(int MaterialMax);

	int Close();

	int CreateTextureMaterial(char *szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType);

	int	AddTexture(int MatNum, char *szBitmap, char *szOpacity = 0);

	// Refreshes the per-frame material state. Portable render backends keep
	// textures in their own cache, so no DirectDraw surface swapping is needed.
	int ReSwapMaterial(EffectMaterial *lpMaterial);

	int CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode);

	int ChangeMaterialToAnimation(EffectMaterial *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode);

	int SetMaterialAnimFrame(EffectMaterial *lpMaterial, int frame);

	EffectMaterial *FindMaterialFromTextureName(char *szName);

    EffectMaterial *FindNextMaterialFromTextureName();

    // Uploads every texture referenced by this material group through the active
    // client renderer. The engine keeps file/model data independent of the GPU.
    int ReadTextures();

    // Uploads the textures of one material.
    int ReadMaterialTextures(int materialIndex);

};
}

#define MATRIAL_MAX			5000

extern Priston::Render::EffectMaterial *smMaterial;
extern Priston::Render::EffectMaterialGroup	*smMaterialGroup;

extern Priston::Render::TextureRegistry smTexture;
extern int g_IsReadTextures;
extern DWORD VramTotal;

using smTexturePreloadCallback = bool (*)(const Priston::Render::TextureReference *texture);
using smTextureResidentBytesCallback = std::size_t (*)();
using smTextureReloadCallback = void (*)();

// Connects the shared material/texture registry to the active client renderer.
// Dedicated servers deliberately leave these callbacks unset: they parse the
// same material metadata but have no GPU resources to upload or restore.
void smSetTextureRenderCallbacks(smTexturePreloadCallback preload,
	smTextureResidentBytesCallback residentBytes, smTextureReloadCallback reload);

int InitMaterial();

int CloseMaterial();

int CreateTextureMaterial(char* szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType);

int	AddTexture(int MatNum, char *szBitmap, char *szOpacity = 0);

int CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode = TRUE);

int ChangeMaterialToAnimation(Priston::Render::EffectMaterial *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode = TRUE);

int SetMaterialAnimFrame(Priston::Render::EffectMaterial *lpMaterial, int frame);

int ReSwapMaterial(Priston::Render::EffectMaterial *lpMaterial);

extern int MaterialFrame;

int IncTextureFrame();

int smSetTextureLevel(int Level);

Priston::Render::EffectMaterial *FindMaterialFromTextureName(char *szName);

Priston::Render::EffectMaterial *FindNextMaterialFromTextureName();

int InitTexture();

int CloseTexture();

int ReadTextures();
int RestoreTextures();

void smLeaveTextureCriticalSection();

void smEnterTextureCriticalSection();

#define sMATS_SCRIPT_WIND		1
#define sMATS_SCRIPT_ANIM2		2
#define sMATS_SCRIPT_ANIM4		4
#define sMATS_SCRIPT_ANIM8		8
#define sMATS_SCRIPT_ANIM16		16

#define sMATS_SCRIPT_WINDZ1		0x0020
#define sMATS_SCRIPT_WINDZ2		0x0040
#define sMATS_SCRIPT_WINDX1		0x0080
#define sMATS_SCRIPT_WINDX2		0x0100

#define sMATS_SCRIPT_WATER		0x0200
#define sMATS_SCRIPT_NOTVIEW	0x0400

#define sMATS_SCRIPT_PASS		0x0800
#define sMATS_SCRIPT_NOTPASS	0x1000

#define sMATS_SCRIPT_RENDLATTER	0x2000

#define sMATS_SCRIPT_BLINK_COLOR		0x4000

#define sMATS_SCRIPT_CHECK_ICE			0x8000

#define sMATS_SCRIPT_ORG_WATER			0x10000
