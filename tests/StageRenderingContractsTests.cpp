#include "core/CpuFeatures.h"
#include "render/scene/RenderMesh.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { return 0; }
#endif

namespace
{
void Require(bool ok, const char* message)
{
    if(!ok) throw std::runtime_error(message);
}

void MaterialVisibilityAndCells()
{
    auto stage = std::make_unique<smSTAGE3D>(6, 2);
    smMATERIAL_GROUP materials;
    materials.Init(2);
    materials.MaterialCount = 2;
    for(unsigned i = 0; i < 2; ++i)
    {
        materials.smMaterial[i] = {};
        materials.smMaterial[i].InUse = 1;
        materials.smMaterial[i].BlendType = SMMAT_BLEND_ALPHA;
        materials.smMaterial[i].MeshState = SMMAT_STAT_CHECK_FACE;
    }
    // Avoid transferring the stack material group's ownership to the stage.
    stage->smMaterialGroup = &materials;
    stage->smMaterial = materials.smMaterial;
    struct Detach { smSTAGE3D& stage; ~Detach() { stage.smMaterialGroup = nullptr; stage.smMaterial = nullptr; } } detach{*stage};
    for(int offset : {0, 2048})
    {
        stage->AddVertex(offset * fONE, 0, 0);
        stage->AddVertex((offset + 32) * fONE, 0, 0);
        stage->AddVertex(offset * fONE, 0, 32 * fONE);
    }
    stage->AddFace(0, 1, 2, 0);
    stage->AddFace(3, 4, 5, 0);
    Priston::Render::StageMesh mesh;
    Require(mesh.BuildFromStage(*stage) && mesh.Batches().size() == 2,
        "solid alpha-coded terrain still groups distant torch receivers together");
    stage->Face[1].Vertex[3] = 1;
    materials.smMaterial[1].UseState = sMATS_SCRIPT_NOTVIEW;
    Require(mesh.BuildFromStage(*stage) && mesh.Indices().size() == 3,
        "collision-only wall entered color/shadow geometry");
    Require(stage->nFace == 2 && materials.smMaterial[1].MeshState == SMMAT_STAT_CHECK_FACE,
        "render filtering mutated collision data");
    Require(mesh.BuildFromStage(*stage, 0) && mesh.Indices().size() == 6,
        "explicit collision debug visibility did not restore hidden geometry");
}

int propDraws = 0;
int DrawProp(smSTAGE_OBJ3D* object, const POINT3D* camera, const POINT3D*, DWORD)
{
    Require(object && object->Pattern && camera->x == -15000 * fONE,
        "stage prop draw lost its object/camera");
    ++propDraws;
    return TRUE;
}

void PropSubmission()
{
    auto objects = std::make_unique<smSTAGE_OBJECT>();
    auto pattern = new smPAT3D;
    Require(objects->AddObject(pattern, -15000 * fONE, 0, -25000 * fONE, 0, 0, 0),
        "prop fixture could not be inserted");
    MapPosiTop = MapPosiBot = 0;
    smSetStageObjectRenderCallbacks(&DrawProp, nullptr);
    struct ResetCallback { ~ResetCallback() { smSetStageObjectRenderCallbacks(nullptr, nullptr); } } reset;
    objects->Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    objects->Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    Require(propDraws == 2, "stage props still depend on stale software map scanlines");
    auto& object = objects->mObj[0];
    pattern->MaxFrame = 8000;
    pattern->Frame = 160;
    object.LastDrawTime = 1000;
    smAdvanceStageObjectFrame(&object, 1050);
    Require(pattern->Frame == 260, "stage prop animation cadence changed");
    pattern->MaxFrame = 0;
    smAdvanceStageObjectFrame(&object, 1100);
    Require(pattern->Frame == 0, "static stage prop invalidates deformation every frame");
}

void Assets(const std::filesystem::path& root)
{
    std::filesystem::current_path(root);
    for(const char* path : {"field/dungeon/dun-1.smd", "field/dungeon/dun-5.smd",
        "field/castle/castle.smd", "field/Boss/Boss.smd"})
    {
        auto stage = std::make_unique<smSTAGE3D>();
        Require(stage->LoadFile(const_cast<char*>(path)), "reported field asset failed to load");
        unsigned visibleFaces = 0;
        for(int i = 0; i < stage->nFace; ++i)
            if(!(stage->smMaterial[stage->Face[i].Vertex[3]].UseState & sMATS_SCRIPT_NOTVIEW))
                ++visibleFaces;
        Priston::Render::StageMesh mesh;
        Require(mesh.BuildFromStage(*stage) && mesh.Indices().size() == visibleFaces * 3,
            "field render mesh does not match its authored visible faces");
        std::cout << path << ": " << visibleFaces << " visible faces, "
            << stage->nFace - visibleFaces << " collision-only faces, " << stage->nLight << " lights\n";
    }
    auto objects = std::make_unique<smSTAGE_OBJECT>();
    char wheel[] = "field/dungeon/dun-1-wheel.ase";
    Require(objects->AddObjectFile(wheel) && objects->nObj == 1, "dungeon wheel asset lookup failed");
    auto& object = objects->mObj[0];
    Priston::Render::ActorFrameMesh mesh;
    const POINT3D light{64, 128, -256};
    object.Pattern->Frame = 160;
    Require(mesh.BuildFromStageObject(object, light), "dungeon wheel produces no geometry");
    const auto first = mesh.Vertices();
    object.Pattern->Frame = 1600;
    Require(mesh.BuildFromStageObject(object, light) && first.size() == mesh.Vertices().size(),
        "dungeon wheel animation changed topology");
    bool moved = false;
    for(std::size_t i = 0; i < first.size(); ++i)
        moved |= first[i].x != mesh.Vertices()[i].x || first[i].y != mesh.Vertices()[i].y ||
            first[i].z != mesh.Vertices()[i].z;
    Require(moved, "dungeon wheel animation is frozen");
    std::cout << wheel << ": loaded, " << first.size() << " animated vertices\n";
}
}

int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
        MaterialVisibilityAndCells();
        PropSubmission();
        if(argc == 2) Assets(argv[1]);
    }
    catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    return 0;
}
