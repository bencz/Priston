//#include "smLib3d\\smd3d.h"
#include "app/HoLinkHeader.h"

//#include "..\\particle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
/*
#include "presentation/effects/HoMinMax.h"
#include "presentation/effects/HoNewParticle.h"
#include "presentation/effects/HoNewParticleMgr.h"
*/

HoNewParticleResMgr  g_NewParticleResMgr;
HoNewParticleMgr     g_NewParticleMgr;

void HoNewParticleResMgr::init()
{
    MatRes.clear();
    ScriptRes.clear();

    MatRes.reserve(192);
	ScriptRes.reserve(MAX_TOKEN_VECTORS);

    NumScriptRes = 0;
    
}

/*
void HoNewParticleResMgr::clear()
{
	for(int index = 0; index < ScriptRes[index].size(); index++)
	{
		ScriptRes[index].
	}
}
*/

HoNewParticleScriptRes *HoNewParticleResMgr::FindScript(const char *find)
{
	
	if(ScriptRes.size() == 0)
		return NULL;

    for(int index = 0; index < NumScriptRes; index++)
    {
        //if(ScriptRes[index].name.compare(find) == 0)
		char fileName[256];
		memset(fileName, 0, sizeof(fileName));
		strcpy(fileName, ScriptRes[index].name.c_str());
		
		if( stricmp(fileName, find) == 0)
            return &ScriptRes[index];
    }
	

    return NULL;
}

bool HoNewParticleResMgr::LoadScript(char *scr)
{
	if(scr == NULL)
		return false;
	
	
	std::string particleScript;
	char readBuffer[4096];
	FILE *fp;
	fp = fopen(scr, "rt");
	if(fp == NULL)
		return false;
	// Only bytes returned after text-mode CRLF translation belong to the script.
	// The string supplies the terminator and does not truncate larger emitters.
	while (const size_t bytesRead = fread(readBuffer, 1, sizeof(readBuffer), fp))
		particleScript.append(readBuffer, bytesRead);
	const bool readFailed = ferror(fp) != 0;
	fclose(fp);
	if (readFailed)
		return false;
	
	char directoryBuffer[1024];
	char fileBuffer[256];
	memset(directoryBuffer, 0, sizeof(directoryBuffer));
	memset(fileBuffer, 0, sizeof(fileBuffer));

	strcpy(directoryBuffer, scr);
	
	for(int index = (strlen(directoryBuffer)-1); index > 0; index--)
	{
		if(directoryBuffer[index] == '.')
		{
			directoryBuffer[index] = '\0';
			break;
		}
	}

    for(int index = (strlen(directoryBuffer)-1); index > 0; index--)
	{
		if(directoryBuffer[index] == '\\')
		{
			strcpy(fileBuffer, &directoryBuffer[index+1]);
			break;
		}
	}

	if (FindScript(fileBuffer))
		return true;
	return AddScript(particleScript.data(), fileBuffer) != nullptr;
}

HoNewParticleScriptRes *HoNewParticleResMgr::AddScript(char *scr, char *indexName)
{
    if(MAX_TOKEN_VECTORS <= NumScriptRes)
        return NULL;

	if(FindScript(indexName)!= NULL)
		return NULL;

    HoNewParticleScriptRes particleScriptRes;
    //particleScriptRes.script.reserve(strlen(scr));
    particleScriptRes.name.reserve(strlen(indexName));

    //particleScriptRes.script = scr;
    particleScriptRes.name = indexName;
    particleScriptRes.emitterTokenizer.Tokenize(scr);

    ScriptRes.push_back(particleScriptRes);
    NumScriptRes++;
    HoNewParticleScriptRes &added = ScriptRes[NumScriptRes-1];
    // The compiler rewrites the tokens it reads; classify a copy so the cache keeps the file's tokens.
    HoNewParticleScriptRes compiled = added;
    HoNewParticleEmitter probe;
    added.Endless = probe.AddScript(&compiled) && probe.Endless();
    return &added;
}

int HoNewParticleResMgr::SearchingAddTexture(const char *directory)
{
    if (!directory || !*directory)
        return FALSE;

    WIN32_FIND_DATA entry{};
    HANDLE search = FindFirstFile(directory, &entry);
    if (search == INVALID_HANDLE_VALUE)
        return FALSE;

    bool loaded = true;
    do
    {
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        const char *extension = strrchr(entry.cFileName, '.');
        // Ignore Thumbs.db and other files that are not particle textures.
        if (!extension || (stricmp(extension, ".bmp") != 0 && stricmp(extension, ".tga") != 0))
            continue;
        if (AddTexture(entry.cFileName) < 0)
            loaded = false;
    } while (FindNextFile(search, &entry));
    FindClose(search);
    return loaded ? TRUE : FALSE;
}

int HoNewParticleResMgr::AddTexture(const char *mat)
{
    if (!mat || !*mat || !smMaterialGroup)
        return -1;

    std::string name(mat);
    MakeUpperCase(name);
    for (const auto &resource : MatRes)
    {
        if (resource.matName == name)
            return resource.matNum;
    }

    std::string path = "effect\\particle\\" + name;
    if (path.size() >= sizeof(Priston::Render::TextureReference::Name))
        return -1;

    const int material = CreateTextureMaterial(path.data(), nullptr, 0, 0, 0, SMMAT_BLEND_LAMP);
    if (material < 0)
        return -1;

    // Only successful allocations enter the cache. Material zero is valid;
    // returning it on exhaustion would bind an unrelated texture to effects.
    MatRes.push_back({material, std::move(name)});
    smMaterialGroup->ReadTextures();
    return material;
}

namespace
{
constexpr int SlotBits = 9;
constexpr int SlotMask = (1 << SlotBits) - 1;
constexpr int GenerationMask = (1 << (31 - SlotBits)) - 1;
static_assert(HoNewParticleMgr::Capacity <= SlotMask + 1, "particle ids cannot name every slot");
// The ePT objects that own the endless hand and weapon scripts end them within five seconds.
constexpr float OneShotEndlessSeconds = 5.f;
}

void HoNewParticleMgr::Main(float elapsedTime, float timeDelta)
{
    for (Slot &slot : Slots)
        if (slot.Emitter->IsRunning()) slot.Emitter->Main(elapsedTime, timeDelta);
}

void HoNewParticleMgr::Draw(int x, int y, int z, int ax, int ay, int az)
{
    for (Slot &slot : Slots)
        if (slot.Emitter->IsRunning()) slot.Emitter->Draw(x, y, z, ax, ay, az);
}

int HoNewParticleMgr::Start(const char *fileName, POINT3D pos, float startDelay)
{
    return Start(g_NewParticleResMgr.FindScript(fileName), pos, startDelay);
}

int HoNewParticleMgr::Start(HoNewParticleScriptRes *scriptRes, POINT3D pos, float startDelay)
{
    if (!scriptRes)
        return -1;
    size_t index = 0;
    while (index < Slots.size() && Slots[index].Emitter->IsRunning())
        ++index;
    if (index == Slots.size())
    {
        if (Slots.size() >= Capacity)
            return -1;
        Slots.push_back({std::make_unique<HoNewParticleEmitter>(), 0});
    }
    Slot &slot = Slots[index];
    if (!slot.Emitter->AddScript(scriptRes))
        return -1;
    slot.Generation = slot.Generation % GenerationMask + 1;
#ifdef _HO_WIN_32_
    slot.Emitter->SetPos(Priston::Render::Float3{(float)pos.x, (float)pos.y, (float)pos.z});
#endif
    slot.Emitter->Start(startDelay);
    return int(index) | slot.Generation << SlotBits;
}

void HoNewParticleMgr::StartOneShot(const char *fileName, POINT3D pos, float startDelay)
{
    StartOneShot(g_NewParticleResMgr.FindScript(fileName), pos, startDelay);
}

void HoNewParticleMgr::StartOneShot(HoNewParticleScriptRes *scriptRes, POINT3D pos, float startDelay)
{
    const int id = Start(scriptRes, pos, startDelay);
    if (scriptRes && scriptRes->Endless)
        if (HoNewParticleEmitter *emitter = RunningEmitter(id))
            emitter->StopAfter(OneShotEndlessSeconds);
}

HoNewParticleEmitter *HoNewParticleMgr::RunningEmitter(int partID)
{
    if (partID < 0)
        return nullptr;
    const size_t index = size_t(partID & SlotMask);
    if (index >= Slots.size() || Slots[index].Generation != (partID >> SlotBits))
        return nullptr;
    HoNewParticleEmitter *emitter = Slots[index].Emitter.get();
    return emitter->IsRunning() ? emitter : nullptr;
}

void HoNewParticleMgr::SetPos(int partID, Priston::Render::Float3 pos)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->SetPos(pos);
}

void HoNewParticleMgr::SetAngle(int partID, POINT3D angle)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->SetAngle(Priston::Render::Float3{(float)angle.x, (float)angle.y, (float)angle.z});
}

bool HoNewParticleMgr::GetRunning(int partID)
{
    return RunningEmitter(partID) != nullptr;
}

void HoNewParticleMgr::SetAttachPos(int partID, Priston::Render::Float3 pos)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->SetAttachPos(pos);
}

void HoNewParticleMgr::SetStop(int partID)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->FadeStop();
}

void HoNewParticleMgr::SetFastStop(int partID)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->FastStop();
}

void HoNewParticleMgr::SetRendering(int partID, BOOL flag)
{
    if (HoNewParticleEmitter *emitter = RunningEmitter(partID))
        emitter->SetRendering(flag);
}

int HoNewParticleMgr::RunningCount() const
{
    int count = 0;
    for (const Slot &slot : Slots)
        count += slot.Emitter->IsRunning() ? 1 : 0;
    return count;
}

void HoNewParticleMgr::Init()
{
    for (Slot &slot : Slots)
        slot.Emitter->init();
    Running = false;
}
