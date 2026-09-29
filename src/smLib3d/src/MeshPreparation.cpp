#include "ImportSupport.h"

#include <mikktspace.h>

#include <cstring>
#include <unordered_map>

namespace smLib3d
{
namespace
{
double Single(double value)
{
	return static_cast<double>(static_cast<float>(value));
}

template<class T> void AppendBits(std::uint64_t &hash, const T &value)
{
	unsigned char bytes[sizeof(T)];
	std::memcpy(bytes, &value, sizeof(T));
	for (const auto byte : bytes) hash = (hash ^ byte) * 1099511628211ull;
}

template<class T> bool SameBits(const T &a, const T &b)
{
	return std::memcmp(&a, &b, sizeof(T)) == 0;
}

// Vertices compare by every stream they carry. Corners that differ in any
// attribute (UV seams, mirrored tangents, skin) stay separate vertices.
class VertexKey
{
public:
	VertexKey(const Mesh &mesh, bool normals) : mesh_(mesh), normals_(normals && !mesh.normals.empty())
	{
	}
	std::uint64_t Hash(Index v) const
	{
		std::uint64_t hash = 14695981039346656037ull;
		AppendBits(hash, mesh_.positions[v]);
		if (normals_) AppendBits(hash, mesh_.normals[v]);
		if (!mesh_.tangents.empty()) AppendBits(hash, mesh_.tangents[v]);
		if (!mesh_.colors.empty()) AppendBits(hash, mesh_.colors[v]);
		for (const auto &uv : mesh_.uvSets) AppendBits(hash, uv[v]);
		if (!mesh_.lightingVectors.empty()) AppendBits(hash, mesh_.lightingVectors[v]);
		if (!mesh_.skin.empty())
		{
			const auto range = mesh_.skin[v];
			for (Index i = range.first; i < range.first + range.count; ++i)
			{
				AppendBits(hash, mesh_.influences[i].joint);
				AppendBits(hash, mesh_.influences[i].weight);
			}
		}
		return hash;
	}
	bool Equal(Index a, Index b) const
	{
		if (!SameBits(mesh_.positions[a], mesh_.positions[b])) return false;
		if (normals_ && !SameBits(mesh_.normals[a], mesh_.normals[b])) return false;
		if (!mesh_.tangents.empty() && !SameBits(mesh_.tangents[a], mesh_.tangents[b])) return false;
		if (!mesh_.colors.empty() && !SameBits(mesh_.colors[a], mesh_.colors[b])) return false;
		for (const auto &uv : mesh_.uvSets)
			if (!SameBits(uv[a], uv[b])) return false;
		if (!mesh_.lightingVectors.empty() && !SameBits(mesh_.lightingVectors[a], mesh_.lightingVectors[b])) return false;
		if (!mesh_.skin.empty())
		{
			const auto x = mesh_.skin[a], y = mesh_.skin[b];
			if (x.count != y.count) return false;
			for (Index i = 0; i < x.count; ++i)
			{
				const auto &p = mesh_.influences[x.first + i], &q = mesh_.influences[y.first + i];
				if (p.joint != q.joint || !SameBits(p.weight, q.weight)) return false;
			}
		}
		return true;
	}

private:
	const Mesh &mesh_;
	bool normals_;
};

}

Mesh detail::GatherVertices(const Mesh &mesh, const std::vector<Index> &sources)
{
	Mesh result;
	result.name = mesh.name;
	result.node = mesh.node;
	result.colorEffect = mesh.colorEffect;
	result.clipFlags = mesh.clipFlags;
	result.vertexLighting = mesh.vertexLighting;
	result.primitives = mesh.primitives;
	result.collisionNormals = mesh.collisionNormals;
	result.uvSets.resize(mesh.uvSets.size());
	const auto count = sources.size();
	result.positions.reserve(count);
	if (!mesh.normals.empty()) result.normals.reserve(count);
	if (!mesh.tangents.empty()) result.tangents.reserve(count);
	if (!mesh.colors.empty()) result.colors.reserve(count);
	if (!mesh.lightingVectors.empty()) result.lightingVectors.reserve(count);
	for (auto &uv : result.uvSets) uv.reserve(count);
	if (!mesh.skin.empty()) result.skin.reserve(count);
	for (const auto v : sources)
	{
		result.positions.push_back(mesh.positions[v]);
		if (!mesh.normals.empty()) result.normals.push_back(mesh.normals[v]);
		if (!mesh.tangents.empty()) result.tangents.push_back(mesh.tangents[v]);
		if (!mesh.colors.empty()) result.colors.push_back(mesh.colors[v]);
		for (std::size_t set = 0; set < mesh.uvSets.size(); ++set) result.uvSets[set].push_back(mesh.uvSets[set][v]);
		if (!mesh.lightingVectors.empty()) result.lightingVectors.push_back(mesh.lightingVectors[v]);
		if (!mesh.skin.empty())
		{
			const auto range = mesh.skin[v];
			result.skin.push_back({result.influences.size(), range.count});
			result.influences.insert(result.influences.end(), mesh.influences.begin() + range.first,
				mesh.influences.begin() + range.first + range.count);
		}
	}
	return result;
}

namespace
{
struct TangentContext
{
	Mesh &mesh;
	const std::vector<Vec2f> &uv;
};

TangentContext &Context(const SMikkTSpaceContext *context)
{
	return *static_cast<TangentContext *>(context->m_pUserData);
}

int FaceCount(const SMikkTSpaceContext *context)
{
	return static_cast<int>(Context(context).mesh.indices.size() / 3);
}

int CornerCount(const SMikkTSpaceContext *, const int)
{
	return 3;
}

Index Corner(const SMikkTSpaceContext *context, int face, int corner)
{
	return Context(context).mesh.indices[static_cast<std::size_t>(face) * 3 + corner];
}

void Position(const SMikkTSpaceContext *context, float out[], const int face, const int corner)
{
	const auto &p = Context(context).mesh.positions[Corner(context, face, corner)];
	out[0] = static_cast<float>(p.x); out[1] = static_cast<float>(p.y); out[2] = static_cast<float>(p.z);
}

void Normal(const SMikkTSpaceContext *context, float out[], const int face, const int corner)
{
	const auto &n = Context(context).mesh.normals[Corner(context, face, corner)];
	out[0] = static_cast<float>(n.x); out[1] = static_cast<float>(n.y); out[2] = static_cast<float>(n.z);
}

void Coordinate(const SMikkTSpaceContext *context, float out[], const int face, const int corner)
{
	const auto &t = Context(context).uv[Corner(context, face, corner)];
	out[0] = static_cast<float>(t.x); out[1] = static_cast<float>(t.y);
}

void Store(const SMikkTSpaceContext *context, const float tangent[], const float sign, const int face, const int corner)
{
	Context(context).mesh.tangents[Corner(context, face, corner)] = {tangent[0], tangent[1], tangent[2], sign};
}

bool NeedsTangents(const Asset &asset, const Mesh &mesh, Index &uvSet)
{
	bool needed = false;
	for (const auto &primitive : mesh.primitives)
	{
		if (primitive.material == NoIndex) continue;
		for (const auto &binding : asset.materials[primitive.material].textures)
			if (binding.semantic == TextureSemantic::Normal || binding.semantic == TextureSemantic::Height)
			{
				if (!needed || binding.semantic == TextureSemantic::Normal) uvSet = binding.uvSet;
				needed = true;
			}
	}
	return needed;
}

// Material 0 keeps its index: effect tables address "the first material".
void PruneMaterials(Asset &asset)
{
	if (asset.materials.empty()) return;
	std::vector<bool> used(asset.materials.size());
	used[0] = true;
	for (const auto &mesh : asset.meshes)
		for (const auto &primitive : mesh.primitives)
			if (primitive.material != NoIndex) used[primitive.material] = true;
	std::vector<Index> materialMap(asset.materials.size(), NoIndex);
	std::vector<Material> materials;
	for (Index i = 0; i < asset.materials.size(); ++i)
		if (used[i])
		{
			materialMap[i] = materials.size();
			materials.push_back(std::move(asset.materials[i]));
		}
	for (auto &mesh : asset.meshes)
		for (auto &primitive : mesh.primitives)
			if (primitive.material != NoIndex) primitive.material = materialMap[primitive.material];
	asset.materials = std::move(materials);

	std::vector<bool> referenced(asset.textures.size());
	for (const auto &material : asset.materials)
	{
		for (const auto &binding : material.textures) referenced[binding.texture] = true;
		for (const auto texture : material.animationTextures) referenced[texture] = true;
	}
	std::vector<Index> textureMap(asset.textures.size(), NoIndex);
	std::vector<Texture> textures;
	for (Index i = 0; i < asset.textures.size(); ++i)
		if (referenced[i])
		{
			textureMap[i] = textures.size();
			textures.push_back(std::move(asset.textures[i]));
		}
	for (auto &material : asset.materials)
	{
		for (auto &binding : material.textures) binding.texture = textureMap[binding.texture];
		for (auto &texture : material.animationTextures) texture = textureMap[texture];
	}
	asset.textures = std::move(textures);
}
}

void GenerateTangents(Mesh &mesh, Index uvSet)
{
	detail::Require(uvSet < mesh.uvSets.size() && mesh.uvSets[uvSet].size() == mesh.positions.size(),
		"Tangent generation requires a complete UV stream");
	detail::Require(mesh.indices.size() % 3 == 0, "Invalid mesh for tangent generation");
	if (mesh.normals.empty()) GenerateNormals(mesh);
	// MikkTSpace, the basis Blender bakes normal maps in, assigns a tangent to
	// every triangle corner. Expand the corners, then weld equal ones again.
	std::vector<Index> corners(mesh.indices.begin(), mesh.indices.end());
	auto expanded = detail::GatherVertices(mesh, corners);
	expanded.indices.resize(corners.size());
	for (Index i = 0; i < corners.size(); ++i) expanded.indices[i] = i;
	expanded.tangents.assign(corners.size(), {});
	TangentContext state{expanded, expanded.uvSets[uvSet]};
	SMikkTSpaceInterface callbacks{};
	callbacks.m_getNumFaces = FaceCount;
	callbacks.m_getNumVerticesOfFace = CornerCount;
	callbacks.m_getPosition = Position;
	callbacks.m_getNormal = Normal;
	callbacks.m_getTexCoord = Coordinate;
	callbacks.m_setTSpaceBasic = Store;
	SMikkTSpaceContext context{&callbacks, &state};
	detail::Require(genTangSpaceDefault(&context) != 0, "MikkTSpace tangent generation failed");
	mesh = std::move(expanded);
	detail::WeldVertices(mesh);
}

void detail::VertexClasses(const Mesh &mesh, bool normals, std::vector<Index> &map, std::vector<Index> &sources)
{
	const auto count = mesh.positions.size();
	const VertexKey key(mesh, normals);
	std::unordered_multimap<std::uint64_t, Index> seen;
	seen.reserve(count);
	map.assign(count, NoIndex);
	sources.clear();
	sources.reserve(count);
	const auto place = [&](Index v) {
		if (map[v] != NoIndex) return;
		const auto hash = key.Hash(v);
		const auto range = seen.equal_range(hash);
		for (auto it = range.first; it != range.second; ++it)
			if (key.Equal(v, sources[it->second]))
			{
				map[v] = it->second;
				return;
			}
		map[v] = sources.size();
		seen.emplace(hash, sources.size());
		sources.push_back(v);
	};
	// First use order keeps vertex fetches local; unreferenced vertices remain.
	for (const auto index : mesh.indices) place(index);
	for (Index v = 0; v < count; ++v) place(v);
}

void detail::WeldVertices(Mesh &mesh)
{
	std::vector<Index> map, sources;
	VertexClasses(mesh, true, map, sources);
	if (sources.size() == map.size() && std::is_sorted(map.begin(), map.end())) return;
	auto result = GatherVertices(mesh, sources);
	result.indices.reserve(mesh.indices.size());
	for (const auto index : mesh.indices) result.indices.push_back(map[index]);
	mesh = std::move(result);
}

void detail::PrepareForStorage(Asset &asset)
{
	PruneMaterials(asset);
	for (auto &mesh : asset.meshes)
	{
		// The renderer consumes geometry as 32-bit floats. Model streams are
		// stored at that precision; stage positions keep their fixed-point grid.
		if (asset.kind == AssetKind::Model)
			for (auto &p : mesh.positions) p = {Single(p.x), Single(p.y), Single(p.z)};
		for (auto &n : mesh.normals) n = {Single(n.x), Single(n.y), Single(n.z)};
		for (auto &uv : mesh.uvSets)
			for (auto &t : uv) t = {Single(t.x), Single(t.y)};
		Index uvSet = 0;
		if (!NeedsTangents(asset, mesh, uvSet) || uvSet >= mesh.uvSets.size()) mesh.tangents.clear();
		else if (mesh.tangents.empty())
		{
			GenerateTangents(mesh, uvSet);
			// Stored UVs grow downward while normal-map green points up the image.
			for (auto &t : mesh.tangents) t.w = -t.w;
		}
		for (auto &t : mesh.tangents) t = {Single(t.x), Single(t.y), Single(t.z), Single(t.w)};
		WeldVertices(mesh);
	}
}
}
