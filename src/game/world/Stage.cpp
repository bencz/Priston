#include "game/world/Stage.h"
#include "core/AngleTables.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace Priston::World
{
namespace
{
StageReleaseCallback releaseCallback = nullptr;
int PlaneProduct(POINT3D *p1, POINT3D *p2, POINT3D *p3, POINT3D *p)
{
	int ux, uy, uz;
	int vx, vy, vz;
	int nx, ny, nz;
	int result;


	ux = (p2->x - p1->x) >> 6;
	uy = (p2->y - p1->y) >> 6;
	uz = (p2->z - p1->z) >> 6;

	vx = (p3->x - p1->x) >> 6;
	vy = (p3->y - p1->y) >> 6;
	vz = (p3->z - p1->z) >> 6;


	nx = (uy*vz - uz*vy) >> 2;
	ny = (uz*vx - ux*vz) >> 2;
	nz = (ux*vy - uy*vx) >> 2;


	result = (nx*((p->x - p1->x) >> 6) + ny*((p->y - p1->y) >> 6) + nz*((p->z - p1->z) >> 6));

	return result;
}

int SegmentTriangleImpact(POINT3D *p1, POINT3D *p2, POINT3D *p3, POINT3D *sp, POINT3D *ep)
{

	int vx, vy, vz;
	POINT3D cp1, cp2, cp3;
	int c1, c2;

	c1 = PlaneProduct(p1, p2, p3, sp);
	c2 = PlaneProduct(p1, p2, p3, ep);

	if((c1 <= 0 && c2 <= 0) || (c1 > 0 && c2 > 0))
		return FALSE;

	vx = (ep->x - sp->x) << 4;
	vy = (ep->y - sp->y) << 4;
	vz = (ep->z - sp->z) << 4;

	cp1.x = p1->x + vx;
	cp1.y = p1->y + vy;
	cp1.z = p1->z + vz;

	cp2.x = p2->x + vx;
	cp2.y = p2->y + vy;
	cp2.z = p2->z + vz;

	cp3.x = p3->x + vx;
	cp3.y = p3->y + vy;
	cp3.z = p3->z + vz;

	c1 = PlaneProduct(p1, p2, &cp1, sp);
	if(c1 >= 0)  return FALSE;

	c1 = PlaneProduct(p2, p3, &cp2, sp);
	if(c1 >= 0)  return FALSE;

	c1 = PlaneProduct(p3, p1, &cp3, sp);
	if(c1 >= 0)  return FALSE;

	return TRUE;
}

static int MovementLines(POINT3D *Posi, POINT3D *Angle, int dist, int ObjWidth, int ObjHeight, smLINE3D *Lines, POINT3D *ep)
{
	int width;

	int dist2 = dist + fONE * 12;
	int PosiMinY = fONE * 12;
	int PosiMaxY = ObjHeight - (ObjHeight >> 2);

	width = ObjWidth >> 2;

	GetMoveLocation(0, 0, dist, Angle->x, Angle->y, Angle->z);
	ep->x = Posi->x + GeoResult_X;
	ep->y = Posi->y + GeoResult_Y;
	ep->z = Posi->z + GeoResult_Z;

	GetMoveLocation(0, PosiMinY, 0, Angle->x, Angle->y, Angle->z);
	Lines[0].sp.x = Posi->x + GeoResult_X;
	Lines[0].sp.y = Posi->y + GeoResult_Y;
	Lines[0].sp.z = Posi->z + GeoResult_Z;

	GetMoveLocation(0, PosiMinY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[0].ep.x = Posi->x + GeoResult_X;
	Lines[0].ep.y = Posi->y + GeoResult_Y;
	Lines[0].ep.z = Posi->z + GeoResult_Z;

	GetMoveLocation(0, PosiMaxY, 0, Angle->x, Angle->y, Angle->z);
	Lines[1].sp.x = Posi->x + GeoResult_X;
	Lines[1].sp.y = Posi->y + GeoResult_Y;
	Lines[1].sp.z = Posi->z + GeoResult_Z;

	GetMoveLocation(0, PosiMaxY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[1].ep.x = Posi->x + GeoResult_X;
	Lines[1].ep.y = Posi->y + GeoResult_Y;
	Lines[1].ep.z = Posi->z + GeoResult_Z;

	GetMoveLocation(-width, PosiMinY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[2].sp.x = Posi->x + GeoResult_X;
	Lines[2].sp.y = Posi->y + GeoResult_Y;
	Lines[2].sp.z = Posi->z + GeoResult_Z;

	GetMoveLocation(width, PosiMinY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[2].ep.x = Posi->x + GeoResult_X;
	Lines[2].ep.y = Posi->y + GeoResult_Y;
	Lines[2].ep.z = Posi->z + GeoResult_Z;

	GetMoveLocation(-width, PosiMaxY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[3].sp.x = Posi->x + GeoResult_X;
	Lines[3].sp.y = Posi->y + GeoResult_Y;
	Lines[3].sp.z = Posi->z + GeoResult_Z;

	GetMoveLocation(width, PosiMaxY, dist2, Angle->x, Angle->y, Angle->z);
	Lines[3].ep.x = Posi->x + GeoResult_X;
	Lines[3].ep.y = Posi->y + GeoResult_Y;
	Lines[3].ep.z = Posi->z + GeoResult_Z;

	return 4;
}
}

int Stage::stepHeight = 10 * fONE;

void SetStageReleaseCallback(StageReleaseCallback callback) { releaseCallback = callback; }

Stage::Stage(std::shared_ptr<const smLib3d::Model> model, std::filesystem::path directory, Content content)
    : model_(std::move(model)), directory_(std::move(directory))
{
    if (!model_ || model_->Data().kind != smLib3d::AssetKind::Stage)
        throw smLib3d::Error("World stage requires an immutable stage asset");
    BuildCollision();
    if (content == Content::CollisionOnly) model_.reset();
    ready_ = true;
}

// A stage without a model was never given to the renderer (a stage built on a job, before its publication): it has
// nothing to release there, and its loading thread must not reach the renderer.
Stage::~Stage() { if (releaseCallback && model_) releaseCallback(this); }

void Stage::Reset(std::shared_ptr<const smLib3d::Model> model, std::filesystem::path directory, Content content)
{
    Stage next(std::move(model), std::move(directory), content);
    if (releaseCallback && model_) releaseCallback(this);
    model_.swap(next.model_); directory_.swap(next.directory_);
    std::swap(ready_, next.ready_);
    std::swap(mapRectangle_, next.mapRectangle_);
    std::swap(objects_, next.objects_);
    vertices_.swap(next.vertices_); faces_.swap(next.faces_);
    cells_.swap(next.cells_); cellFaces_.swap(next.cellFaces_);
    queryFaces_.swap(next.queryFaces_); faceEpoch_.swap(next.faceEpoch_);
    polyHeightCache_.swap(next.polyHeightCache_);
    std::swap(epoch_, next.epoch_); std::swap(waterHeight_, next.waterHeight_);
}

void Stage::BuildCollision()
{
    const auto &asset = model_->Data();
    // Gameplay and projected lamps still consume Q8 positions and a Q16 range.
    // Reject assets outside that boundary while loading, before frame submission.
    for (const auto &light : asset.lights)
    {
        const auto position = light.position + asset.origin;
        Priston::WorldToFixed(position.x); Priston::WorldToFixed(position.y); Priston::WorldToFixed(position.z);
        Priston::WorldToFixed(light.range * 256);
        Priston::WorldToFixed(light.radius);
        for (const auto color : {light.color.x, light.color.y, light.color.z})
            if (!std::isfinite(color) || std::round(color * 255) < std::numeric_limits<int>::min() ||
                std::round(color * 255) > std::numeric_limits<int>::max())
                throw smLib3d::Error("Stage light exceeds game color range");
    }
    smLib3d::Pose rest(model_);
    std::vector<smLib3d::Vec3> positions;
    bool first = true;
    std::size_t vertexCount = 0, faceCount = 0;
    for (const auto &mesh : asset.meshes)
    {
        vertexCount += mesh.positions.size();
        for (const auto &primitive : mesh.primitives) faceCount += primitive.indexCount / 3;
    }
    vertices_.reserve(vertexCount);
    faces_.reserve(faceCount);
    for (smLib3d::Index m = 0; m < asset.meshes.size(); ++m)
    {
        const auto &mesh = asset.meshes[m];
        rest.Skin(m, positions);
        const auto base = vertices_.size();
        for (const auto &position : positions)
        {
            const POINT3D fixed = {Priston::WorldToFixed(position.x), Priston::WorldToFixed(position.y),
                Priston::WorldToFixed(position.z)};
            vertices_.push_back(fixed);
            if (first) { mapRectangle_ = {fixed.x, fixed.z, fixed.x, fixed.z}; first = false; }
            else
            {
                mapRectangle_.left = std::min<LONG>(mapRectangle_.left, fixed.x);
                mapRectangle_.right = std::max<LONG>(mapRectangle_.right, fixed.x);
                mapRectangle_.top = std::min<LONG>(mapRectangle_.top, fixed.z);
                mapRectangle_.bottom = std::max<LONG>(mapRectangle_.bottom, fixed.z);
            }
        }
        const auto inverse = mesh.node == smLib3d::NoIndex ? std::optional<smLib3d::Matrix>(smLib3d::Matrix{}) :
            smLib3d::Inverse(rest.World()[mesh.node]);
        if (!mesh.collisionNormals.empty() && (!inverse || !mesh.skin.empty()))
            throw smLib3d::Error("Authored collision planes require an invertible rigid mesh transform");
        for (const auto &primitive : mesh.primitives)
        {
            const auto *material = primitive.material == smLib3d::NoIndex ? nullptr : &asset.materials[primitive.material];
            const auto flags = material ? material->surfaceFlags : smLib3d::SurfaceSolid;
            for (auto index = primitive.firstIndex; index < primitive.firstIndex + primitive.indexCount; index += 3)
            {
                if (faces_.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
                    throw smLib3d::Error("World stage exceeds collision query face capacity");
                CollisionFace face{};
                face.solid = (flags & smLib3d::SurfaceSolid) != 0;
                face.ice = (flags & smLib3d::SurfaceIce) != 0;
                // Classic stages mark water by material transparency; GLB marks it explicitly.
                face.water = (flags & smLib3d::SurfaceWater) != 0 || (material &&
                    material->model == smLib3d::MaterialModel::Priston && 1 - material->baseColor.w > 0.1);
                for (unsigned corner = 0; corner < 3; ++corner)
                    face.vertices[corner] = base + mesh.indices[index + corner];
                if (!mesh.collisionNormals.empty())
                {
                    const auto n = mesh.collisionNormals[index / 3];
                    const double source[3] = {n.x, n.y, n.z};
                    for (unsigned axis = 0; axis < 3; ++axis)
                    {
                        double value = 0;
                        for (unsigned component = 0; component < 3; ++component)
                            value += (*inverse)(component, axis) * source[component];
                        value *= 32768;
                        if (!std::isfinite(value) || value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
                            throw smLib3d::Error("World collision plane exceeds fixed-point range");
                        face.normal[axis] = static_cast<int>(std::llround(value));
                    }
                }
                else
                {
                    POINT3D p[3], normal{};
                    for (unsigned corner = 0; corner < 3; ++corner)
                    {
                        const auto &v = vertices_[face.vertices[corner]];
                        p[corner] = {v.x >> FLOATNS, v.y >> FLOATNS, v.z >> FLOATNS};
                    }
                    const auto cross = smLib3d::Cross(smLib3d::Vec3{double(p[1].x-p[0].x),double(p[1].y-p[0].y),double(p[1].z-p[0].z)},
                        smLib3d::Vec3{double(p[2].x-p[0].x),double(p[2].y-p[0].y),double(p[2].z-p[0].z)});
                    if (smLib3d::Dot(cross, cross) > 0) SetNormal(&p[0], &p[1], &p[2], &normal);
                    face.normal = {normal.x, normal.y, normal.z};
                }
                faces_.push_back(face);
            }
        }
    }
    if (!asset.authoredBounds.empty)
        mapRectangle_ = {Priston::WorldToFixed(asset.authoredBounds.minimum.x + asset.origin.x), Priston::WorldToFixed(asset.authoredBounds.minimum.z + asset.origin.z),
            Priston::WorldToFixed(asset.authoredBounds.maximum.x + asset.origin.x), Priston::WorldToFixed(asset.authoredBounds.maximum.z + asset.origin.z)};
    faceEpoch_.assign(faces_.size(), 0);
    BuildCells();
}

void Stage::BuildCells()
{
    // Counting sort in two passes over the same visits; each cell lists its faces in face order.
    const auto visit = [this](auto &&function) {
        for (smLib3d::Index face = 0; face < faces_.size(); ++face)
        {
            const auto &a = vertices_[faces_[face].vertices[0]], &b = vertices_[faces_[face].vertices[1]], &c = vertices_[faces_[face].vertices[2]];
            const int left = std::min({a.x, b.x, c.x}) >> 14, right = std::max({a.x, b.x, c.x}) >> 14;
            const int top = std::min({a.z, b.z, c.z}) >> 14, bottom = std::max({a.z, b.z, c.z}) >> 14;
            unsigned visits = 0;
            for (int x = left; x <= right && visits < 65536; ++x)
                for (int z = top; z <= bottom && visits < 65536; ++z, ++visits)
                    function((z & 255) * 256 + (x & 255), face);
        }
    };
    cells_.assign(256 * 256, {});
    const auto limit = smLib3d::Limits{}.elements;
    std::size_t total = 0;
    visit([&](int cell, smLib3d::Index) {
        if (total++ >= limit)
            throw smLib3d::Error("World collision grid exceeds element limit");
        ++cells_[cell].count;
    });
    total = 0;
    for (auto &cell : cells_) { cell.first = total; total += cell.count; cell.count = 0; }
    cellFaces_.resize(total);
    visit([&](int cell, smLib3d::Index face) {
        auto &entry = cells_[cell];
        cellFaces_[entry.first + entry.count++] = face;
    });
}

void Stage::NextEpoch()
{
    if (++epoch_ == 0) { std::fill(faceEpoch_.begin(), faceEpoch_.end(), 0); epoch_ = 1; }
}

int Stage::MakeAreaFaceList(int x, int z, int width, int height, int top, int bottom)
{
    queryFaces_.clear();
    if (!Ready()) return 0;
    NextEpoch();
    // Visit every 64-unit cell the requested rectangle touches.
    const int sx = x >> 14, sz = z >> 14;
    const int wx = ((x + width) >> 14) + 1, wz = ((z + height) >> 14) + 1;
    for (int cx = sx; cx < wx; ++cx) for (int cz = sz; cz < wz; ++cz)
    {
        const auto &cell = cells_[(cz & 255) * 256 + (cx & 255)];
        for (std::size_t i = cell.first; i < cell.first + cell.count; ++i)
        {
            const auto index = cellFaces_[i];
            if (faceEpoch_[index] == epoch_) continue;
            faceEpoch_[index] = epoch_;
            auto &face = faces_[index];
            const int y1 = vertices_[face.vertices[0]].y, y2 = vertices_[face.vertices[1]].y, y3 = vertices_[face.vertices[2]].y;
            if ((y1 < top && y1 > bottom) || (y2 < top && y2 > bottom) || (y3 < top && y3 > bottom))
                queryFaces_.push_back(&face);
        }
    }
    NextEpoch();
    return static_cast<int>(queryFaces_.size());
}

template<class Function> int Stage::IterateFloorFaces(int x, int y, int z, int height, Function function)
{
    const int count = MakeAreaFaceList(x - 64*fONE, z - 64*fONE, 128*fONE, 128*fONE, y + height, y - height);
    for (auto *face : queryFaces_) if (face->solid) function(face);
    return count;
}


int Stage::GetPlaneProduct(CollisionFace *face, POINT3D *p)
{
	POINT3D *vp = &vertices_[face->vertices[0]];

	int result = ((face->normal[0] >> 4) * ((p->x - vp->x) >> 4) +
		(face->normal[1] >> 4) * ((p->y - vp->y) >> 4) +
		(face->normal[2] >> 4) * ((p->z - vp->z) >> 4));

	return result;
}

int Stage::GetTriangleImact(CollisionFace *face, smLINE3D *pLines, int LineCnt)
{
	int vx, vy, vz;
	POINT3D p1, p2, p3;
	POINT3D cp;
	POINT3D *sp, *ep;
	int c1, c2;
	POINT3D *vp;
	int cnt;
	int flag, TrueCnt;

	vp = &vertices_[face->vertices[0]];
	p1.x = vp->x;	p1.y = vp->y;	p1.z = vp->z;
	vp = &vertices_[face->vertices[1]];
	p2.x = vp->x;	p2.y = vp->y;	p2.z = vp->z;
	vp = &vertices_[face->vertices[2]];
	p3.x = vp->x;	p3.y = vp->y;	p3.z = vp->z;

	TrueCnt = 0;

	for(cnt = 0; cnt < LineCnt; cnt++)
	{
		sp = &pLines[cnt].sp;
		ep = &pLines[cnt].ep;

		flag = TRUE;

		if(((sp->y < p1.y && sp->y < p2.y && sp->y < p3.y) ||
			(sp->y > p1.y && sp->y > p2.y && sp->y > p3.y)) &&
			((ep->y < p1.y && ep->y < p2.y && ep->y < p3.y) ||
			(ep->y > p1.y && ep->y > p2.y && ep->y > p3.y)))
			flag = FALSE;

		if(flag)
		{

			c1 = GetPlaneProduct(face, sp);
			c2 = GetPlaneProduct(face, ep);
			if((c1 <= 0 && c2 <= 0) || (c1 > 0 && c2 > 0)) flag = FALSE;

			if(c1 <= 0)
			{
				vx = (ep->x - sp->x) << 8;
				vy = (ep->y - sp->y) << 8;
				vz = (ep->z - sp->z) << 8;
			}
			else
			{
				vx = (sp->x - ep->x) << 8;
				vy = (ep->y - ep->y) << 8;
				vz = (ep->z - ep->z) << 8;
			}

			if(flag == TRUE)
			{
				cp.x = p1.x + vx;
				cp.y = p1.y + vy;
				cp.z = p1.z + vz;

				c1 = PlaneProduct(&p1, &p2, &cp, sp);

				if(c1 > 0)  flag = FALSE;

			}

			if(flag == TRUE)
			{
				cp.x = p2.x + vx;
				cp.y = p2.y + vy;
				cp.z = p2.z + vz;
				c1 = PlaneProduct(&p2, &p3, &cp, sp);

				if(c1 > 0)  flag = FALSE;

			}

			if(flag == TRUE)
			{
				cp.x = p3.x + vx;
				cp.y = p3.y + vy;
				cp.z = p3.z + vz;
				c1 = PlaneProduct(&p3, &p1, &cp, sp);

				if(c1 > 0)  flag = FALSE;

			}

			if(flag == TRUE)
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

int Stage::CheckNextMove(POINT3D *Posi, POINT3D *Angle, POINT3D *MovePosi, int dist, int ObjWidth, int ObjHeight, OccupancyQuery occupied)
{
	int he, height;

	int cnt;
	CollisionFace *face;

	POINT3D ep;

	POINT3D zAngle[3];

	smLINE3D Lines[8];

	if(!Ready()) return FALSE;

	waterHeight_ = noHeight;

	height = noHeight;

	zAngle[0].x = Angle->x;
	zAngle[0].y = Angle->y;
	zAngle[0].z = Angle->z;

	zAngle[1].x = Angle->x;
	zAngle[1].y = (Angle->y - 768) & ANGLE_MASK;
	zAngle[1].z = Angle->z;

	zAngle[2].x = Angle->x;
	zAngle[2].y = (Angle->y + 768) & ANGLE_MASK;
	zAngle[2].z = Angle->z;

	int hy;
	int heFace;

	int acnt;
	int cnt2;
	int Sucess = 0;
	int Oly = Posi->y;
	int	WaterHeight;
	int	whe;

	hy = (ObjHeight + fONE * 16384);

	acnt = MakeAreaFaceList(Posi->x - fONE * 64 * 1, Posi->z - fONE * 64 * 1, fONE * 64 * 2, fONE * 64 * 2, Posi->y + hy, Posi->y - hy);

	if(!acnt) return FALSE;

	int ccnt;
	int LineCnt;

	WaterHeight = noHeight;

	for(ccnt = 0; ccnt < 3; ccnt++)
	{

		LineCnt = MovementLines(Posi, &zAngle[ccnt], dist, ObjWidth, ObjHeight, Lines, &ep);

		for(cnt = 0; cnt < acnt; cnt++)
		{

			face = queryFaces_[cnt];

			if(face->solid)
			{
				he = GetPolyHeight(face, ep.x, ep.z);
				if(he != noHeight)
				{
					hy = he - ep.y;
					if(hy < stepHeight)
					{
						if(height < he)
						{
							height = he;
							heFace = cnt;
						}
					}

				}
			}
			else
			{

				if(face->water)

				{

					he = GetPolyHeight(face, ep.x, ep.z);
					if(WaterHeight < he) WaterHeight = he;
				}
			}
		}

		if(height != noHeight)
		{
			waterHeight_ = WaterHeight;
			whe = (height + (ObjHeight >> 1)) + 10 * fONE;
			if(WaterHeight != noHeight && WaterHeight > whe &&
				WaterHeight < whe + 5 * fONE)
			{

				cnt2 = 0;
			}
			else
			{
				for(cnt2 = 0; cnt2 < acnt; cnt2++)
				{
					if(queryFaces_[cnt2]->solid)
					{
						if(GetTriangleImact(queryFaces_[cnt2], Lines, LineCnt) == TRUE)
						{
							cnt2 = -1;
							break;
						}
					}
				}
			}

			if(cnt2 > 0)
			{
				if(occupied)
				{
					if(ccnt > 0 && !occupied(ep.x, height, ep.z))
					{
						MovePosi->x = ep.x;
						MovePosi->z = ep.z;
						MovePosi->y = height;
						Sucess = TRUE;
						return ccnt + 1;
					}
				}
				else
				{
					MovePosi->x = ep.x;
					MovePosi->z = ep.z;
					MovePosi->y = height;
					Sucess = TRUE;
					return ccnt + 1;
				}
			}
		}

		if(ccnt == 0) dist >>= 1;
	}

	return FALSE;
}

int Stage::GetFloorHeight(int x, int y, int z, int ObjHeight)
{
	int height = noHeight;
	int hy = (ObjHeight + fONE * 16384);

	int acnt = IterateFloorFaces( x, y, z, hy, [&](CollisionFace *face)
	{
		int he = GetPolyHeight(face, x, z);
		if(he != noHeight)
		{
			int dy = he - y;
			if(dy < 10 * fONE)
			{
				if(height < he)
					height = he;
			}
		}
	});

	if(!acnt) return noHeight;

	return height;
}

int Stage::GetFloorHeight2(int x, int y, int z, int ObjHeight)
{
	int height = noHeight;
	int hy = (ObjHeight + fONE * 16384);

	int acnt = IterateFloorFaces( x, y, z, hy, [&](CollisionFace *face)
	{
		int he = GetPolyHeight(face, x, z);
		if(he != noHeight)
		{
			int dy = he - y;
			if(dy > 10 * fONE)
			{
				if(height > he)
					height = he;
			}
		}
	});

	if(!acnt) return noHeight;

	return height;
}

int Stage::GetEmptyHeight(int x, int y, int z, int ObjHeight)
{
	int height = noHeight;
	int hy = (ObjHeight + fONE * 16384);
	int fchk = 0;

	int acnt = IterateFloorFaces( x, y, z, hy, [&](CollisionFace *face)
	{
		int he = GetPolyHeight(face, x, z);
		if(he != noHeight)
		{
			if(height < he)
				height = he;
			if(he<y + ObjHeight && he>y)
				fchk++;
		}
	});

	if(!acnt) return noHeight;

	if(fchk == 0) return 0;

	return height;
}

int Stage::CheckFloorFaceHeight(int x, int y, int z, int hSize)
{
	int cnt;
	CollisionFace *face;

	int	height = 1000000;
	int acnt;
	int he;
	int hy = fONE * 16384;

	acnt = MakeAreaFaceList(x - fONE * 64 * 1, z - fONE * 64 * 1, fONE * 64 * 2, fONE * 64 * 2, y + hy, y - hy);

	if(!acnt) return noHeight;

	for(cnt = 0; cnt < acnt; cnt++)
	{
		face = queryFaces_[cnt];
		if(face->solid)
		{
			he = abs(GetPolyHeight(face, x, z) - y);
			if(he < height) height = he;
			if(he <= hSize) return 0;
		}
	}

	if(height == 1000000) height = noHeight;

	return height;
}

int Stage::CheckVecImpact(POINT3D *Posi, POINT3D *Angle, int dist)
{
	smLINE3D sLine[1];

	if(!Ready()) return 0;

	int hy;
	int acnt;
	int cnt2;

	hy = (fONE * 64);

	acnt = MakeAreaFaceList(Posi->x - fONE * 64 * 1, Posi->z - fONE * 64 * 1, fONE * 64 * 2, fONE * 64 * 2, Posi->y + hy, Posi->y - hy);

	if(!acnt) return TRUE;

	memcpy(&sLine[0].sp, Posi, sizeof(POINT3D));
	GetMoveLocation(0, 0, dist, Angle->x, Angle->y, Angle->z);

	sLine[0].ep.x = Posi->x + GeoResult_X;
	sLine[0].ep.y = Posi->y + GeoResult_Y;
	sLine[0].ep.z = Posi->z + GeoResult_Z;

	for(cnt2 = 0; cnt2 < acnt; cnt2++)
	{
		if(queryFaces_[cnt2]->solid)
		{
			if(GetTriangleImact(queryFaces_[cnt2], sLine, 1) == TRUE)
			{

				Posi->x = sLine[0].ep.x;
				Posi->y = sLine[0].ep.y;
				Posi->z = sLine[0].ep.z;

				return FALSE;
			}
		}
	}

	Posi->x = sLine[0].ep.x;
	Posi->y = sLine[0].ep.y;
	Posi->z = sLine[0].ep.z;

	return TRUE;
}

int Stage::CheckVecImpact2(int sx, int sy, int sz, int ex, int ey, int ez)
{
	smLINE3D sLine[1];

	if(!Ready()) return 0;

	int hy;
	int acnt;
	int cnt2;

	hy = (fONE * 128);

	acnt = MakeAreaFaceList(sx - fONE * 64 * 1, sz - fONE * 64 * 1, fONE * 64 * 2, fONE * 64 * 2, sy + hy, sy - hy);

	if(!acnt) return TRUE;

	sLine[0].sp.x = sx;
	sLine[0].sp.y = sy;
	sLine[0].sp.z = sz;

	sLine[0].ep.x = ex;
	sLine[0].ep.y = ey;
	sLine[0].ep.z = ez;

	for(cnt2 = 0; cnt2 < acnt; cnt2++)
	{
		if(queryFaces_[cnt2]->solid)
		{
			if(GetTriangleImact(queryFaces_[cnt2], sLine, 1) == TRUE)
			{
				return FALSE;
			}
		}
	}

	return TRUE;
}

int Stage::CheckFaceIceFoot(POINT3D *Pos, POINT3D *Angle, int CheckHeight)
{
	int num = CheckHeight + (fONE * 16384);
	int acnt = MakeAreaFaceList(Pos->x - (fONE * 64 * 1), Pos->z - (fONE * 64 * 1),
		fONE * 64 * 2, fONE * 64 * 2, Pos->y + num, Pos->y - num);
	if(!acnt)
		return 0;

	CollisionFace *face;
	int			  faceNum = 0, faceheight = noHeight;
	for(int cnt = 0; cnt < acnt; cnt++)
	{
		face = queryFaces_[cnt];

		if(face->solid && face->ice)
		{
			num = GetPolyHeight(face, Pos->x, Pos->z);
			if(num != noHeight)
			{
				if((num - Pos->y) < 10 * fONE)
				{
					if(faceheight < num)
					{
						faceheight = num;
						faceNum = cnt;
					}
				}
			}
		}
	}

	if(faceNum == 0)
		return 0;

	face = queryFaces_[faceNum];
	Angle->x = GetRadian2D(0, -1024, face->normal[2], face->normal[1]);
	Angle->z = GetRadian2D(0, -1024, face->normal[0], face->normal[1]);
	Pos->y = faceheight + (1 * fONE);
	return 1;
}

void Stage::FillPolyHeightCache(CollisionFace *face, PolyHeightCache &c)
{
	POINT3D		*p[3];
	POINT3D		*ptop, *pmid, *pbot;
	int cnt;
	int lx, tx, bx;
	int ly, ty, by;
	int lz, tz, bz;

	p[0] = &vertices_[face->vertices[0]];
	p[1] = &vertices_[face->vertices[1]];
	p[2] = &vertices_[face->vertices[2]];

	ptop = p[0];
	pbot = p[1];
	pmid = p[2];

	for(cnt = 0; cnt < 3; cnt++)
	{
		if(p[cnt]->z < ptop->z) ptop = p[cnt];
	}

	if(ptop == pbot) pbot = pmid;

	for(cnt = 0; cnt < 3; cnt++)
	{
		if(p[cnt]->z > pbot->z && ptop != p[cnt]) pbot = p[cnt];
	}

	for(cnt = 0; cnt < 3; cnt++)
	{
		if(ptop != p[cnt] && pbot != p[cnt])
		{
			pmid = p[cnt];
			break;
		}
	}

	lz = pbot->z - ptop->z;
	tz = pmid->z - ptop->z;
	bz = pbot->z - pmid->z;

	if(lz != 0) lx = ((pbot->x - ptop->x) << FLOATNS) / lz;
	else lx = 0;
	if(tz != 0) tx = ((pmid->x - ptop->x) << FLOATNS) / tz;
	else tx = 0;
	if(bz != 0) bx = ((pbot->x - pmid->x) << FLOATNS) / bz;
	else bx = 0;

	if(lz != 0) ly = ((pbot->y - ptop->y) << FLOATNS) / lz;
	else ly = 0;
	if(tz != 0) ty = ((pmid->y - ptop->y) << FLOATNS) / tz;
	else ty = 0;
	if(bz != 0) by = ((pbot->y - pmid->y) << FLOATNS) / bz;
	else by = 0;

	c.topX = ptop->x; c.topY = ptop->y; c.topZ = ptop->z;
	c.midX = pmid->x; c.midY = pmid->y; c.midZ = pmid->z;
	c.botZ = pbot->z;
	c.lx = lx; c.tx = tx; c.bx = bx;
	c.ly = ly; c.ty = ty; c.by = by;
	c.valid = 1;
}

int Stage::GetPolyHeight(CollisionFace *face, int x, int z)
{
	int   x1, x2;
	int   y1, y2;
	int	  ye, xe;
	int	  yl;
	int   cnt;

	// Collision faces remain in this immutable instance's contiguous storage.
	if(polyHeightCache_.empty()) polyHeightCache_.resize(faces_.size());
	auto *c = &polyHeightCache_[static_cast<std::size_t>(face - faces_.data())];
	if(!c->valid) FillPolyHeightCache(face, *c);

	if(z < c->topZ || z > c->botZ)
		return noHeight;

	x1 = ((c->lx * (z - c->topZ)) >> FLOATNS) + c->topX;

	if(z < c->midZ)
	{
		x2 = ((c->tx * (z - c->topZ)) >> FLOATNS) + c->topX;
	}
	else
	{
		x2 = ((c->bx * (z - c->midZ)) >> FLOATNS) + c->midX;
	}

	y1 = ((c->ly * (z - c->topZ)) >> FLOATNS) + c->topY;

	if(z < c->midZ)
	{
		y2 = ((c->ty * (z - c->topZ)) >> FLOATNS) + c->topY;
	}
	else
	{
		y2 = ((c->by * (z - c->midZ)) >> FLOATNS) + c->midY;
	}

	if(x1 > x2)
	{
		cnt = x1; x1 = x2; x2 = cnt;
		cnt = y1; y1 = y2; y2 = cnt;
	}

	if(x<x1 || x>x2)
		return noHeight;

	xe = x2 - x1;
	ye = y2 - y1;

	if(xe != 0) yl = (ye << FLOATNS) / xe;
	else yl = y1;

	return ((yl * (x - x1)) >> FLOATNS) + y1;
}

int Stage::GetAreaHeight(int ax, int az, int x, int z)
{
    int height = noFloor;
    if (!Ready()) return height;
    const auto &cell = cells_[(az & 255) * 256 + (ax & 255)];
    for (std::size_t i = cell.first; i < cell.first + cell.count; ++i)
    {
        const auto index = cellFaces_[i];
        auto &face = faces_[index];
        if (faceEpoch_[index] != epoch_ && face.solid)
        {
            faceEpoch_[index] = epoch_;
            const int value = GetPolyHeight(&face, x, z);
            if (value != noHeight && value > height) height = value;
        }
    }
    return height;
}

int Stage::GetAreaHeight2(int ax, int az, int x, int z)
{
    int height = noFloor;
    if (!Ready()) return height;
    const auto &cell = cells_[(az & 255) * 256 + (ax & 255)];
    for (std::size_t i = cell.first; i < cell.first + cell.count; ++i)
    {
        const auto index = cellFaces_[i];
        auto &face = faces_[index];
        if (faceEpoch_[index] != epoch_)
        {
            faceEpoch_[index] = epoch_;
            const int value = GetPolyHeight(&face, x, z);
            if (value != noHeight && value > height) height = value;
        }
    }
    return height;
}

int Stage::GetHeight(int x, int z)
{
    if (!Ready()) return 0;
    const int height = GetAreaHeight(x >> 14, z >> 14, x, z);
    NextEpoch();
    return height;
}

int Stage::GetHeight2(int x, int z)
{
    if (!Ready()) return 0;
    const int height = GetAreaHeight2(x >> 14, z >> 14, x, z);
    NextEpoch();
    return height;
}

int Stage::CheckSolid(int sx, int sy, int sz, int dx, int dy, int dz)
{
    if (!Ready()) return FALSE;
    POINT3D start{sx, sy, sz}, end{dx, dy, dz};
    const unsigned cells[] = {unsigned(((dz >> 14) & 255)*256 + ((dx >> 14) & 255)),
        unsigned(((sz >> 14) & 255)*256 + ((sx >> 14) & 255))};
    for (const auto index : cells)
    {
        const auto &cell = cells_[index];
        for (std::size_t i = cell.first; i < cell.first + cell.count; ++i)
        {
            const auto index = cellFaces_[i];
            const auto &face = faces_[index];
            if (faceEpoch_[index] != epoch_ && face.solid)
            {
                faceEpoch_[index] = epoch_;
                if (SegmentTriangleImpact(&vertices_[face.vertices[0]], &vertices_[face.vertices[1]],
                    &vertices_[face.vertices[2]], &start, &end))
                { NextEpoch(); return TRUE; }
            }
        }
    }
    NextEpoch();
    return FALSE;
}
}
