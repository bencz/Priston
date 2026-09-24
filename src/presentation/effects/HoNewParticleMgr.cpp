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

HoNewParticleScriptRes *HoNewParticleResMgr::FindScript(char *find)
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

    return &ScriptRes[NumScriptRes-1];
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

void HoNewParticleMgr::Main(float elapsedTime, float timeDelta)
{
    std::vector<HoNewParticleEmitter>::iterator i;
    for (i = Emitters.begin(); i != Emitters.end();++i)
    {
        if((*i).IsRunning())
        {
            (*i).Main(elapsedTime, timeDelta);
        }
    }
}

void HoNewParticleMgr::Draw(int x, int y, int z, int ax, int ay, int az)
{
    std::vector<HoNewParticleEmitter>::iterator i;

	
    
	for (i = Emitters.begin(); i != Emitters.end();++i)
    {
        if((*i).IsRunning())
        {
            (*i).Draw(x, y, z, ax, ay, az);
        }
    }
}

int HoNewParticleMgr::Start(char *fileName, POINT3D pos, float startDelay)
{
	
    HoNewParticleScriptRes *scriptRes = g_NewParticleResMgr.FindScript(fileName);
    if(scriptRes != NULL)
    {
        return Start(scriptRes, pos, startDelay);
    }

    return -1;
}

int HoNewParticleMgr::Start(HoNewParticleScriptRes *tokenRes, POINT3D pos, float startDelay)
{
	Priston::Render::Float3 particlePos;
	particlePos.x = (float)pos.x;
	particlePos.y = (float)pos.y;
	particlePos.z = (float)pos.z;
	
	if(Emitters.size() >= MAX_EMITTER)
    {
		int count = 0;
		vector<HoNewParticleEmitter>::iterator i;
		for (i = Emitters.begin(); i != Emitters.end(); ++i)
		{
			if(!(*i).IsRunning())
			{
				if(!(*i).AddScript(tokenRes))
					return -1;
				#ifdef _HO_WIN_32_
					(*i).SetPos(particlePos);
				#endif
					(*i).Start(startDelay);

				return count;
			}
			count++;
		}
	}
	
	HoNewParticleEmitter emitter;
	if(!emitter.AddScript(tokenRes))
		return -1;
	#ifdef _HO_WIN_32_
		emitter.SetPos(particlePos);
	#endif
		emitter.Start(startDelay);

	if(NumEmitters < MAX_EMITTER)
	{
		Emitters.push_back(emitter);
		NumEmitters++;
		return (NumEmitters-1);
	}
	return (-1);
}

void HoNewParticleMgr::SetPos(int partID, Priston::Render::Float3 pos)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;

	if(Emitters[partID].IsRunning())
		Emitters[partID].SetPos(pos);
}

void HoNewParticleMgr::SetAngle(int partID, POINT3D angle)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;

	if(Emitters[partID].IsRunning())
	{
		Priston::Render::Float3 tempAngle;
		tempAngle.x = (float)angle.x;
		tempAngle.y = (float)angle.y;
		tempAngle.z = (float)angle.z;

		Emitters[partID].SetAngle(tempAngle);
	}
}

bool HoNewParticleMgr::GetRunning(int partID)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return false;
	if(Emitters[partID].IsRunning())
		return true;

	return false;
}


void HoNewParticleMgr::SetAttachPos(int partID, Priston::Render::Float3 pos)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;

	if(Emitters[partID].IsRunning())
		Emitters[partID].SetAttachPos(pos);
}

void HoNewParticleMgr::SetStop(int partID)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;
	if(Emitters[partID].IsRunning())
		Emitters[partID].FadeStop();
}

void HoNewParticleMgr::SetFastStop(int partID)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;
	if(Emitters[partID].IsRunning())
		Emitters[partID].FastStop();
}

void HoNewParticleMgr::SetRendering(int partID, BOOL flag)
{
	if(partID < 0 || partID >= MAX_EMITTER)
		return;
	if(Emitters[partID].IsRunning())
	{
		Emitters[partID].SetRendering(flag);
	}
}

void HoNewParticleMgr::Init()
{
	NumEmitters = 0;
	Emitters.clear();
	Emitters.reserve(MAX_EMITTER+1);
	Running = false;
}

void HoNewParticleMgr::Clear()
{
	vector<HoNewParticleEmitter>::iterator i;
	for (i = Emitters.begin(); i != Emitters.end(); ++i)
	{
		(*i).init();
	}
}

void HoNewParticleMgr::Destroy()
{

	vector<HoNewParticleEmitter>::iterator i;
	for (i = Emitters.begin(); i != Emitters.end(); ++i)
	{
		(*i).init();
	}
}




