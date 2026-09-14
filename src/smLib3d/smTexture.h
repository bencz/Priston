#pragma once

#include "smType.h"

#include <cstddef>
#include <unordered_map>
#include <vector>

#define		MIPMAP_FILELIST				5
#define		SQUARE_MODE					1
#define		NOSQUARE_MODE				2

extern int MipMapModeCreate;
extern int TextureSwapMode;




class smTEXTURE
{
public:



	DWORD			TexSpeedSum[MAX_TEXTURE];


	smTEXTUREHANDLE Texture[MAX_TEXTURE];

	CRITICAL_SECTION	cTextureSection;

	int LastTextureCnt;
	int TextureCnt;

	// Acceleration structures so Find()/Add() are O(1) average instead of scanning
	// all MAX_TEXTURE slots. codeIndex_ maps a name hash to every occupied slot
	// sharing it (collisions resolved by name compare in Find). freeSlots_ recycles
	// indices released by Delete(); highWater_ hands out never-used slots.
	std::unordered_multimap<DWORD, int> codeIndex_;
	std::vector<int> freeSlots_;
	int highWater_;


	smTEXTURE();
	~smTEXTURE();

	void Init();
	int	 Remove();




	int Find(DWORD dwCode, char *Name);


	smTEXTUREHANDLE *Add(char *name, char *nameA = 0);





	int Delete(smTEXTUREHANDLE *lpTex);

};

class smMATERIAL_GROUP
{
	DWORD	Head;
public:
	smMATERIAL *smMaterial;
	DWORD MaterialCount;

	int ReformTexture;

	int MaxMaterial;

	int LastSearchMaterial;
	char szLastSearchName[64];

	smMATERIAL_GROUP();
	smMATERIAL_GROUP(int MaterialMax);
	~smMATERIAL_GROUP();

	// Manages a texture table and a CRITICAL_SECTION freed in the destructor;
	// copying would double-free and corrupt the lock, so it is forbidden.
	smMATERIAL_GROUP(const smMATERIAL_GROUP &) = delete;
	smMATERIAL_GROUP &operator=(const smMATERIAL_GROUP &) = delete;


	void Init(int MaterialMax);

	int Close();


	int GetSaveSize();

	int SaveFile(HANDLE hFile);

	int LoadFile(HANDLE hFile);


	int DeleteUnuseMaterial();

	int AddMaterial(ASE_MATERIAL *aseMaterial, char *szScript = 0);

	int CreateTextureMaterial(char *szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType);

	int	AddTexture(int MatNum, char *szBitmap, char *szOpacity = 0);


	int CheckMatreialTextureSwap();

	// Refreshes the per-frame material state. Portable render backends keep
	// textures in their own cache, so no DirectDraw surface swapping is needed.
	int ReSwapMaterial(smMATERIAL *lpMaterial);

	int IncTextureFrame();

	int CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode);

	int ChangeMaterialToAnimation(smMATERIAL *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode);

	int SetMaterialAnimFrame(smMATERIAL *lpMaterial, int frame);

	smMATERIAL *FindMaterialFromTextureName(char *szName);

    smMATERIAL *FindNextMaterialFromTextureName();

    // Uploads every texture referenced by this material group through the active
    // client renderer. The engine keeps file/model data independent of the GPU.
    int ReadTextures(int mipMap = 0);




};



#define MATRIAL_MAX			5000


extern smMATERIAL *smMaterial;
extern smMATERIAL_GROUP	*smMaterialGroup;

extern smTEXTURE smTexture;
extern int g_IsReadTextures;
extern DWORD VramTotal;

enum class smMATERIAL_TEXTURE_LOAD_MODE
{
	RenderResources,
	SimulationMetadata
};

// The simulation mode still reads and validates complete material records,
// including the fields used by collision and water rules, but does not retain
// GPU resource handles for a dedicated server.
void smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE mode);
smMATERIAL_TEXTURE_LOAD_MODE smGetMaterialTextureLoadMode();

using smTexturePreloadCallback = bool (*)(const smTEXTUREHANDLE *texture);
using smTextureResidentBytesCallback = std::size_t (*)();
using smTextureReloadCallback = void (*)();

// Connects the shared material/texture registry to the active client renderer.
// Dedicated servers deliberately leave these callbacks unset: they parse the
// same material metadata but have no GPU resources to upload or restore.
void smSetTextureRenderCallbacks(smTexturePreloadCallback preload,
	smTextureResidentBytesCallback residentBytes, smTextureReloadCallback reload);



int InitMaterial();

int CloseMaterial();


int AddMaterial(ASE_MATERIAL *aseMaterial);

int DeleteUnuseMaterial();

int CreateTextureMaterial(char* szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType);

int	AddTexture(int MatNum, char *szBitmap, char *szOpacity = 0);

int CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode = TRUE);

int ChangeMaterialToAnimation(smMATERIAL *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode = TRUE);

int SetMaterialAnimFrame(smMATERIAL *lpMaterial, int frame);


int CheckMatreialTextureSwap();

int ReSwapMaterial(smMATERIAL *lpMaterial);

extern int MaterialFrame;

int IncTextureFrame();


int SetTextureSwapMode(int mode);


int smSetTextureLevel(int Level);



smMATERIAL *FindMaterialFromTextureName(char *szName);

smMATERIAL *FindNextMaterialFromTextureName();







int InitTexture();

int CloseTexture();

int ReadTextures();
int RestoreTextures();


void ReleaseTextureAll();
int PopReleaseTexture();


void smLeaveTextureCriticalSection();

void smEnterTextureCriticalSection();


int DisplayError(HDC hdc, int x, int y);
int AddErrorList(char *szErrMsg);
