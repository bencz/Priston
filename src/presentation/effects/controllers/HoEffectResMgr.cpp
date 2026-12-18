#include "core/text/BoundedText.h"
#include <cstdio>
#include "presentation/effects/controllers/HoEffectResMgr.h"
#include "assets/models/PatternCache.h"
#include "platform/FileSystem.h"
#include "core/diagnostics/Log.h"
#include <algorithm>
HoEffectResTexture::HoEffectResTexture()
{
}

HoEffectResTexture::~HoEffectResTexture()
{
}

bool HoEffectResTexture::LoadingRes(const std::string &fileName)
{
    char tempBuffer[128];
    Priston::Text::Copy(tempBuffer, fileName.c_str());

    m_iMatNum = CreateTextureMaterial(tempBuffer, 0, 0, 0, 0, SMMAT_BLEND_LAMP);
    smMaterialGroup->ReadTextures();

    return true;
}

int HoEffectResTexture::GetRes()
{
    return m_iMatNum;
}

HoEffectResManager::HoEffectResManager()
{
}

HoEffectResManager::~HoEffectResManager()
{
    ResTextureMapIT M_stIT	= m_ResTextureMap.begin();
	ResTextureMapIT	M_endIT	= m_ResTextureMap.end();

	for(;M_stIT != M_endIT;)
	{
		delete M_stIT->second;
		++M_stIT;
	}


	m_ResTextureMap.clear();
	m_ResMeshMap.clear();
}

HoEffectResManager* HoEffectResManager::GetInstance()
{
    static HoEffectResManager instance;
    return &instance;
}

std::shared_ptr<const HoEffectResMesh> HoEffectResManager::GetResMesh(
    const std::string &meshName, const std::string &boneName, HoEffectMeshMaterial materials, HoEffectMeshShading shading)
{
    const auto key = std::make_tuple(meshName, boneName, materials, shading);
    const auto found = m_ResMeshMap.find(key);
    if (found != m_ResMeshMap.end()) return found->second;
    std::shared_ptr<HoEffectResMesh> resource;
    try
    {
        resource = std::make_shared<HoEffectResMesh>();
        const auto model = Priston::Assets::LoadModel(
            Priston::Platform::NormalizeAssetPath(meshName.c_str()), resource->directory,
            boneName.empty() ? std::filesystem::path{} : std::filesystem::path(Priston::Platform::NormalizeAssetPath(boneName.c_str())));
        if (materials == HoEffectMeshMaterial::Authored && shading == HoEffectMeshShading::Authored)
            resource->model = model;
        else
        {
            auto data = model->Data();
            const double light = (DEFAULT_BRIGHT + 48) / 255.0;
            for (auto &mesh : data.meshes)
            {
                // Zero-normal brightness belongs to imported Priston effects.
                // Native PBR/unlit content keeps its authored vertex attributes.
                const bool priston = std::all_of(mesh.primitives.begin(), mesh.primitives.end(),
                    [&data](const smLib3d::Primitive &primitive) {
                        return primitive.material < data.materials.size() &&
                            data.materials[primitive.material].model == smLib3d::MaterialModel::Priston;
                    });
                if (!priston || shading == HoEffectMeshShading::Authored) continue;
                mesh.vertexLighting = smLib3d::VertexLighting::Color;
                    mesh.lightingVectors.clear();
                    mesh.normals.clear();
                mesh.tangents.clear();
                mesh.colors.assign(mesh.positions.size(), {light, light, light, 1});
            }
            for (std::size_t index = 0; index < data.materials.size(); ++index)
            {
                auto &material = data.materials[index];
                if (materials == HoEffectMeshMaterial::Lamp ||
                    (materials == HoEffectMeshMaterial::FirstLamp && index == 0))
                    material.blend = smLib3d::BlendMode::Lamp;
                else if (materials == HoEffectMeshMaterial::Shadow)
                {
                    material.blend = smLib3d::BlendMode::Shadow;
                    material.emissive = {1, 1, 1};
                }
            }
            resource->model = std::make_shared<const smLib3d::Model>(std::move(data));
        }
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Effect model load failed: %s: %s", meshName.c_str(), error.what());
        resource.reset();
    }
    m_ResMeshMap.emplace(key, resource);
    return resource;
}

int HoEffectResManager::GetResTexture(const std::string &fileName)
{
    if(m_ResTextureMap.find(fileName) == m_ResTextureMap.end())
    {
        HoEffectResTexture *resTexture = new HoEffectResTexture;
        resTexture->LoadingRes(fileName);
        m_ResTextureMap[fileName] = resTexture;
        return resTexture->GetRes();
    }
    else
        return m_ResTextureMap[fileName]->GetRes();
    return -1;
}

void HoEffectResManager::Clear()
{
    ResTextureMapIT M_stIT	= m_ResTextureMap.begin();
	ResTextureMapIT	M_endIT	= m_ResTextureMap.end();

	for(;M_stIT != M_endIT;)
	{
		delete M_stIT->second;
		++M_stIT;
	}


	m_ResTextureMap.clear();
	m_ResMeshMap.clear();
}





 