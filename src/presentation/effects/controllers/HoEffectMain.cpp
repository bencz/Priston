#include "presentation/effects/controllers/HoEffectMain.h"
#include "platform/FileSystem.h"

#include <filesystem>

HoEffectMain	MainWindow;

std::string HoEffectMain::ResolveResourcePath(const char *name) const
{
    if(!name)
        return {};
    const std::string normalized = Priston::Platform::NormalizeAssetPath(name);
    const std::filesystem::path requested(normalized);
    if(requested.is_absolute() || requested.begin() == requested.end() ||
       *requested.begin() == "Effect" || m_ScriptDirectory.empty())
        return normalized;

    const std::filesystem::path relative =
        (std::filesystem::path(m_ScriptDirectory) / requested).lexically_normal();
    return Priston::Platform::NormalizeAssetPath(relative.string().c_str());
}
HoEffectMain::HoEffectMain()
{
	m_EffectGroup = NULL;
	m_ModelController = NULL;
	m_WorkTypeName = CLASS_EFFECT_NONE;
	m_SpecificWorkTypeName = CLASS_EFFECT_NONE;
}

HoEffectMain::~HoEffectMain()
{

}

void HoEffectMain::Update(int x, int y, int z, int ax, int ay, int az)
{
	if(m_EffectGroup)
        m_EffectGroup->UpdateView( x, y, z, ax, ay, az);
}

void HoEffectMain::Main(float elapsedTime)
{
	if(m_EffectGroup)
		m_EffectGroup->Main(elapsedTime);
}

bool HoEffectMain::RunScript(const char *file)
{
    const std::string key = Priston::Platform::NormalizeAssetPath(file);
    const auto found = m_Scripts.find(key);
    if (found != m_Scripts.end())
    {
        for (const auto &call : found->second)
            call(*this);
        return true;
    }
    std::vector<ScriptCall> calls;
    struct Recording
    {
        std::vector<ScriptCall> *&target;
        ~Recording() { target = nullptr; }
    } recording{m_Recording};
    m_Recording = &calls;
    const bool ran = m_PiScript.RunScriptFile(file);
    ++m_ScriptRuns;
    if (ran)
        m_Scripts.emplace(key, std::move(calls));
    return ran;
}

HoEffectGroup *HoEffectMain::LoadScript(const char *str)
{
	m_ScriptDirectory = std::filesystem::path(Priston::Platform::NormalizeAssetPath(str)).parent_path().string();
	if(m_EffectGroup)
		m_EffectGroup = NULL;
	
	if(RunScript(str))
	{
		m_EffectGroup->CreateFadeList();
		m_EffectGroup->Main(0.f);
		return m_EffectGroup;
	}
	return NULL;
}

HoEffectBillboardAxialController *HoEffectMain::LoadScriptAxial(const char *str)
{
	m_ScriptDirectory = std::filesystem::path(Priston::Platform::NormalizeAssetPath(str)).parent_path().string();
	m_SpecificWorkTypeName = CLASS_EFFECT_BILLBOARD_AXIAL;
	if(RunScript(str))
	{
		m_ModelController->CreateFadeList();
		m_ModelController->Main(0.f);
		return (HoEffectBillboardAxialController *)m_ModelController;
	}

	return NULL;
}

//Script ฐüทร
void HoEffectMain::LuaBegin(const char *typeName, const char *parentMeshName)
{
    if (m_Recording)
        m_Recording->emplace_back([typeNameText = ScriptText(typeName),
            parentMeshNameText = ScriptText(parentMeshName)](HoEffectMain &main) {
            main.LuaBegin(typeNameText.Get(), parentMeshNameText.Get());
        });
    if(_stricmp(typeName, "Parent") == 0)
    {
        m_WorkTypeName = CLASS_EFFECT_PARENT;
        m_EffectGroup = new HoEffectGroup();
    }
    else if(_stricmp(typeName, "Mesh") == 0)
    {
        m_WorkTypeName = CLASS_EFFECT_MESH;
        m_ModelController = NULL;
        m_ModelController = m_EffectGroup->CreateFactory(CLASS_EFFECT_MESH);
    }
    else if(_stricmp(typeName, "CreateMesh") == 0)
    {
        m_WorkTypeName    = CLASS_EFFECT_TEXTURE;
        m_ModelController = NULL;
        m_ModelController = m_EffectGroup->CreateFactory(CLASS_EFFECT_TEXTURE);
        static_cast<HoEffectTextureController *>(m_ModelController)->Init(CLASS_EFFECT_CREATE_MESH);
        static_cast<HoEffectTextureController *>(m_ModelController)->SetLive(true);
    }
    else if(_stricmp(typeName, "Billboard") == 0)
    {
        m_ModelController = NULL;
        m_WorkTypeName    = CLASS_EFFECT_TEXTURE;
        m_ModelController = m_EffectGroup->CreateFactory(CLASS_EFFECT_TEXTURE);
        static_cast<HoEffectTextureController *>(m_ModelController)->Init(CLASS_EFFECT_BILLBOARD);
        static_cast<HoEffectTextureController *>(m_ModelController)->SetLive(true);
    }
    else if(_stricmp(typeName, "BillboardAxial") == 0)
    {
        m_ModelController = NULL;
        m_WorkTypeName    = CLASS_EFFECT_BILLBOARD_AXIAL;
        m_ModelController = m_EffectGroup->CreateFactory(CLASS_EFFECT_BILLBOARD_AXIAL);
    }
    else if(_stricmp(typeName, "ParticleSystem") == 0)
    {
        m_ModelController = NULL;
        m_WorkTypeName    = CLASS_EFFECT_PARTICLE_SYSTEM;
        m_ModelController = m_EffectGroup->CreateFactory(CLASS_EFFECT_PARTICLE_SYSTEM);
    }
}

void HoEffectMain::LuaEnd()
{
    if (m_Recording)
        m_Recording->emplace_back([](HoEffectMain &main) { main.LuaEnd(); });
    m_WorkTypeName = CLASS_EFFECT_NONE;

	if(m_SpecificWorkTypeName == CLASS_EFFECT_NONE)
	{
		if(m_ModelController != NULL)
			m_EffectGroup->AddModelController(m_ModelController);
		m_ModelController = NULL;
	}
}

void HoEffectMain::LuaInitPos(float x, float y, float z)
{
    if (m_Recording)
        m_Recording->emplace_back([x, y, z](HoEffectMain &main) { main.LuaInitPos(x, y, z); });
	if(m_WorkTypeName == CLASS_EFFECT_PARENT)
	{
        point3 pos;
		pos.x = x;
		pos.y = y;
		pos.z = z;
		m_EffectGroup->SetCalcTranslate(&pos, NULL);
	}
    else
        m_ModelController->SetTranslate(point3(x, y, z));
}

void HoEffectMain::LuaInitColor(float r, float g, float b, float a)
{
    if (m_Recording)
        m_Recording->emplace_back([r, g, b, a](HoEffectMain &main) { main.LuaInitColor(r, g, b, a); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH )
        static_cast<HoEffectMeshController *>(m_ModelController)->InitColor(r, g, b, a);
    else if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitColor(r, g, b, a);
    else if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitColor(r, g, b, a);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitColor(r, g, b, a);

}

void HoEffectMain::LuaInitMeshName(const char *meshName, const char *boneName)
{
    if (m_Recording)
        m_Recording->emplace_back([meshNameText = ScriptText(meshName),
            boneNameText = ScriptText(boneName)](HoEffectMain &main) {
            main.LuaInitMeshName(meshNameText.Get(), boneNameText.Get());
        });
    if(m_WorkTypeName == CLASS_EFFECT_MESH)
    {
        if(boneName == NULL)
            static_cast<HoEffectMeshController *>(m_ModelController)->Init(ResolveResourcePath(meshName));
        else
            static_cast<HoEffectMeshController *>(m_ModelController)->Init(ResolveResourcePath(meshName), ResolveResourcePath(boneName));
    }
}

void HoEffectMain::LuaInitTextureName(const char *textureName)
{
    if (m_Recording)
        m_Recording->emplace_back([textureNameText = ScriptText(textureName)](HoEffectMain &main) {
            main.LuaInitTextureName(textureNameText.Get());
        });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->Init(ResolveResourcePath(textureName));
    else if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->Init(ResolveResourcePath(textureName));
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->Init(ResolveResourcePath(textureName));
}

void HoEffectMain::LuaInitMaxFrame(float frame)
{
    if (m_Recording)
        m_Recording->emplace_back([frame](HoEffectMain &main) { main.LuaInitMaxFrame(frame); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH)
    {
        static_cast<HoEffectMeshController *>(m_ModelController)->InitMaxFrame(frame);
    }
}

void HoEffectMain::LuaInitSize(float x, float y)
{
    if (m_Recording)
        m_Recording->emplace_back([x, y](HoEffectMain &main) { main.LuaInitSize(x, y); });
    if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitSize(x, y);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitSize(x, y);
    else if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitSize(x, y);
}

void HoEffectMain::LuaInitSize(float x1, float x2, float y1, float y2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2, y1, y2](HoEffectMain &main) { main.LuaInitSize(x1, x2, y1, y2); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitSize(x1, x2, y1, y2);
}


void HoEffectMain::LuaInitLoop(int loop)
{
    if (m_Recording)
        m_Recording->emplace_back([loop](HoEffectMain &main) { main.LuaInitLoop(loop); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH)
        static_cast<HoEffectMeshController *>(m_ModelController)->InitLoop(loop);
    else if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitLoop(loop);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitLoop(loop);
    else if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitLoop(loop);
}

void HoEffectMain::LuaInitEndTime(float time)
{
    if (m_Recording)
        m_Recording->emplace_back([time](HoEffectMain &main) { main.LuaInitEndTime(time); });
    if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitEndTime(time);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitEndTime(time);
    else if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitEndTime(time, time);
}

void HoEffectMain::LuaInitEndTime(float x1, float x2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2](HoEffectMain &main) { main.LuaInitEndTime(x1, x2); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitEndTime(x1, x2);
}

void HoEffectMain::LuaInitAniTextureName(const char *textureName, int textureCount, float aniDelayTime)
{
    if (m_Recording)
        m_Recording->emplace_back([textureNameText = ScriptText(textureName), textureCount,
            aniDelayTime](HoEffectMain &main) {
            main.LuaInitAniTextureName(textureNameText.Get(), textureCount, aniDelayTime);
        });
    if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->Init(ResolveResourcePath(textureName), textureCount, aniDelayTime);
    else if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->Init(ResolveResourcePath(textureName), textureCount, aniDelayTime);
}

void HoEffectMain::LuaInitStartDelayTime(float delayTime)
{
    if (m_Recording)
        m_Recording->emplace_back([delayTime](HoEffectMain &main) { main.LuaInitStartDelayTime(delayTime); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH)
        static_cast<HoEffectMeshController *>(m_ModelController)->InitStartDelayTime(delayTime);
    else if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitStartDelayTime(delayTime);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitStartDelayTime(delayTime);
}

void HoEffectMain::LuaEventColor(float time, float r, float g, float b, float a)
{
    if (m_Recording)
        m_Recording->emplace_back([time, r, g, b, a](HoEffectMain &main) { main.LuaEventColor(time, r, g, b, a); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH ||
       m_WorkTypeName == CLASS_EFFECT_TEXTURE ||
       m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL ||
       m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        HoEffectEventColor *eventColor = new HoEffectEventColor;
        eventColor->SetStartTime(HoEffectMinMax<float>(time, time));
        HoEffectMinMax<color4> color;
        color.Max.r = r;
        color.Min.r = r;
        color.Max.g = g;
        color.Min.g = g;
        color.Max.b = b;
        color.Min.b = b;
        color.Max.a = a;
        color.Min.a = a;
        eventColor->Set(color);

        m_ModelController->AddEvent(eventColor);
    }
}

void HoEffectMain::LuaEventSize(float time, float x, float y, float z)
{
    if (m_Recording)
        m_Recording->emplace_back([time, x, y, z](HoEffectMain &main) { main.LuaEventSize(time, x, y, z); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH ||
       m_WorkTypeName == CLASS_EFFECT_TEXTURE ||
       m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
    {
        HoEffectEventSize *eventSize = new HoEffectEventSize;
        eventSize->SetStartTime(HoEffectMinMax<float>(time, time));
        HoEffectMinMax<point3> size;

        size.Max.x = x;
        size.Min.x = x;
        size.Max.y = y;
        size.Min.y = y;
        size.Max.z = z;
        size.Min.z = z;

        eventSize->Set(size);
        m_ModelController->AddEvent(eventSize);
    }
}

void HoEffectMain::LuaEventFadeColor(float time, float r, float g, float b, float a)
{
    if (m_Recording)
        m_Recording->emplace_back([time, r, g, b, a](HoEffectMain &main) { main.LuaEventFadeColor(time, r, g, b, a); });
    if(m_WorkTypeName == CLASS_EFFECT_MESH ||
       m_WorkTypeName == CLASS_EFFECT_TEXTURE ||
       m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL||
       m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        HoEffectEventColor *eventColor = new HoEffectEventColor;
        eventColor->SetStartTime(HoEffectMinMax<float>(time, time));
        eventColor->SetFade(true);
        HoEffectMinMax<color4> color;
        color.Max.r = r;
        color.Min.r = r;
        color.Max.g = g;
        color.Min.g = g;
        color.Max.b = b;
        color.Min.b = b;
        color.Max.a = a;
        color.Min.a = a;
        eventColor->Set(color);

        m_ModelController->AddEvent(eventColor);
    }
}


void HoEffectMain::LuaEventFadeSize(float time, float x, float y, float z)
{
    if (m_Recording)
        m_Recording->emplace_back([time, x, y, z](HoEffectMain &main) { main.LuaEventFadeSize(time, x, y, z); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM ||
       m_WorkTypeName == CLASS_EFFECT_TEXTURE ||
       m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
    {
        HoEffectEventSize *eventSize = new HoEffectEventSize;
        eventSize->SetStartTime(HoEffectMinMax<float>(time, time));
        eventSize->SetFade(true);
        HoEffectMinMax<point3> size;

        size.Max.x = x;
        size.Min.x = x;
        size.Max.y = y;
        size.Min.y = y;
        size.Max.z = z;
        size.Min.z = z;

        eventSize->Set(size);
        m_ModelController->AddEvent(eventSize);
    }
}

void HoEffectMain::LuaInitSpawnBoundingBox(float x1, float x2, float y1, float y2, float z1, float z2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2, y1, y2, z1, z2](HoEffectMain &main) {
            main.LuaInitSpawnBoundingBox(x1, x2, y1, y2, z1, z2);
        });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitSpawnBoundingBox(x1, x2, y1, y2, z1, z2);
    }
}

void HoEffectMain::LuaInitSpawnBoundingSphere(float x1, float x2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2](HoEffectMain &main) { main.LuaInitSpawnBoundingSphere(x1, x2); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitSpawnBoundingSphere(x1, x2);
    }
}

void HoEffectMain::LuaInitSpawnBoundingDoughnut(float x1, float x2, float y1, float y2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2, y1, y2](HoEffectMain &main) {
            main.LuaInitSpawnBoundingDoughnut(x1, x2, y1, y2);
        });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitSpawnBoundingDoughnut(x1, x2, y1, y2);
    }
}

void HoEffectMain::LuaInitBlendType(const char *type)
{
    if (m_Recording)
        m_Recording->emplace_back([typeText = ScriptText(type)](HoEffectMain &main) {
            main.LuaInitBlendType(typeText.Get());
        });
    int blendType;

    if( _stricmp(type, "Lamp") == 0)
        blendType = SMMAT_BLEND_LAMP;
    else if( _stricmp(type, "Shadow") == 0)
        blendType = SMMAT_BLEND_SHADOW;
    else if( _stricmp(type, "Color") == 0)
        blendType = SMMAT_BLEND_COLOR;
    else if( _stricmp(type, "AddColor") == 0)
        blendType = SMMAT_BLEND_ADDCOLOR;
    else if( _stricmp(type, "Alpha") == 0)
        blendType = SMMAT_BLEND_ALPHA;
    else if( _stricmp(type, "InvShadow") == 0)
        blendType = SMMAT_BLEND_INVSHADOW;

    if(m_WorkTypeName == CLASS_EFFECT_TEXTURE)
        static_cast<HoEffectTextureController *>(m_ModelController)->InitBlendType(blendType);
    else if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitBlendType(blendType);
    else if(m_WorkTypeName == CLASS_EFFECT_MESH)
        static_cast<HoEffectMeshController *>(m_ModelController)->InitBlendType(blendType);
    else if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
        static_cast<HoEffectParticleController *>(m_ModelController)->InitBlendType(blendType);
}

void HoEffectMain::LuaInitVelocityType(const char *typeName)
{
    if (m_Recording)
        m_Recording->emplace_back([typeNameText = ScriptText(typeName)](HoEffectMain &main) {
            main.LuaInitVelocityType(typeNameText.Get());
        });
    if(_stricmp(typeName, "Random") == 0)
    {
        if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
            static_cast<HoEffectParticleController *>(m_ModelController)->InitVelocityType(SPAWN_VELOCITY_RANDOM);
    }
    else if( _stricmp(typeName, "CurPos") == 0 )
    {
        if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
            static_cast<HoEffectParticleController *>(m_ModelController)->InitVelocityType(SPAWN_VELOCITY_CURPOS);
    }
}

void HoEffectMain::LuaInitParticleType(const char *typeName)
{
    if (m_Recording)
        m_Recording->emplace_back([typeNameText = ScriptText(typeName)](HoEffectMain &main) {
            main.LuaInitParticleType(typeNameText.Get());
        });
    if(_stricmp(typeName, "BillboardDefault") == 0)
    {
        if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
            static_cast<HoEffectParticleController *>(m_ModelController)->InitParticleType(PARTICLE_BILLBOARD_DEFAULT);
    }
    else if(_stricmp(typeName, "BillboardAxial") == 0)
    {
        if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
            static_cast<HoEffectParticleController *>(m_ModelController)->InitParticleType(PARTICLE_BILLBOARD_AXIAL);
    }
}

void HoEffectMain::LuaInitParticleNum(float particleNum)
{
    if (m_Recording)
        m_Recording->emplace_back([particleNum](HoEffectMain &main) { main.LuaInitParticleNum(particleNum); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitParticleNum(particleNum);
    }
}

void HoEffectMain::LuaInitVelocity(float x1, float x2, float y1, float y2, float z1, float z2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, x2, y1, y2, z1, z2](HoEffectMain &main) {
            main.LuaInitVelocity(x1, x2, y1, y2, z1, z2);
        });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitVelocity(x1, x2, y1, y2, z1, z2);
    }
}

void HoEffectMain::LuaInitEmitRate(float emitRate)
{
    if (m_Recording)
        m_Recording->emplace_back([emitRate](HoEffectMain &main) { main.LuaInitEmitRate(emitRate); });
    if(m_WorkTypeName == CLASS_EFFECT_PARTICLE_SYSTEM)
    {
        static_cast<HoEffectParticleController *>(m_ModelController)->
            InitEmitRate(emitRate);
    }
}

void HoEffectMain::LuaInitAxialPos(float x1, float y1, float z1, float x2, float y2, float z2)
{
    if (m_Recording)
        m_Recording->emplace_back([x1, y1, z1, x2, y2, z2](HoEffectMain &main) {
            main.LuaInitAxialPos(x1, y1, z1, x2, y2, z2);
        });
    if(m_WorkTypeName == CLASS_EFFECT_BILLBOARD_AXIAL)
    {
        static_cast<HoEffectBillboardAxialController *>(m_ModelController)->InitPos(x1, y1, z1, x2, y2, z2);
    }
}

