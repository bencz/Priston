#pragma once

#include "core/GameMath.h"
#include "game/world/StageObjects.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Priston::World
{
// Terrain owns immutable asset data and a fixed-point collision projection.
// Collision queries use instance-local scratch and run on the game thread.
class Stage
{
public:
    enum class Content { Rendered, CollisionOnly };
    using OccupancyQuery = bool (*)(int x, int y, int z);
    static constexpr int noHeight = -32767;
    // GetHeight's answer where no floor is under the place.
    static constexpr int noFloor = -200 * fONE;
    static int stepHeight;

    Stage() = default;
    Stage(std::shared_ptr<const smLib3d::Model> model, std::filesystem::path directory,
        Content content = Content::Rendered);
    ~Stage();
    Stage(const Stage &) = delete;
    Stage &operator=(const Stage &) = delete;
    void Reset(std::shared_ptr<const smLib3d::Model> model, std::filesystem::path directory,
        Content content = Content::Rendered);
    bool Ready() const { return ready_; }
    // Collision-only stages release their source after building the same queries.
    const std::shared_ptr<const smLib3d::Model> &Model() const { return model_; }
    const std::filesystem::path &Directory() const { return directory_; }
    const RECT &MapRectangle() const { return mapRectangle_; }
    StageObjects &Objects() { return objects_; }
    const StageObjects &Objects() const { return objects_; }
    int WaterHeight() const { return waterHeight_; }
    int DrawStage(int x, int y, int z, int angleX, int angleY, int angleZ, smEMATRIX *cameraMatrix = nullptr);
    int DrawStage2(int x, int y, int z, int angleX, int angleY, int angleZ, smEMATRIX *cameraMatrix = nullptr);
    int DrawOpeningStage(int x, int y, int z, int angleX, int angleY, int angleZ, int frameStep);

    int CheckNextMove(POINT3D *position, POINT3D *angle, POINT3D *destination,
        int distance, int width, int height, OccupancyQuery occupied = nullptr);
    int GetFloorHeight(int x, int y, int z, int height);
    int GetFloorHeight2(int x, int y, int z, int height);
    int GetEmptyHeight(int x, int y, int z, int height);
    int CheckFloorFaceHeight(int x, int y, int z, int height);
    int CheckFaceIceFoot(POINT3D *position, POINT3D *angle, int height);
    int CheckVecImpact(POINT3D *position, POINT3D *angle, int distance);
    int CheckVecImpact2(int sx, int sy, int sz, int ex, int ey, int ez);
    int GetHeight(int x, int z);
    int GetHeight2(int x, int z);
    int CheckSolid(int sx, int sy, int sz, int dx, int dy, int dz);

private:
    struct CollisionFace
    {
        std::array<smLib3d::Index, 3> vertices;
        std::array<int, 3> normal;
        bool solid, water, ice;
    };
    struct PolyHeightCache
    {
        int valid = 0;
        int topX, topY, topZ, midX, midY, midZ, botZ;
        int lx, tx, bx, ly, ty, by;
    };
    struct Cell { std::size_t first = 0, count = 0; };

    void BuildCollision();
    void BuildCells();
    void NextEpoch();
    int MakeAreaFaceList(int x, int z, int width, int height, int top, int bottom);
    int GetPlaneProduct(CollisionFace *face, POINT3D *point);
    int GetTriangleImact(CollisionFace *face, smLINE3D *lines, int count);
    void FillPolyHeightCache(CollisionFace *face, PolyHeightCache &cache);
    int GetPolyHeight(CollisionFace *face, int x, int z);
    int GetAreaHeight(int ax, int az, int x, int z);
    int GetAreaHeight2(int ax, int az, int x, int z);
    template<class Function> int IterateFloorFaces(int x, int y, int z, int height, Function function);

    std::shared_ptr<const smLib3d::Model> model_;
    bool ready_ = false;
    std::filesystem::path directory_;
    RECT mapRectangle_{};
    StageObjects objects_;
    std::vector<POINT3D> vertices_;
    std::vector<CollisionFace> faces_;
    std::vector<Cell> cells_;
    std::vector<smLib3d::Index> cellFaces_;
    std::vector<CollisionFace *> queryFaces_;
    std::vector<std::uint32_t> faceEpoch_;
    std::vector<PolyHeightCache> polyHeightCache_;
    std::uint32_t epoch_ = 1;
    int waterHeight_ = noHeight;
};

using StageReleaseCallback = void (*)(Stage *);
void SetStageReleaseCallback(StageReleaseCallback callback);
// Field-owned loading reuses the game's immutable asset cache; CPU geometry is
// published only after decoding and collision construction both succeed.
bool LoadStage(Stage &stage, const std::filesystem::path &path, const smLib3d::AseStageLighting &lighting = {},
    Stage::Content content = Stage::Content::Rendered);
}
