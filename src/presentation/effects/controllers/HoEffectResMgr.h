//----------------------------------------------------------------------------------
//  FIleName : HoEffectResMgr.h
//
//	Class Name:	HoEffectResInterface,
//
//  Desc: EffectRes
//
//----------------------------------------------------------------------------------
#ifndef _HO_EFFECT_RES_H_
#define _HO_EFFECT_RES_H_

#include "presentation/effects/controllers/HoNewEffectHeader.h"
#ifndef _HO_NEW_WIN32_
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#endif

#ifdef  _HO_NEW_WIN32_
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#endif

//#include ".\\smlib3d\\smd3d.h"

#include <string>
#include <map>
#include <tuple>
#include <memory>
#include <filesystem>
#include <smLib3d/Library.h>

class HoEffectResTexture
{
private:
    int     m_iMatNum;
public:
    HoEffectResTexture();
    ~HoEffectResTexture();

    bool    LoadingRes(const std::string &fileName);
    int     GetRes();
};


struct HoEffectResMesh
{
    std::shared_ptr<const smLib3d::Model> model;
    std::filesystem::path directory;
};


enum class HoEffectMeshMaterial { Lamp, Authored, FirstLamp, Shadow };
enum class HoEffectMeshShading { Authored, ZeroNormals };

class HoEffectResManager
{
public:
    HoEffectResManager();
    ~HoEffectResManager();
protected:
    typedef std::map<std::string, HoEffectResTexture *> ResTextureMap;
    typedef std::map<std::string, HoEffectResTexture *>::iterator ResTextureMapIT;

    using ResMeshMap = std::map<std::tuple<std::string, std::string, HoEffectMeshMaterial, HoEffectMeshShading>, std::shared_ptr<const HoEffectResMesh>>;

private:
    ResMeshMap          m_ResMeshMap;
    ResTextureMap       m_ResTextureMap;

public:
    static HoEffectResManager*              GetInstance();

    std::shared_ptr<const HoEffectResMesh> GetResMesh(const std::string &meshName, const std::string &boneName,
        HoEffectMeshMaterial materials = HoEffectMeshMaterial::Lamp,
        HoEffectMeshShading shading = HoEffectMeshShading::ZeroNormals);

	int      GetResTexture(const std::string &textureName);
	

    void    Clear();
};

#endif
