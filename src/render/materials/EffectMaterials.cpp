#include "render/materials/EffectMaterials.h"
#ifdef _WIN32
#include <io.h>
#endif
#include <algorithm>
#include <atomic>
#include <array>
#include <limits>
#include <string>
#include <vector>
#include <utility>
#include "core/diagnostics/Log.h"

using Priston::Render::EffectMaterial;
using Priston::Render::EffectMaterialGroup;
using Priston::Render::TextureReference;
using Priston::Render::TextureRegistry;
using Priston::Render::MaterialColor;

extern DWORD GetSpeedSum(char *szName);

namespace
{
	using TextureLock = std::lock_guard<std::recursive_mutex>;

	smTexturePreloadCallback texturePreloadCallback = nullptr;
	smTextureResidentBytesCallback textureResidentBytesCallback = nullptr;
	smTextureReloadCallback textureReloadCallback = nullptr;
}

int MipMapModeCreate;
int TextureSwapMode = TRUE;
int g_IsReadTextures = 1;

int MaterialFrame = 0;

int smSetTextureLevel(int Level)
{
	switch(Level)
	{
		case 0:

		TextureSwapMode = FALSE;
		break;

		case 1:

		TextureSwapMode = TRUE;
		break;

		case 2:

		TextureSwapMode = TRUE;
		break;

		case 3:

		TextureSwapMode = TRUE;
		break;
	}

	return TRUE;
}

TextureRegistry::TextureRegistry()
{
	Init();
}

void TextureRegistry::Init()
{
	TextureLock lock(cTextureSection);

	ZeroMemory(TexSpeedSum, sizeof(TexSpeedSum));

	ZeroMemory(Texture, sizeof(TextureReference) * MAX_TEXTURE);
	TextureCnt = 0;
	LastTextureCnt = 0;

	codeIndex_.clear();
	freeSlots_.clear();
	highWater_ = 0;
	pending_.clear();
	std::fill(queued_.begin(), queued_.end(), 0);
}

void TextureRegistry::Queue(int index)
{
	if(queued_[index])
		return;
	queued_[index] = 1;
	pending_.push_back(index);
}

void TextureRegistry::QueueAll()
{
	TextureLock lock(cTextureSection);
	for(int index = 0; index < highWater_; ++index)
		if(Texture[index].UseCounter > 0 && Texture[index].Name[0])
			Queue(index);
}

bool TextureRegistry::TakeQueued(int index)
{
	if(index < 0 || index >= MAX_TEXTURE || !queued_[index])
		return false;
	queued_[index] = 0;
	return true;
}

int TextureRegistry::Remove()
{

	TextureLock lock(cTextureSection);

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
	pending_.clear();
	std::fill(queued_.begin(), queued_.end(), 0);

	return TRUE;
}

int TextureRegistry::Find(DWORD dwCode, char *Name)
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

TextureReference *TextureRegistry::Add(char *name, char *nameA)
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

	DWORD dwCode = ::GetSpeedSum(name);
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
	Texture[TextureCnt].uiTextureGeneration = 0;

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
	Queue(TextureCnt);

	TexSpeedSum[TextureCnt] = dwCode;

	codeIndex_.insert(std::make_pair(dwCode, TextureCnt));

	return &Texture[TextureCnt];
}

int TextureRegistry::Delete(TextureReference *lpTex)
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

TextureRegistry smTexture;

namespace
{
std::uint64_t NextMaterialGroupSerial()
{
	static std::atomic<std::uint64_t> serial{0};
	return ++serial;
}
}

EffectMaterialGroup::EffectMaterialGroup()
{
	Serial = NextMaterialGroupSerial();
	smMaterial = nullptr;
	MaterialCount = 0;

	ReformTexture = 0;

	MaxMaterial = 0;

	LastSearchMaterial = 0;
	ZeroMemory(szLastSearchName, sizeof(szLastSearchName));
}

EffectMaterialGroup::EffectMaterialGroup(int MaterialMax)
{
	Init(MaterialMax);
}

EffectMaterialGroup::~EffectMaterialGroup()
{
	Close();
}

void EffectMaterialGroup::Init(int MaterialMax)
{
	Serial = NextMaterialGroupSerial();
	MaterialCount = 0;
	MaxMaterial = MaterialMax;
	ReformTexture = 0;

	this->smMaterial = new EffectMaterial[MaterialMax]();
	//ZeroMemory(this->smMaterial, sizeof(smMATERIAL) * MaterialMax);
}

int EffectMaterialGroup::Close()
{
	Serial = NextMaterialGroupSerial();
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

int EffectMaterialGroup::CreateTextureMaterial(char *szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType)
{
	if(MaterialCount >= static_cast<DWORD>(MaxMaterial))
	{
		Log::getInstance()->output(LOG_ERROR,
			"Material table exhausted (%d entries) while adding %s",
			MaxMaterial, szBitmap ? szBitmap : "(null)");
		return -1;
	}

	TextureReference *texture = smTexture.Add(szBitmap, szOpacity);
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

int EffectMaterialGroup::AddTexture(int MatNum, char *szBitmap, char *szOpacity)
{
	if(MatNum < 0 || static_cast<DWORD>(MatNum) >= MaterialCount ||
		smMaterial[MatNum].TextureCounter >= 8)
		return FALSE;
	int cnt = smMaterial[MatNum].TextureCounter;

	if(szOpacity)
		smMaterial[MatNum].smTexture[cnt] = smTexture.Add(szBitmap, szOpacity);
	else
		smMaterial[MatNum].smTexture[cnt] = smTexture.Add(szBitmap);

	if(!smMaterial[MatNum].smTexture[cnt])
		return FALSE;
	++smMaterial[MatNum].TextureCounter;
	return TRUE;
}

EffectMaterial *EffectMaterialGroup::FindNextMaterialFromTextureName()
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

EffectMaterial *EffectMaterialGroup::FindMaterialFromTextureName(char *szName)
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

int EffectMaterialGroup::SetMaterialAnimFrame(EffectMaterial *lpMaterial, int frame)
{
	int OldFrame = lpMaterial->AnimationFrame;
	lpMaterial->AnimationFrame = frame;

	return OldFrame;
}

int EffectMaterialGroup::ChangeMaterialToAnimation(EffectMaterial *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	static const int MaxAnimationTextures = 32;
	if(!lpMaterial || !szBitmap || NumTex < 1 || NumTex > MaxAnimationTextures)
		return FALSE;

	std::array<TextureReference *, MaxAnimationTextures> newTextures = {};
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

int EffectMaterialGroup::CreateAnimationMaterial(char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
{
	if(MaterialCount >= static_cast<DWORD>(MaxMaterial))
		return -1;

	int cnt = MaterialCount;
	EffectMaterial* lpMaterial = &smMaterial[cnt];
	ZeroMemory(lpMaterial, sizeof(EffectMaterial));

	lpMaterial->InUse = TRUE;
	lpMaterial->Shade = FALSE;
	lpMaterial->TwoSide = TRUE;

	if(!ChangeMaterialToAnimation(lpMaterial, szBitmap, NumTex, BlendType, AutoAnimMode))
	{
		ZeroMemory(lpMaterial, sizeof(EffectMaterial));
		return -1;
	}

	MaterialCount++;
	return cnt;
}

int EffectMaterialGroup::ReSwapMaterial(EffectMaterial *lpMaterial)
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

// The material's textures the renderer was not asked for yet.
static int PreloadMaterialTextures(const EffectMaterial &material)
{
	if(!material.InUse)
		return 0;
	const bool animated = material.TextureType == SMTEX_TYPE_ANIMATION;
	const DWORD count = animated ? material.AnimTexCounter : material.TextureCounter;
	int loaded = 0;
	for(DWORD textureIndex = 0; textureIndex < count; ++textureIndex)
	{
		const TextureReference *texture = animated ? material.smAnimTexture[textureIndex] : material.smTexture[textureIndex];
		if(!texture || !smTexture.TakeQueued(static_cast<int>(texture - smTexture.Texture)))
			continue;
		if(texturePreloadCallback(texture))
			++loaded;
	}
	return loaded;
}

int EffectMaterialGroup::ReadTextures()
{
	if(!g_IsReadTextures || !texturePreloadCallback)
		return 0;

	int loaded = 0;
	TextureLock lock(smTexture.cTextureSection);
	for(DWORD materialIndex = 0; materialIndex < MaterialCount; ++materialIndex)
		loaded += PreloadMaterialTextures(smMaterial[materialIndex]);

	const std::size_t residentBytes = textureResidentBytesCallback ? textureResidentBytesCallback() : 0;
	VramTotal = static_cast<DWORD>(std::min<std::size_t>(residentBytes, std::numeric_limits<DWORD>::max()));
	return loaded;
}

int EffectMaterialGroup::ReadMaterialTextures(int materialIndex)
{
	if(!g_IsReadTextures || !texturePreloadCallback || materialIndex < 0 ||
		static_cast<DWORD>(materialIndex) >= MaterialCount)
		return 0;

	int loaded;
	{
		TextureLock lock(smTexture.cTextureSection);
		loaded = PreloadMaterialTextures(smMaterial[materialIndex]);
	}
	const std::size_t residentBytes = textureResidentBytesCallback ? textureResidentBytesCallback() : 0;
	VramTotal = static_cast<DWORD>(std::min<std::size_t>(residentBytes, std::numeric_limits<DWORD>::max()));
	return loaded;
}

EffectMaterial *smMaterial = nullptr;
EffectMaterialGroup *smMaterialGroup = nullptr;
DWORD VramTotal = 0;

void smSetTextureRenderCallbacks(smTexturePreloadCallback preload,
	smTextureResidentBytesCallback residentBytes, smTextureReloadCallback reload)
{
	texturePreloadCallback = preload;
	textureResidentBytesCallback = residentBytes;
	textureReloadCallback = reload;
	// A new renderer holds none of the images.
	smTexture.QueueAll();
}

int InitMaterial()
{
	smMaterialGroup = new EffectMaterialGroup(MATRIAL_MAX);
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
	smMaterial = nullptr;

	return TRUE;
}

int CreateTextureMaterial(char* szBitmap, char *szOpacity, int TwoSide, int Shade, DWORD TexSwap, DWORD BlendType)
{
	return smMaterialGroup->CreateTextureMaterial(szBitmap, szOpacity, TwoSide, Shade, TexSwap, BlendType);
}

int AddTexture(int MatNum, char *szBitmap, char *szOpacity)
{
	return smMaterialGroup->AddTexture(MatNum, szBitmap, szOpacity);
}

EffectMaterial *FindNextMaterialFromTextureName()
{
	return smMaterialGroup->FindNextMaterialFromTextureName();
}

EffectMaterial *FindMaterialFromTextureName(char *szName)
{
	return smMaterialGroup->FindMaterialFromTextureName(szName);
}

int SetMaterialAnimFrame(EffectMaterial *lpMaterial, int frame)
{
	return smMaterialGroup->SetMaterialAnimFrame(lpMaterial, frame);
}

int ChangeMaterialToAnimation(EffectMaterial *lpMaterial, char **szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)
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

int ReadTextures()
{
	if(!g_IsReadTextures || !texturePreloadCallback)
		return 0;

	int loaded = 0;
	TextureLock lock(smTexture.cTextureSection);
	std::vector<int> pending;
	pending.swap(smTexture.pending_);
	for(const int index : pending)
	{
		TextureReference &texture = smTexture.Texture[index];
		if(!smTexture.TakeQueued(index) || texture.UseCounter <= 0 || !texture.Name[0])
			continue;
		if(texturePreloadCallback(&texture))
			++loaded;
	}

	const std::size_t residentBytes = textureResidentBytesCallback ? textureResidentBytesCallback() : 0;
	VramTotal = static_cast<DWORD>(std::min<std::size_t>(residentBytes, std::numeric_limits<DWORD>::max()));
	return loaded;
}

int RestoreTextures()
{
	if(textureReloadCallback)
		textureReloadCallback();
	smTexture.QueueAll();
	return ReadTextures();
}

int ReSwapMaterial(EffectMaterial *lpMaterial)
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
	smTexture.cTextureSection.lock();
}

void smLeaveTextureCriticalSection()
{
	smTexture.cTextureSection.unlock();
}


