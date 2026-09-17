#include "smd3d.h"
#ifdef _WIN32
#include <io.h>
#endif
#include "smFileFormat.h"
#include "LegacyBinaryReader.h"
#if !defined(_WIN32)
#include "platform/Window.h"
#endif
#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include <vector>
#include <utility>
#include "core/diagnostics/Log.h"



namespace
{
	// RAII guard for the texture pool's CRITICAL_SECTION. Works on both backends:
	// Win32's native CRITICAL_SECTION (recursive) and the Linux shim
	// (std::recursive_mutex). Recursive matters because Add() calls Find() while
	// already holding the lock.
	struct TextureLock
	{
		CRITICAL_SECTION *section_;
		explicit TextureLock(CRITICAL_SECTION &section) : section_(&section) { EnterCriticalSection(section_); }
		~TextureLock() { LeaveCriticalSection(section_); }
		TextureLock(const TextureLock &) = delete;
		TextureLock &operator=(const TextureLock &) = delete;
	};

	smTexturePreloadCallback texturePreloadCallback = nullptr;
	smTextureResidentBytesCallback textureResidentBytesCallback = nullptr;
	smTextureReloadCallback textureReloadCallback = nullptr;
	smMATERIAL_TEXTURE_LOAD_MODE materialTextureLoadMode =
		smMATERIAL_TEXTURE_LOAD_MODE::RenderResources;

	bool RegisterMaterialTextures()
	{
		return materialTextureLoadMode == smMATERIAL_TEXTURE_LOAD_MODE::RenderResources;
	}

	void PumpWindowDuringTextureLoad(unsigned int &processed)
	{
		++processed;
		if((processed & 0x7u) != 0)
			return;
#if defined(_WIN32)
		smPlayWindowMessage();
#else
		Priston::Platform::PumpNativeWindowEvents();
#endif
	}
}

void smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE mode)
{
	materialTextureLoadMode = mode;
}

smMATERIAL_TEXTURE_LOAD_MODE smGetMaterialTextureLoadMode()
{
	return materialTextureLoadMode;
}

#define ERROR_LIST_MAX 32
#define ERROR_LIST_MASK (ERROR_LIST_MAX - 1)

char szErrorList[ERROR_LIST_MAX][200];
int ErrorListCnt = 0;


int AddErrorList(char *szErrMsg)
{
	int cnt = ErrorListCnt & ERROR_LIST_MASK;

	strncpy(szErrorList[cnt], szErrMsg, sizeof(szErrorList[cnt]));

	ErrorListCnt++;

	return ErrorListCnt;
}

int DisplayError(HDC hdc, int x, int y)
{
	int dy = y;

	for(int cnt = ErrorListCnt - ERROR_LIST_MASK; cnt < ErrorListCnt; cnt++)
	{
		if(cnt >= 0)
		{
			int mcnt = cnt & ERROR_LIST_MASK;
			int len = lstrlen(szErrorList[mcnt]);

			dy += 14;
		}
	}

	return TRUE;
}





#define MAX_MAP_BLINK_COLOR_TIME 8

const char *szBlinkTimeScript[MAX_MAP_BLINK_COLOR_TIME] =
{
	"BLINK_TIME1:",
	"BLINK_TIME2:",
	"BLINK_TIME3:",
	"BLINK_TIME4:",
	"BLINK_TIME5:",
	"BLINK_TIME6:",
	"BLINK_TIME7:",
	"BLINK_TIME8:",
};

const DWORD dwBlinkTimeCode[MAX_MAP_BLINK_COLOR_TIME] =
{
	9, 10, 11, 12, 13, 14, 15, 16,
};





int MipMapModeCreate;
int TextureSwapMode = TRUE;
int g_IsReadTextures = 1;
static int TexturHalfSize = FALSE;




static char MipMapFileListBuff[MIPMAP_FILELIST][16] = { "", "_mm1", "_mm2", "_mm3", "_mm4", };

static int MipMapCount = 0;
static char MipMapFileBuff[MIPMAP_FILELIST][126] = { 0, };
static int MipMapCountA = 0;
static char MipMapFileABuff[MIPMAP_FILELIST][126] = { 0, };
static char FileTypeBuff[16] = { 0, };



int MaterialFrame = 0;


int SetTextureSwapMode(int mode)
{
	int OldValue = TextureSwapMode;

	TextureSwapMode = mode;

	return OldValue;
}


int smSetTextureLevel(int Level)
{
	switch(Level)
	{
		case 0:

		TextureSwapMode = FALSE;
		TexturHalfSize = 0;
		break;

		case 1:

		TextureSwapMode = TRUE;
		TexturHalfSize = 0;
		break;

		case 2:

		TextureSwapMode = TRUE;
		TexturHalfSize = 1;
		break;

		case 3:

		TextureSwapMode = TRUE;
		TexturHalfSize = 2;
		break;
	}

	return TRUE;
}



smTEXTURE::smTEXTURE()
{
	Init();
}

smTEXTURE::~smTEXTURE()
{
	// Pairs with the InitializeCriticalSection in Init(). Previously this lived in
	// Remove(), which deleted the lock mid-life (UB if another thread was waiting,
	// and a leak when the object was re-initialized afterwards).
	DeleteCriticalSection(&cTextureSection);
}

void smTEXTURE::Init()
{


	ZeroMemory(TexSpeedSum, sizeof(TexSpeedSum));


	ZeroMemory(Texture, sizeof(smTEXTUREHANDLE) * MAX_TEXTURE);
	TextureCnt = 0;

	codeIndex_.clear();
	freeSlots_.clear();
	highWater_ = 0;

	InitializeCriticalSection(&cTextureSection);

}

int smTEXTURE::Remove()
{

	EnterCriticalSection(&cTextureSection);

	for(int cnt = 0; cnt < MAX_TEXTURE; cnt++)
	{
		if(Texture[cnt].UseCounter > 0)
		{
			Texture[cnt].UseCounter = 0;
		}
	}

	// All slots are now free; reset the accelerators so Add() starts fresh.
	codeIndex_.clear();
	freeSlots_.clear();
	highWater_ = 0;

	LeaveCriticalSection(&cTextureSection);

	return TRUE;
}





int smTEXTURE::Find(DWORD dwCode, char *Name)
{
	// Protects codeIndex_/Texture[] against concurrent Add() from the field
	// streaming worker thread while the main thread looks textures up.
	TextureLock lock(cTextureSection);

	std::pair<std::unordered_multimap<DWORD, int>::iterator, std::unordered_multimap<DWORD, int>::iterator> range = codeIndex_.equal_range(dwCode);
	for(std::unordered_multimap<DWORD, int>::iterator it = range.first; it != range.second; ++it)
	{
		int cnt = it->second;
		if(Texture[cnt].UseCounter && _stricmp(Texture[cnt].Name, Name) == 0)
			return cnt;
	}

	return -1;
}



smTEXTUREHANDLE *smTEXTURE::Add(char *name, char *nameA)
{
	// Held across the whole insert (Find + slot allocation + index update) so two
	// threads can't hand out the same slot or corrupt codeIndex_/freeSlots_. The
	// lock is recursive, so the nested Find() below is fine.
	TextureLock lock(cTextureSection);
	if(!name || strlen(name) >= sizeof(Texture[0].Name) ||
		(nameA && strlen(nameA) >= sizeof(Texture[0].NameA)))
	{
		Log::getInstance()->output(LOG_ERROR,
			"Texture name exceeds its storage limit: %s", name ? name : "(null)");
		return nullptr;
	}

	int cnt = 0;



	extern DWORD GetSpeedSum(char *szName);
	DWORD dwCode = GetSpeedSum(name);
	int TexNum = Find(dwCode, name);

	if(TexNum >= 0)
	{
		LastTextureCnt = TexNum;
		Texture[TexNum].UseCounter++;
		return &Texture[TexNum];
	}

	// Grab a recycled slot if one is available, otherwise hand out the next
	// never-used slot. Replaces the former O(MAX_TEXTURE) scan for a free entry.
	if(!freeSlots_.empty())
	{
		cnt = freeSlots_.back();
		freeSlots_.pop_back();
	}
	else if(highWater_ < MAX_TEXTURE)
	{
		cnt = highWater_++;
	}
	else
	{
		Log::getInstance()->output(LOG_ERROR,
			"Texture table exhausted (%d entries) while adding %s", MAX_TEXTURE, name);
		return NULL;
	}

	TextureCnt = cnt;


	strcpy_s(Texture[TextureCnt].Name, sizeof(Texture[TextureCnt].Name), name);

	if(nameA)
	{
		strcpy_s(Texture[TextureCnt].NameA, sizeof(Texture[TextureCnt].NameA), nameA);
	}
	else
	{
		Texture[TextureCnt].NameA[0] = 0;
	}

	Texture[TextureCnt].TexSwapMode = TextureSwapMode;
	Texture[TextureCnt].UseCounter++;



	TexSpeedSum[TextureCnt] = dwCode;

	codeIndex_.insert(std::make_pair(dwCode, TextureCnt));


	return &Texture[TextureCnt];
}


int smTEXTURE::Delete(smTEXTUREHANDLE *lpTex)
{
	// Same lock as Add()/Find(): the index/free-list mutation must be atomic vs
	// concurrent texture loads.
	TextureLock lock(cTextureSection);

	if(lpTex->UseCounter <= 0)
		return FALSE;

	lpTex->UseCounter--;

	if(lpTex->UseCounter <= 0)
	{

		lpTex->Width = 0;
		lpTex->Height = 0;

		// Slot is now empty: drop its hash-index entry and recycle the index.
		int index = (int)(lpTex - Texture);
		if(index >= 0 && index < MAX_TEXTURE)
		{
			std::pair<std::unordered_multimap<DWORD, int>::iterator, std::unordered_multimap<DWORD, int>::iterator> range = codeIndex_.equal_range(TexSpeedSum[index]);
			for(std::unordered_multimap<DWORD, int>::iterator it = range.first; it != range.second; ++it)
			{
				if(it->second == index)
				{
					codeIndex_.erase(it);
					break;
				}
			}
			freeSlots_.push_back(index);
		}

	}

	return lpTex->UseCounter;
}





smTEXTURE smTexture;




smMATERIAL_GROUP::smMATERIAL_GROUP()
{
	smMaterial = nullptr;
	MaterialCount = 0;

	ReformTexture = 0;

	MaxMaterial = 0;

	LastSearchMaterial = 0;
	ZeroMemory(szLastSearchName, sizeof(szLastSearchName));
}

smMATERIAL_GROUP::smMATERIAL_GROUP(int MaterialMax)
{
	Init(MaterialMax);
}

smMATERIAL_GROUP::~smMATERIAL_GROUP()
{
	Close();
}

void smMATERIAL_GROUP::Init(int MaterialMax)
{
	Head = 0;
	MaterialCount = 0;
	MaxMaterial = MaterialMax;
	ReformTexture = 0;

	this->smMaterial = new smMATERIAL[MaterialMax]();
	//ZeroMemory(this->smMaterial, sizeof(smMATERIAL) * MaterialMax);
}

int smMATERIAL_GROUP::Close()
{
	for(DWORD cnt = 0; cnt < MaterialCount; cnt++)
	{
		if(smMaterial[cnt].InUse)
		{
			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].TextureCounter; tcnt++)
			{
				if(smMaterial[cnt].smTexture[tcnt])
					smTexture.Delete(smMaterial[cnt].smTexture[tcnt]);
			}

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].AnimTexCounter; tcnt++)
			{
				if(smMaterial[cnt].smAnimTexture[tcnt])
					smTexture.Delete(smMaterial[cnt].smAnimTexture[tcnt]);
			}
		}
	}

	if(smMaterial)
	{
		delete[] smMaterial;
		smMaterial = nullptr;
	}

	MaterialCount = 0;
	MaxMaterial = 0;
	return TRUE;
}

#define TEXFILENAME_SIZE 64

namespace
{
	void CopyMaterialToFile32(smMATERIAL_FILE32 *fileMaterial, const smMATERIAL &material)
	{
		ZeroMemory(fileMaterial, sizeof(*fileMaterial));
		fileMaterial->InUse = material.InUse;
		fileMaterial->TextureCounter = material.TextureCounter;
		memcpy(fileMaterial->TextureStageState, material.TextureStageState, sizeof(fileMaterial->TextureStageState));
		memcpy(fileMaterial->TextureFormState, material.TextureFormState, sizeof(fileMaterial->TextureFormState));
		fileMaterial->ReformTexture = material.ReformTexture;
		fileMaterial->MapOpacity = material.MapOpacity;
		fileMaterial->TextureType = material.TextureType;
		fileMaterial->BlendType = material.BlendType;
		fileMaterial->Shade = material.Shade;
		fileMaterial->TwoSide = material.TwoSide;
		fileMaterial->SerialNum = material.SerialNum;
		fileMaterial->Diffuse = material.Diffuse;
		fileMaterial->Transparency = material.Transparency;
		fileMaterial->SelfIllum = material.SelfIllum;
		fileMaterial->TextureSwap = material.TextureSwap;
		fileMaterial->MatFrame = material.MatFrame;
		fileMaterial->TextureClip = material.TextureClip;
		fileMaterial->UseState = material.UseState;
		fileMaterial->MeshState = material.MeshState;
		fileMaterial->WindMeshBottom = material.WindMeshBottom;
		fileMaterial->AnimTexCounter = material.AnimTexCounter;
		fileMaterial->FrameMask = material.FrameMask;
		fileMaterial->Shift_FrameSpeed = material.Shift_FrameSpeed;
		fileMaterial->AnimationFrame = material.AnimationFrame;
	}

	void CopyMaterialFromFile32(smMATERIAL *material, const smMATERIAL_FILE32 &fileMaterial)
	{
		ZeroMemory(material, sizeof(*material));
		material->InUse = fileMaterial.InUse;
		material->TextureCounter = fileMaterial.TextureCounter;
		memcpy(material->TextureStageState, fileMaterial.TextureStageState, sizeof(material->TextureStageState));
		memcpy(material->TextureFormState, fileMaterial.TextureFormState, sizeof(material->TextureFormState));
		material->ReformTexture = fileMaterial.ReformTexture;
		material->MapOpacity = fileMaterial.MapOpacity;
		material->TextureType = fileMaterial.TextureType;
		material->BlendType = fileMaterial.BlendType;
		material->Shade = fileMaterial.Shade;
		material->TwoSide = fileMaterial.TwoSide;
		material->SerialNum = fileMaterial.SerialNum;
		material->Diffuse = fileMaterial.Diffuse;
		material->Transparency = fileMaterial.Transparency;
		material->SelfIllum = fileMaterial.SelfIllum;
		material->TextureSwap = fileMaterial.TextureSwap;
		material->MatFrame = fileMaterial.MatFrame;
		material->TextureClip = fileMaterial.TextureClip;
		material->UseState = fileMaterial.UseState;
		material->MeshState = fileMaterial.MeshState;
		material->WindMeshBottom = fileMaterial.WindMeshBottom;
		material->AnimTexCounter = fileMaterial.AnimTexCounter;
		material->FrameMask = fileMaterial.FrameMask;
		material->Shift_FrameSpeed = fileMaterial.Shift_FrameSpeed;
		material->AnimationFrame = fileMaterial.AnimationFrame;
	}

	using MaterialNamePair = std::pair<std::string, std::string>;

	bool ReadMaterialName(const std::vector<char> &blob, std::size_t &offset, std::string &name)
	{
		if (offset >= blob.size())
			return false;
		const char *begin = blob.data() + offset;
		const char *end = static_cast<const char *>(memchr(begin, 0, blob.size() - offset));
		if (!end || static_cast<std::size_t>(end - begin) >= TEXFILENAME_SIZE)
			return false;
		name.assign(begin, end);
		offset += static_cast<std::size_t>(end - begin) + 1;
		return true;
	}

	bool ParseMaterialNames(const std::vector<char> &blob, std::size_t textureCount,
		std::vector<MaterialNamePair> &parsed)
	{
		std::size_t offset = 0;
		parsed.clear();
		for (std::size_t index = 0; index < textureCount; ++index)
		{
			MaterialNamePair pair;
			if (!ReadMaterialName(blob, offset, pair.first) ||
				!ReadMaterialName(blob, offset, pair.second))
				break;
			parsed.push_back(std::move(pair));
		}
		if (parsed.size() == textureCount && offset == blob.size())
			return true;

		// A few ZeroPT models serialize one texture pair with zero padding
		// between the two names. Keep this recovery limited to one pair so
		// an empty alpha name cannot be confused with the next texture.
		parsed.clear();
		if (textureCount != 1)
			return false;
		offset = 0;
		MaterialNamePair pair;
		if (!ReadMaterialName(blob, offset, pair.first) || pair.first.empty())
			return false;
		while (offset < blob.size() && blob[offset] == 0)
			++offset;
		if (offset < blob.size())
		{
			const char *begin = blob.data() + offset;
			const char *end = static_cast<const char *>(memchr(begin, 0, blob.size() - offset));
			if (end)
			{
				if (static_cast<std::size_t>(end - begin) >= TEXFILENAME_SIZE)
					return false;
				pair.second.assign(begin, end);
				offset += static_cast<std::size_t>(end - begin) + 1;
				if (std::any_of(blob.begin() + offset, blob.end(), [](char byte) { return byte != 0; }))
					return false;
			}
			else
			{
				// The MPThell/RPThell assets omit the final byte and NUL
				// of an alpha name otherwise identical to the base name.
				pair.second.assign(begin, blob.data() + blob.size());
				if (pair.first.size() != pair.second.size() + 1 ||
					pair.first.compare(0, pair.second.size(), pair.second) != 0)
						return false;
				pair.second = pair.first;
			}
		}
		parsed.push_back(std::move(pair));
		return true;
	}
}

int smMATERIAL_GROUP::GetSaveSize()
{

	int size = sizeof(smMATERIAL_GROUP_FILE32);

	for(DWORD cnt = 0; cnt < MaterialCount; cnt++)
	{
		size += sizeof(smMATERIAL_FILE32);
		if(smMaterial[cnt].InUse)
		{
			size += sizeof(int);

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].TextureCounter; tcnt++)
			{
				int len = lstrlen(smMaterial[cnt].smTexture[tcnt]->Name) + 1;
				int alen = lstrlen(smMaterial[cnt].smTexture[tcnt]->NameA) + 1;

				size += len;
				size += alen;
			}

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].AnimTexCounter; tcnt++)
			{
				int len = lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->Name) + 1;
				int alen = lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->NameA) + 1;

				size += len;
				size += alen;
			}

		}
	}
	return size;
}

int smMATERIAL_GROUP::SaveFile(HANDLE hFile)
{
	DWORD dwAcess = 0;

	smMATERIAL_GROUP_FILE32 fileGroup = {};
	fileGroup.Head = Head;
	fileGroup.MaterialCount = MaterialCount;
	fileGroup.ReformTexture = ReformTexture;
	fileGroup.MaxMaterial = MaxMaterial;
	fileGroup.LastSearchMaterial = LastSearchMaterial;
	memcpy(fileGroup.szLastSearchName, szLastSearchName, sizeof(fileGroup.szLastSearchName));

	int size = WriteFile(hFile, &fileGroup, sizeof(fileGroup), &dwAcess, NULL);

	for(DWORD cnt = 0; cnt < MaterialCount; cnt++)
	{
		smMATERIAL_FILE32 fileMaterial;
		CopyMaterialToFile32(&fileMaterial, smMaterial[cnt]);
		size += WriteFile(hFile, &fileMaterial, sizeof(fileMaterial), &dwAcess, NULL);

		if(smMaterial[cnt].InUse)
		{
			int len = 0;

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].TextureCounter; tcnt++)
			{
				len += lstrlen(smMaterial[cnt].smTexture[tcnt]->Name) + 1;
				len += lstrlen(smMaterial[cnt].smTexture[tcnt]->NameA) + 1;
			}
			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].AnimTexCounter; tcnt++)
			{
				len += lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->Name) + 1;
				len += lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->NameA) + 1;
			}

			size += WriteFile(hFile, &len, sizeof(int), &dwAcess, NULL);

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].TextureCounter; tcnt++)
			{
				len = lstrlen(smMaterial[cnt].smTexture[tcnt]->Name) + 1;
				size += WriteFile(hFile, smMaterial[cnt].smTexture[tcnt]->Name, len, &dwAcess, NULL);
				len = lstrlen(smMaterial[cnt].smTexture[tcnt]->NameA) + 1;
				size += WriteFile(hFile, smMaterial[cnt].smTexture[tcnt]->NameA, len, &dwAcess, NULL);
			}

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].AnimTexCounter; tcnt++)
			{
				len = lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->Name) + 1;
				size += WriteFile(hFile, smMaterial[cnt].smAnimTexture[tcnt]->Name, len, &dwAcess, NULL);
				len = lstrlen(smMaterial[cnt].smAnimTexture[tcnt]->NameA) + 1;
				size += WriteFile(hFile, smMaterial[cnt].smAnimTexture[tcnt]->NameA, len, &dwAcess, NULL);
			}
		}
	}

	return size;
}

int smMATERIAL_GROUP::LoadFile(HANDLE hFile)
{
	try
	{
		Priston::LegacyBinaryReader reader(hFile);
		const auto fileGroup = reader.Record<smMATERIAL_GROUP_FILE32>();
		Priston::LegacyBinaryReader::Require(fileGroup.MaterialCount <= MATRIAL_MAX, "Invalid material count");
		reader.CheckBytes(static_cast<std::uint64_t>(fileGroup.MaterialCount) * sizeof(smMATERIAL_FILE32));
		smMATERIAL_GROUP loaded(static_cast<int>(fileGroup.MaterialCount));
		loaded.Head = fileGroup.Head;
		loaded.MaterialCount = fileGroup.MaterialCount;
		loaded.ReformTexture = fileGroup.ReformTexture;
		loaded.LastSearchMaterial = 0;
		memset(loaded.szLastSearchName, 0, sizeof(loaded.szLastSearchName));
		for (DWORD index = 0; index < loaded.MaterialCount; ++index)
		{
			const auto fileMaterial = reader.Record<smMATERIAL_FILE32>();
			Priston::LegacyBinaryReader::Require(fileMaterial.TextureCounter <= 8 && fileMaterial.AnimTexCounter <= 32, "Invalid material texture count");
			CopyMaterialFromFile32(&loaded.smMaterial[index], fileMaterial);
			if (!fileMaterial.InUse)
			{
				continue;
			}
			const int length = reader.Record<int>();
			Priston::LegacyBinaryReader::Require(length >= 0 && length <= 4096, "Invalid material name-blob length");
			auto names = reader.Array<char>(static_cast<std::size_t>(length));
			std::vector<MaterialNamePair> parsedNames;
			Priston::LegacyBinaryReader::Require(
				ParseMaterialNames(names, fileMaterial.TextureCounter + fileMaterial.AnimTexCounter, parsedNames),
				"Invalid material texture names");
			std::size_t nameIndex = 0;
			auto loadTexture = [&]() -> smTEXTUREHANDLE *
			{
				auto &pair = parsedNames[nameIndex++];
				if (!RegisterMaterialTextures())
					return nullptr;
				smTEXTUREHANDLE *texture = smTexture.Add(pair.first.data(),
					pair.second.empty() ? nullptr : pair.second.data());
				Priston::LegacyBinaryReader::Require(texture != nullptr, "Cannot allocate legacy texture handle");
				return texture;
			};
			for (DWORD texture = 0; texture < fileMaterial.TextureCounter; ++texture)
				loaded.smMaterial[index].smTexture[texture] = loadTexture();
			for (DWORD texture = 0; texture < fileMaterial.AnimTexCounter; ++texture)
				loaded.smMaterial[index].smAnimTexture[texture] = loadTexture();
		}
		Close();
		std::swap(smMaterial, loaded.smMaterial);
		std::swap(MaterialCount, loaded.MaterialCount);
		std::swap(MaxMaterial, loaded.MaxMaterial);
		Head = loaded.Head;
		ReformTexture = loaded.ReformTexture;
		LastSearchMaterial = 0;
		memset(szLastSearchName, 0, sizeof(szLastSearchName));
		return 1;
	}
	catch (const std::exception &error)
	{
		Log::getInstance()->output(LOG_ERROR, "Material read failed: %s", error.what());
		return 0;
	}
}

int smMATERIAL_GROUP::DeleteUnuseMaterial()
{
	int dcnt = 0;

	for(DWORD cnt = 0; cnt < MaterialCount; cnt++)
	{
		if(smMaterial[cnt].InUse == TRUE)
		{
			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].TextureCounter; tcnt++)
				if(smMaterial[cnt].smTexture[tcnt])
					smTexture.Delete(smMaterial[cnt].smTexture[tcnt]);

			for(DWORD tcnt = 0; tcnt < smMaterial[cnt].AnimTexCounter; tcnt++)
				if(smMaterial[cnt].smAnimTexture[tcnt])
					smTexture.Delete(smMaterial[cnt].smAnimTexture[tcnt]);

			ZeroMemory(&smMaterial[cnt], sizeof(smMATERIAL));

			dcnt++;
		}
	}

	return dcnt;
}

int smMATERIAL_GROUP::AddMaterial(ASE_MATERIAL *aseMaterial, char *szScript)
{
	int cnt, len;
	int AnimCount, FrameSpeed;
	int MatNum;
	char *lpAnimFileList[16];
	char *szDirectory;
	char *lpScript;
	char szTemp[64];

	if(!aseMaterial || aseMaterial->TextureCounter < 0 || aseMaterial->TextureCounter > 8 ||
		MaterialCount >= static_cast<DWORD>(MaxMaterial))
	{
		Log::getInstance()->output(LOG_ERROR, "Material table exhausted while adding ASE material");
		return -1;
	}

	MatNum = MaterialCount;
	MaterialCount++;

	smMaterial[MatNum].InUse = TRUE;
	smMaterial[MatNum].Shade = TRUE;
	smMaterial[MatNum].BlendType = SMMAT_BLEND_ALPHA;
	smMaterial[MatNum].TwoSide = aseMaterial->TwoSide;
	smMaterial[MatNum].ReformTexture = 0;


	if(!aseMaterial->MAP_OPACITY[0])
	{
		for(cnt = 0; cnt < aseMaterial->TextureCounter; cnt++)
		{
			smMaterial[MatNum].smTexture[cnt] = smTexture.Add(aseMaterial->BITMAP[cnt]);
			smMaterial[MatNum].TextureStageState[cnt] = aseMaterial->BitmapStateState[cnt];
			smMaterial[MatNum].TextureFormState[cnt] = aseMaterial->BitmapFormState[cnt];
			smMaterial[MatNum].ReformTexture += aseMaterial->BitmapFormState[cnt];
		}
		smMaterial[MatNum].MapOpacity = FALSE;
	}
	else
	{


		if(aseMaterial->TextureCounter > 1)
		{
			for(cnt = 0; cnt < aseMaterial->TextureCounter - 1; cnt++)
			{
				smMaterial[MatNum].smTexture[cnt] = smTexture.Add(aseMaterial->BITMAP[cnt], aseMaterial->MAP_OPACITY);
				smMaterial[MatNum].TextureStageState[cnt] = aseMaterial->BitmapStateState[cnt];
				smMaterial[MatNum].TextureFormState[cnt] = aseMaterial->BitmapFormState[cnt];
				smMaterial[MatNum].ReformTexture += aseMaterial->BitmapFormState[cnt];
			}

			smMaterial[MatNum].smTexture[cnt] = smTexture.Add(aseMaterial->BITMAP[cnt]);
			smMaterial[MatNum].TextureStageState[cnt] = aseMaterial->BitmapStateState[cnt];
			smMaterial[MatNum].TextureFormState[cnt] = aseMaterial->BitmapFormState[cnt];
			smMaterial[MatNum].ReformTexture += aseMaterial->BitmapFormState[cnt];
		}
		else
		{
			for(cnt = 0; cnt < aseMaterial->TextureCounter; cnt++)
			{
				smMaterial[MatNum].smTexture[cnt] = smTexture.Add(aseMaterial->BITMAP[cnt], aseMaterial->MAP_OPACITY);
				smMaterial[MatNum].TextureStageState[cnt] = aseMaterial->BitmapStateState[cnt];
				smMaterial[MatNum].TextureFormState[cnt] = aseMaterial->BitmapFormState[cnt];
				smMaterial[MatNum].ReformTexture += aseMaterial->BitmapFormState[cnt];
			}
		}

		smMaterial[MatNum].MapOpacity = TRUE;

	}


	if(smMaterial[MatNum].ReformTexture) ReformTexture++;

	smMaterial[MatNum].TextureCounter = aseMaterial->TextureCounter;
	smMaterial[MatNum].Transparency = aseMaterial->Transparency;
	smMaterial[MatNum].SelfIllum = aseMaterial->SelfIllum;
	smMaterial[MatNum].Diffuse = aseMaterial->Diffuse;

	smMaterial[MatNum].UseState = aseMaterial->ScriptState;
	smMaterial[MatNum].TextureType = SMTEX_TYPE_MULTIMIX;

	if(aseMaterial->BlendType)
		smMaterial[MatNum].BlendType = aseMaterial->BlendType;


	if(smMaterial[MatNum].Transparency == 0)
		smMaterial[MatNum].MeshState = SMMAT_STAT_CHECK_FACE;


	if((aseMaterial->ScriptState&sMATS_SCRIPT_WIND))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDZ1;
		smMaterial[MatNum].MeshState = 0;
	}
	if((aseMaterial->ScriptState&sMATS_SCRIPT_WINDX1))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDX1;
		smMaterial[MatNum].MeshState = 0;
	}
	if((aseMaterial->ScriptState&sMATS_SCRIPT_WINDX2))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDX2;
		smMaterial[MatNum].MeshState = 0;
	}
	if((aseMaterial->ScriptState&sMATS_SCRIPT_WINDZ1))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDZ1;
		smMaterial[MatNum].MeshState = 0;
	}
	if((aseMaterial->ScriptState&sMATS_SCRIPT_WINDZ2))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDZ2;
		smMaterial[MatNum].MeshState = 0;
	}

	if((aseMaterial->ScriptState&sMATS_SCRIPT_WINDZ2))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WINDZ2;
		smMaterial[MatNum].MeshState = 0;
	}

	if((aseMaterial->ScriptState&sMATS_SCRIPT_WATER))
	{
		smMaterial[MatNum].WindMeshBottom = sMATS_SCRIPT_WATER;
		smMaterial[MatNum].MeshState = 0;
	}


	if((aseMaterial->ScriptState&sMATS_SCRIPT_NOTPASS))
	{
		smMaterial[MatNum].MeshState = SMMAT_STAT_CHECK_FACE;
	}
	else
	{
		if((aseMaterial->ScriptState&sMATS_SCRIPT_PASS))
		{
			smMaterial[MatNum].MeshState = 0;
		}
	}

	if((aseMaterial->ScriptState&sMATS_SCRIPT_RENDLATTER))
	{
		smMaterial[MatNum].MeshState |= sMATS_SCRIPT_RENDLATTER;
	}



	if((aseMaterial->ScriptState & sMATS_SCRIPT_CHECK_ICE))
		smMaterial[MatNum].MeshState |= sMATS_SCRIPT_CHECK_ICE;




	if((aseMaterial->ScriptState & sMATS_SCRIPT_ORG_WATER))
		smMaterial[MatNum].MeshState = sMATS_SCRIPT_ORG_WATER;



	AnimCount = 0;
	if(szScript)
	{
		if(aseMaterial->ScriptState&sMATS_SCRIPT_ANIM2) AnimCount = 2;
		if(aseMaterial->ScriptState&sMATS_SCRIPT_ANIM4) AnimCount = 4;
		if(aseMaterial->ScriptState&sMATS_SCRIPT_ANIM8) AnimCount = 8;
		if(aseMaterial->ScriptState&sMATS_SCRIPT_ANIM16) AnimCount = 16;
	}

	if(AnimCount)
	{
		len = lstrlen(szScript);

		for(cnt = 0; cnt < len; cnt++)
		{
			if(szScript[cnt] == 'a' && szScript[cnt + 1] == 'n' &&
			   szScript[cnt + 2] == 'i' && szScript[cnt + 3] == 'm')
			{
				for(cnt = cnt; cnt < len; cnt++)
				{
					if(szScript[cnt] == ':') break;
				}
				break;
			}
		}

		if(cnt < len)
		{
			cnt++;
			lpScript = &szScript[cnt];
			FrameSpeed = 0;

			for(cnt = cnt; cnt < len; cnt++)
			{
				if(szScript[cnt] == ':')
				{
					FrameSpeed = atoi(&szScript[cnt + 1]);
					szScript[cnt] = 0;
					break;
				}
			}

			szDirectory = SetDirectoryFromFile(aseMaterial->BITMAP[0]);

			if(szDirectory)
			{
				for(cnt = 0; cnt < AnimCount; cnt++)
				{
					lpAnimFileList[cnt] = new char[64];

					strcpy_s(szTemp, sizeof(szTemp), szDirectory);
					lstrcat(szTemp, lpScript);
					wsprintf(lpAnimFileList[cnt], szTemp, cnt);
				}

				const int animationChanged = ChangeMaterialToAnimation(&smMaterial[MatNum], lpAnimFileList, AnimCount, smMaterial[MatNum].BlendType, TRUE);
				if(FrameSpeed) smMaterial[MatNum].Shift_FrameSpeed = FrameSpeed;

				smMaterial[MatNum].Transparency = aseMaterial->Transparency;

				for(cnt = AnimCount - 1; cnt >= 0; cnt--)
				{
					if(lpAnimFileList[cnt])
					{
						delete[] lpAnimFileList[cnt];
						lpAnimFileList[cnt] = nullptr;
					}

				}

				if(!animationChanged)
				{
					for(cnt = 0; cnt < smMaterial[MatNum].TextureCounter; cnt++)
					{
						if(smMaterial[MatNum].smTexture[cnt])
							smTexture.Delete(smMaterial[MatNum].smTexture[cnt]);
					}
					if(smMaterial[MatNum].ReformTexture)
						ReformTexture--;
					ZeroMemory(&smMaterial[MatNum], sizeof(smMATERIAL));
					MaterialCount--;
					return -1;
				}
			}
		}
	}



	if((aseMaterial->ScriptState & sMATS_SCRIPT_BLINK_COLOR) && smMaterial[MatNum].WindMeshBottom == 0)
	{
		for(cnt = 0; cnt < MAX_MAP_BLINK_COLOR_TIME; cnt++)
		{
			if(strstr(szScript, szBlinkTimeScript[cnt]) != 0)
				break;
		}

		if(cnt >= MAX_MAP_BLINK_COLOR_TIME)
			smMaterial[MatNum].WindMeshBottom = dwBlinkTimeCode[0];
		else
			smMaterial[MatNum].WindMeshBottom = dwBlinkTimeCode[cnt];
	}


	aseMaterial->Regist++;
	aseMaterial->RegistNum = MatNum;

	return MatNum;
}


int smMATERIAL_GROUP::CreateTextureMaterial(char *szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType)
{
	if(MaterialCount >= static_cast<DWORD>(MaxMaterial))
	{
		Log::getInstance()->output(LOG_ERROR,
			"Material table exhausted (%d entries) while adding %s",
			MaxMaterial, szBitmap ? szBitmap : "(null)");
		return -1;
	}

	smTEXTUREHANDLE *texture = smTexture.Add(szBitmap, szOpacity);
	if(!texture)
		return -1;

	int MatNum = MaterialCount;
	MaterialCount++;

	smMaterial[MatNum].InUse = TRUE;
	smMaterial[MatNum].Shade = Shade;
	smMaterial[MatNum].TwoSide = TwoSide;

	smMaterial[MatNum].smTexture[0] = texture;


	smMaterial[MatNum].ReformTexture = 0;

	smMaterial[MatNum].TextureStageState[0] = 0;
	smMaterial[MatNum].TextureFormState[0] = 0;

	smMaterial[MatNum].smTexture[0]->TexSwapMode = TexSwap;
	smMaterial[MatNum].MapOpacity = FALSE;

	smMaterial[MatNum].TextureCounter = 1;
	smMaterial[MatNum].Transparency = 0;


	smMaterial[MatNum].UseState = 0;
	smMaterial[MatNum].TextureType = SMTEX_TYPE_MULTIMIX;
	smMaterial[MatNum].BlendType = BlendType;


	smMaterial[MatNum].InUse++;

	return MatNum;
}


int smMATERIAL_GROUP::AddTexture(int MatNum, char *szBitmap, char *szOpacity)
{
	int cnt = smMaterial[MatNum].TextureCounter;

	if(szOpacity)
		smMaterial[MatNum].smTexture[cnt] = smTexture.Add(szBitmap, szOpacity);
	else
		smMaterial[MatNum].smTexture[cnt] = smTexture.Add(szBitmap);

	if(smMaterial[MatNum].smTexture[cnt])
		smMaterial[MatNum].TextureCounter++;

	return TRUE;
}


smMATERIAL *smMATERIAL_GROUP::FindNextMaterialFromTextureName()
{
	char *szName = szLastSearchName;


	for(DWORD cnt = LastSearchMaterial; cnt < MaterialCount; cnt++)
	{
		if(smMaterial[cnt].InUse)
		{

			for(DWORD cnt2 = 0; cnt2 < smMaterial[cnt].TextureCounter; cnt2++)
			{
				if(lstrcmpi(smMaterial[cnt].smTexture[cnt2]->Name, szName) == 0)
				{
					return &smMaterial[cnt];
				}
			}

			for(DWORD cnt2 = 0; cnt2 < smMaterial[cnt].AnimTexCounter; cnt2++)
			{
				if(lstrcmpi(smMaterial[cnt].smAnimTexture[cnt2]->Name, szName) == 0)
				{
					return &smMaterial[cnt];
				}
			}

		}
	}

	return NULL;
}


smMATERIAL *smMATERIAL_GROUP::FindMaterialFromTextureName(char *szName)
{
	if(!szName)
		return nullptr;
	LastSearchMaterial = 0;

	size_t size = strlen(szName);

	if(size >= sizeof(szLastSearchName))
	{
		Log::getInstance()->output(LOG_ERROR,
			"smMATERIAL_GROUP::FindMaterialFromTextureName: texture name exceeds %zu bytes: %s",
			sizeof(szLastSearchName) - 1, szName);
		return nullptr;
	}

	strcpy_s(szLastSearchName, szName);

	return FindNextMaterialFromTextureName();
}


int smMATERIAL_GROUP::SetMaterialAnimFrame(smMATERIAL *lpMaterial, int frame)
{
	int OldFrame = lpMaterial->AnimationFrame;
	lpMaterial->AnimationFrame = frame;

	return OldFrame;
}




int smMATERIAL_GROUP::ChangeMaterialToAnimation(smMATERIAL *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	static const int MaxAnimationTextures = 32;
	if(!lpMaterial || !szBitmap || NumTex < 1 || NumTex > MaxAnimationTextures)
		return FALSE;

	std::array<smTEXTUREHANDLE *, MaxAnimationTextures> newTextures = {};
	for(int cnt = 0; cnt < NumTex; cnt++)
	{
		if(!szBitmap[cnt])
		{
			for(int index = 0; index < cnt; index++)
				smTexture.Delete(newTextures[index]);
			return FALSE;
		}

		newTextures[cnt] = smTexture.Add(szBitmap[cnt]);
		if(!newTextures[cnt])
		{
			for(int index = 0; index < cnt; index++)
				smTexture.Delete(newTextures[index]);
			return FALSE;
		}
	}

	for(int cnt = 0; cnt < NumTex; cnt++)
		newTextures[cnt]->TexSwapMode = FALSE;

	const DWORD oldAnimationCount = std::min<DWORD>(lpMaterial->AnimTexCounter, MaxAnimationTextures);
	for(DWORD cnt = 0; cnt < oldAnimationCount; cnt++)
	{
		if(lpMaterial->smAnimTexture[cnt])
			smTexture.Delete(lpMaterial->smAnimTexture[cnt]);
	}
	// Animation keeps the first base texture; secondary mix layers are no
	// longer referenced after TextureCounter becomes one. Release their leases.
	const DWORD oldTextureCount = std::min<DWORD>(lpMaterial->TextureCounter, 8);
	for(DWORD cnt = 1; cnt < oldTextureCount; ++cnt)
	{
		if(lpMaterial->smTexture[cnt])
			smTexture.Delete(lpMaterial->smTexture[cnt]);
		lpMaterial->smTexture[cnt] = nullptr;
	}
	ZeroMemory(lpMaterial->smAnimTexture, sizeof(lpMaterial->smAnimTexture));
	for(int cnt = 0; cnt < NumTex; cnt++)
		lpMaterial->smAnimTexture[cnt] = newTextures[cnt];


	lpMaterial->MapOpacity = FALSE;
	lpMaterial->TextureCounter = 1;
	lpMaterial->Transparency = 0;

	lpMaterial->AnimTexCounter = NumTex;
	lpMaterial->FrameMask = NumTex - 1;
	lpMaterial->Shift_FrameSpeed = 6;

	lpMaterial->UseState = 0;
	lpMaterial->TextureType = SMTEX_TYPE_ANIMATION;
	lpMaterial->BlendType = BlendType;


	if(AutoAnimMode)
		lpMaterial->AnimationFrame = SMTEX_AUTOANIMATION;
	else
		lpMaterial->AnimationFrame = 0;

	lpMaterial->InUse++;

	return TRUE;
}



int smMATERIAL_GROUP::CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	if(MaterialCount >= static_cast<DWORD>(MaxMaterial))
		return -1;

	int cnt = MaterialCount;
	smMATERIAL* lpMaterial = &smMaterial[cnt];
	ZeroMemory(lpMaterial, sizeof(smMATERIAL));

	lpMaterial->InUse = TRUE;
	lpMaterial->Shade = FALSE;
	lpMaterial->TwoSide = TRUE;

	if(!ChangeMaterialToAnimation(lpMaterial, szBitmap, NumTex, BlendType, AutoAnimMode))
	{
		ZeroMemory(lpMaterial, sizeof(smMATERIAL));
		return -1;
	}

	MaterialCount++;
	return cnt;
}




int smMATERIAL_GROUP::IncTextureFrame()
{
	return TRUE;
}




int smMATERIAL_GROUP::CheckMatreialTextureSwap()
{
	return TRUE;
}

int smMATERIAL_GROUP::ReSwapMaterial(smMATERIAL *lpMaterial)
{
	if(!lpMaterial)
		return FALSE;

	// DirectDraw used TextureClip to select a temporary reduced surface when a
	// texture had been evicted. The modern texture cache owns residency and
	// size selection, while the material frame still has to advance so the
	// renderer does not repeat this work for every face.
	lpMaterial->MatFrame = MaterialFrame;
	lpMaterial->TextureClip = FALSE;
	return TRUE;
}

int smMATERIAL_GROUP::ReadTextures(int)
{
	if(!g_IsReadTextures || !texturePreloadCallback)
		return 0;

	int loaded = 0;
	unsigned int processed = 0;
	TextureLock lock(smTexture.cTextureSection);
	for(DWORD materialIndex = 0; materialIndex < MaterialCount; ++materialIndex)
	{
		smMATERIAL &material = smMaterial[materialIndex];
		if(!material.InUse)
			continue;

		if(material.TextureType == SMTEX_TYPE_ANIMATION)
		{
			for(DWORD textureIndex = 0; textureIndex < material.AnimTexCounter; ++textureIndex)
			{
				if(!material.smAnimTexture[textureIndex])
					continue;
				if(texturePreloadCallback(material.smAnimTexture[textureIndex]))
					++loaded;
				PumpWindowDuringTextureLoad(processed);
			}
		}
		else
		{
			for(DWORD textureIndex = 0; textureIndex < material.TextureCounter; ++textureIndex)
			{
				if(!material.smTexture[textureIndex])
					continue;
				if(texturePreloadCallback(material.smTexture[textureIndex]))
					++loaded;
				PumpWindowDuringTextureLoad(processed);
			}
		}
	}

	const std::size_t residentBytes = textureResidentBytesCallback ? textureResidentBytesCallback() : 0;
	VramTotal = static_cast<DWORD>(std::min<std::size_t>(residentBytes, std::numeric_limits<DWORD>::max()));
	return loaded;
}




smMATERIAL *smMaterial = nullptr;
smMATERIAL_GROUP *smMaterialGroup = nullptr;
DWORD VramTotal = 0;

void smSetTextureRenderCallbacks(smTexturePreloadCallback preload,
	smTextureResidentBytesCallback residentBytes, smTextureReloadCallback reload)
{
	texturePreloadCallback = preload;
	textureResidentBytesCallback = residentBytes;
	textureReloadCallback = reload;
}

int InitMaterial()
{
	smMaterialGroup = new smMATERIAL_GROUP(MATRIAL_MAX);
	smMaterial = smMaterialGroup->smMaterial;

	MaterialFrame = 0;

	return TRUE;
}

int CloseMaterial()
{
	if(smMaterialGroup)
	{
		delete smMaterialGroup;
		smMaterialGroup = nullptr;
	}

	return TRUE;
}

int DeleteUnuseMaterial()
{
	return smMaterialGroup->DeleteUnuseMaterial();
}

int AddMaterial(ASE_MATERIAL *aseMaterial)
{
	return smMaterialGroup->AddMaterial(aseMaterial);
}

int CreateTextureMaterial(char* szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType)
{
	return smMaterialGroup->CreateTextureMaterial(szBitmap, szOpacity, TwoSide, Shade, TexSwap, BlendType);
}

int AddTexture(int MatNum, char *szBitmap, char *szOpacity)
{
	return smMaterialGroup->AddTexture(MatNum, szBitmap, szOpacity);
}

smMATERIAL *FindNextMaterialFromTextureName()
{
	return smMaterialGroup->FindNextMaterialFromTextureName();
}

smMATERIAL *FindMaterialFromTextureName(char *szName)
{
	return smMaterialGroup->FindMaterialFromTextureName(szName);
}

int SetMaterialAnimFrame(smMATERIAL *lpMaterial, int frame)
{
	return smMaterialGroup->SetMaterialAnimFrame(lpMaterial, frame);
}

int ChangeMaterialToAnimation(smMATERIAL *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	return smMaterialGroup->ChangeMaterialToAnimation(lpMaterial, szBitmap, NumTex, BlendType, AutoAnimMode);
}

int CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	return smMaterialGroup->CreateAnimationMaterial(szBitmap, NumTex, BlendType, AutoAnimMode);
}

int IncTextureFrame()
{
	MaterialFrame++;
	return MaterialFrame;
}

int CheckMatreialTextureSwap()
{
	return smMaterialGroup->CheckMatreialTextureSwap();
}

int ReadTextures()
{
	if(!g_IsReadTextures || !texturePreloadCallback)
		return 0;

	int loaded = 0;
	unsigned int processed = 0;
	TextureLock lock(smTexture.cTextureSection);
	for(int index = 0; index < MAX_TEXTURE; ++index)
	{
		smTEXTUREHANDLE &texture = smTexture.Texture[index];
		if(texture.UseCounter <= 0 || !texture.Name[0])
			continue;
		if(texturePreloadCallback(&texture))
			++loaded;
		PumpWindowDuringTextureLoad(processed);
	}

	const std::size_t residentBytes = textureResidentBytesCallback ? textureResidentBytesCallback() : 0;
	VramTotal = static_cast<DWORD>(std::min<std::size_t>(residentBytes, std::numeric_limits<DWORD>::max()));
	CheckMatreialTextureSwap();
	return loaded;
}

int RestoreTextures()
{
	if(textureReloadCallback)
		textureReloadCallback();
	return ReadTextures();
}

int ReSwapMaterial(smMATERIAL *lpMaterial)
{
	return smMaterialGroup ? smMaterialGroup->ReSwapMaterial(lpMaterial) : FALSE;
}



int InitTexture()
{
	smTexture.Init();
	return TRUE;
}

int CloseTexture()
{
	smTexture.Remove();

	return TRUE;
}


void smEnterTextureCriticalSection()
{
	EnterCriticalSection(&smTexture.cTextureSection);
}


void smLeaveTextureCriticalSection()
{
	LeaveCriticalSection(&smTexture.cTextureSection);
}

int hresult;



DWORD GetDibInfoHeaderSize(BYTE *lpDib)
{
	return ((BITMAPINFOHEADER *)lpDib)->biSize;
}
WORD GetDibWidth(BYTE *lpDib)
{
	if(GetDibInfoHeaderSize(lpDib) + sizeof(BITMAPCOREHEADER))
		return (WORD)(((BITMAPCOREHEADER *)lpDib)->bcWidth);
	else
		return (WORD)(((BITMAPINFOHEADER *)lpDib)->biWidth);
}
WORD GetDibHeight(BYTE *lpDib)
{
	if(GetDibInfoHeaderSize(lpDib) == sizeof(BITMAPCOREHEADER))
		return (WORD)(((BITMAPCOREHEADER *)lpDib)->bcHeight);
	else
		return (WORD)(((BITMAPINFOHEADER *)lpDib)->biHeight);
}

WORD GetDibBitCount(BYTE *lpDib)
{
	return ((BITMAPINFOHEADER *)lpDib)->biBitCount;
}

BYTE *GetDibBitsAddr(BYTE *lpDib)
{
	DWORD dwNumColors, dwColorTableSize;
	WORD wBitCount;

	if(GetDibInfoHeaderSize(lpDib) == sizeof(BITMAPCOREHEADER))
	{
		wBitCount = ((BITMAPCOREHEADER *)lpDib)->bcBitCount;
		if(wBitCount != 24)
			dwNumColors = 1L << wBitCount;
		else dwNumColors = 0;
		dwColorTableSize = dwNumColors * sizeof(RGBTRIPLE);
	}
	else
	{
		wBitCount = ((BITMAPINFOHEADER *)lpDib)->biBitCount;
		if(GetDibInfoHeaderSize(lpDib) >= 36)
			dwNumColors = ((BITMAPINFOHEADER *)lpDib)->biClrUsed;
		else
			dwNumColors = 0;
		if(dwNumColors == 0)
		{
			if(wBitCount != 24)
				dwNumColors = 1L << wBitCount;
			else
				dwNumColors = 0;
		}
		dwColorTableSize = dwNumColors * sizeof(RGBQUAD);
	}
	return lpDib + GetDibInfoHeaderSize(lpDib) + dwColorTableSize;
}
