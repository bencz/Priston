#include <smLib3d/Library.h>
#include "Schema.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace smLib3d
{
namespace
{
constexpr std::size_t MatrixExtraIndices[] = {3, 7, 11, 12, 13, 14, 15};

void Require(bool condition, const char *message)
{
	if (!condition)
	{
		throw Error(message);
	}
}

class BudgetCheck
{
public:
	std::uint32_t SchemaVersion() const noexcept
	{
		return 4;
	}
	explicit BudgetCheck(const Limits &limits) : limits_(limits)
	{
	}

	template<class... T> void operator()(const T &...values)
	{
		(Check(values), ...);
	}
	void AnimationView(const std::vector<AnimationClip> &clips)
	{
		Require(clips.size() <= limits_.elements, "Bound clip count exceeds limit");
		Consume(clips.size() * sizeof(AnimationClip));
		for (const auto &clip : clips)
		{
			Check(clip.name);
			Check(clip.duration);
			Require(clip.tracks.size() <= limits_.elements, "Bound track count exceeds limit");
			Consume(clip.tracks.size() * sizeof(std::shared_ptr<const NodeTrack>));
			Check(clip.events);
		}
	}

private:
	void Check(const MatrixSegment &value)
	{
		Consume(value.ExtraStorageBytes());
		detail::Fields(*this, const_cast<MatrixSegment &>(value));
	}
	void Consume(std::uint64_t bytes)
	{
		Require(bytes <= limits_.allocationBytes - used_, "Asset exceeds allocation budget");
		used_ += bytes;
	}
	void Check(const std::string &value)
	{
		Require(value.size() <= limits_.stringBytes, "Asset string exceeds limit");
		Require(value.find('\0') == std::string::npos, "Asset string contains a NUL character");
		Consume(value.size());
	}
	template<class T> void Check(const std::vector<T> &values)
	{
		Require(values.size() <= limits_.elements && values.size() <= limits_.allocationBytes / sizeof(T), "Asset array exceeds limit");
		Consume(values.size() * sizeof(T));
		for (const auto &value : values)
		{
			Check(value);
		}
	}
	template<class T> void Check(const detail::CompactStream<T> &stream)
	{
		Check(stream.values);
	}
	void Check(const detail::CompactSets &stream)
	{
		Check(stream.sets);
	}
	template<class T> void Check(const std::shared_ptr<const T> &value)
	{
		Require(static_cast<bool>(value), "Asset contains a null animation track");
		Consume(sizeof(T));
		Check(*value);
	}
	template<class T> void Check(const T &value)
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			Require(std::isfinite(value), "Asset contains a non-finite number");
		}
		else if constexpr (!std::is_arithmetic_v<T> && !std::is_enum_v<T>)
		{
			// Fields only visits members; this read-only visitor never changes them.
			detail::Fields(*this, const_cast<T &>(value));
		}
	}
	const Limits &limits_;
	std::uint64_t used_ = 0;
};

bool Range(Index first, Index count, std::size_t size)
{
	return first <= size && count <= size - first;
}

template<class Key> void CheckKeys(const std::vector<Key> &keys, double duration)
{
	double previous = -std::numeric_limits<double>::infinity();
	for (const auto &key : keys)
	{
		// Pre-roll keys can bracket time zero and affect its interpolated value.
		Require(key.time > previous && key.time <= duration, "Animation keys must increase within clip duration");
		previous = key.time;
	}
}
}

std::size_t MatrixSegment::ExtraStorageBytes(const Matrix &from, const Matrix &to) noexcept
{
	for (const auto *matrix : {&from, &to})
		for (const auto index : MatrixExtraIndices)
		{
			const double expected = index == 15 ? 1.0 : 0.0;
			if (std::memcmp(&matrix->values[index], &expected, sizeof(double)) != 0)
				return sizeof(std::array<double, 14>);
		}
	return 0;
}

MatrixSegment::MatrixSegment(double start, double end, const Matrix &from, const Matrix &to, Interpolation interpolation)
	: start(start), end(end), interpolation(interpolation)
{
	for (std::size_t column = 0; column < 3; ++column)
		for (std::size_t row = 0; row < 3; ++row)
		{
			linear_[column * 3 + row] = from.values[column * 4 + row];
			linear_[9 + column * 3 + row] = to.values[column * 4 + row];
		}
	if (ExtraStorageBytes(from, to))
	{
		auto extra = std::make_shared<std::array<double, 14>>();
		for (std::size_t i = 0; i < 7; ++i)
		{
			(*extra)[i] = from.values[MatrixExtraIndices[i]];
			(*extra)[7 + i] = to.values[MatrixExtraIndices[i]];
		}
		extra_ = std::move(extra);
	}
}

std::size_t MatrixSegment::ExtraStorageBytes() const noexcept
{
	return extra_ ? sizeof(*extra_) : 0;
}

Matrix MatrixSegment::Expand(std::size_t endpoint) const noexcept
{
	Matrix result;
	for (std::size_t column = 0; column < 3; ++column)
		for (std::size_t row = 0; row < 3; ++row)
			result.values[column * 4 + row] = linear_[endpoint * 9 + column * 3 + row];
	if (extra_)
	{
		for (std::size_t i = 0; i < 7; ++i) result.values[MatrixExtraIndices[i]] = (*extra_)[endpoint * 7 + i];
	}
	return result;
}

Matrix MatrixSegment::From() const noexcept { return Expand(0); }
Matrix MatrixSegment::To() const noexcept { return Expand(1); }

std::vector<Index> HierarchyOrder(const Asset &asset, const Limits &limits)
{
	Require(asset.nodes.size() <= limits.elements, "Node count exceeds limit");
	std::vector<Index> order;
	std::vector<Index> path;
	std::vector<Index> depths(asset.nodes.size());
	std::vector<std::uint8_t> state(asset.nodes.size());
	order.reserve(asset.nodes.size());
	for (Index node = 0; node < asset.nodes.size(); ++node)
	{
		if (state[node] == 2)
		{
			continue;
		}
		path.clear();
		Index current = node;
		while (current != NoIndex && state[current] != 2)
		{
			Require(state[current] != 1, "Node hierarchy contains a cycle");
			state[current] = 1;
			path.push_back(current);
			current = asset.nodes[current].parent;
			Require(current == NoIndex || current < asset.nodes.size(), "Node parent is out of range");
			Require(path.size() <= limits.hierarchyDepth, "Node hierarchy exceeds depth budget");
		}
		Index depth = current == NoIndex ? 0 : depths[current];
		for (auto it = path.rbegin(); it != path.rend(); ++it)
		{
			Require(++depth <= limits.hierarchyDepth, "Node hierarchy exceeds depth budget");
			depths[*it] = depth;
			state[*it] = 2;
			order.push_back(*it);
		}
	}
	return order;
}

void Validate(const Asset &asset, const Limits &limits)
{
	BudgetCheck budget(limits);
	budget(asset);
	Require(asset.kind == AssetKind::Model || asset.kind == AssetKind::Stage, "Unknown asset kind");
	const Asset *rig = asset.skeleton ? &asset.skeleton->Data() : nullptr;
	if (rig)
	{
		budget.AnimationView(asset.animations);
		Require(asset.kind == AssetKind::Model && rig->kind == AssetKind::Model && !rig->skeleton && rig->skeletonPath.empty() && rig->meshes.empty(),
			"Invalid external skeleton owner");
		Require(asset.skeletonReferences.empty(), "Bound SMD contains SMB-owned composition references");
		Require(asset.nodes.size() >= rig->nodes.size(), "Bound model is missing skeleton nodes");
		for (std::size_t i = 0; i < rig->nodes.size(); ++i)
		{
			const auto &a = asset.nodes[i];
			const auto &b = rig->nodes[i];
			Require(!b.name.empty() && asset.skeleton->FindNode(b.name) == i,
				"SMB node names must identify distinct bones");
			Require(a.name == b.name && a.parent == b.parent && a.local.values == b.local.values &&
				a.inverseBind.values == b.inverseBind.values && a.joint == b.joint,
				"Bound model changed an SMB-owned node");
		}
		Require(asset.animations.size() == std::max(rig->animations.size(), asset.localAnimations.size()),
			"Bound animation view differs from its sources");
		Require(asset.sourceMotionRanges.size() == rig->sourceMotionRanges.size(), "Bound motion ranges differ from the SMB");
		for (std::size_t i = 0; i < asset.sourceMotionRanges.size(); ++i)
			Require(asset.sourceMotionRanges[i].x == rig->sourceMotionRanges[i].x &&
				asset.sourceMotionRanges[i].y == rig->sourceMotionRanges[i].y, "Bound motion ranges differ from the SMB");
	}
	else Require(asset.skeletonPath.empty() && asset.localAnimations.empty(), "Unresolved skeleton dependency");
	if (!asset.authoredBounds.empty)
	{
		const auto &low = asset.authoredBounds.minimum;
		const auto &high = asset.authoredBounds.maximum;
		Require(low.x <= high.x && low.y <= high.y && low.z <= high.z, "Inverted authored bounds");
	}
	HierarchyOrder(asset, limits);
	Require(asset.skeletonReferences.empty() || asset.skeletonReferences.size() == asset.nodes.size(),
		"Skeleton reference count differs from nodes");
	for (const auto &reference : asset.skeletonReferences)
	{
		Require(reference.motionEnd >= 0, "Negative skeleton source duration");
		Require(reference.world(3, 0) == 0 && reference.world(3, 1) == 0 && reference.world(3, 2) == 0 && reference.world(3, 3) == 1,
			"Skeleton reference world transform must be affine");
	}
	for (const auto &node : asset.nodes)
	{
		Require(node.local(3, 0) == 0 && node.local(3, 1) == 0 && node.local(3, 2) == 0 && node.local(3, 3) == 1, "Node matrix must be affine");
	}
	for (const auto &texture : asset.textures)
	{
		Require(texture.colorSpace <= ColorSpace::Srgb, "Unknown texture color space");
	}
	for (const auto &material : asset.materials)
	{
		Require(material.model <= MaterialModel::Unlit && material.blend <= BlendMode::InverseShadow, "Unknown material model or blend mode");
		Require(material.roughness >= 0 && material.roughness <= 1 && material.metallic >= 0 && material.metallic <= 1, "Invalid PBR material parameters");
		Require(material.alphaCutoff >= 0 && material.alphaCutoff <= 1, "Invalid alpha cutoff");
		Require(material.alphaMode <= AlphaMode::Blend && material.occlusionStrength >= 0 && material.occlusionStrength <= 1, "Invalid PBR material parameters");
		Require(material.animationTextures.empty() || material.textureFrameSeconds > 0, "Invalid texture animation rate");
		for (const auto &binding : material.textures)
		{
			Require(binding.texture < asset.textures.size() && binding.semantic <= TextureSemantic::Layer && binding.channel < 4, "Invalid texture binding");
		}
		for (const auto texture : material.animationTextures)
		{
			Require(texture < asset.textures.size(), "Invalid animated texture index");
		}
	}
	for (const auto &mesh : asset.meshes)
	{
		const auto count = mesh.positions.size();
		Require(mesh.node == NoIndex || mesh.node < asset.nodes.size(), "Mesh node is out of range");
		Require(mesh.normals.empty() || mesh.normals.size() == count, "Normal stream length differs from positions");
		Require(mesh.tangents.empty() || mesh.tangents.size() == count, "Tangent stream length differs from positions");
		Require(mesh.colors.empty() || mesh.colors.size() == count, "Color stream length differs from positions");
		Require(mesh.skin.empty() || mesh.skin.size() == count, "Skin stream length differs from positions");
		Require(mesh.vertexLighting <= VertexLighting::PristonEndpoint, "Unknown vertex lighting mode");
		Require(mesh.vertexLighting == VertexLighting::Color ? mesh.lightingVectors.empty() :
			mesh.lightingVectors.size() == count, "Authored lighting stream differs from its mode or positions");
		Require(mesh.indices.size() % 3 == 0, "Triangle index stream is not divisible by three");
		Require(mesh.collisionNormals.empty() || mesh.collisionNormals.size() == mesh.indices.size() / 3,
			"Collision normal stream length differs from triangles");
		for (const auto &uv : mesh.uvSets)
		{
			Require(uv.size() == count, "UV stream length differs from positions");
		}
		for (const auto index : mesh.indices)
		{
			Require(index < count, "Vertex index is out of range");
		}
		Index nextIndex = 0;
		for (const auto &primitive : mesh.primitives)
		{
			Require(primitive.firstIndex == nextIndex && primitive.indexCount % 3 == 0
				&& Range(primitive.firstIndex, primitive.indexCount, mesh.indices.size()), "Primitives must partition the triangle stream");
			nextIndex += primitive.indexCount;
			Require(primitive.material == NoIndex || primitive.material < asset.materials.size(), "Primitive material is out of range");
			if (primitive.material != NoIndex)
			{
				for (const auto &binding : asset.materials[primitive.material].textures)
				{
					Require(binding.uvSet < mesh.uvSets.size(), "Material refers to a missing UV set");
				}
			}
		}
		Require(nextIndex == mesh.indices.size(), "Primitives do not cover the index stream");
		for (const auto &influence : mesh.influences)
		{
			Require(influence.joint < asset.nodes.size() && asset.nodes[influence.joint].joint, "Skin influence refers to a missing joint");
			Require(influence.weight >= 0, "Skin influence has a negative weight");
		}
		for (const auto &range : mesh.skin)
		{
			Require(range.count > 0 && Range(range.first, range.count, mesh.influences.size()), "Invalid skin influence range");
			double sum = 0;
			for (Index i = range.first; i < range.first + range.count; ++i)
			{
				sum += mesh.influences[i].weight;
			}
			Require(std::abs(sum - 1) <= 1e-6, "Skin weights must sum to one");
		}
	}
	for (std::size_t clipIndex = 0; clipIndex < asset.animations.size(); ++clipIndex)
	{
		const auto &clip = asset.animations[clipIndex];
		const AnimationClip *shared = rig && clipIndex < rig->animations.size() ? &rig->animations[clipIndex] : nullptr;
		const AnimationClip *local = rig && clipIndex < asset.localAnimations.size() ? &asset.localAnimations[clipIndex] : nullptr;
		const auto sharedTracks = shared ? shared->tracks.size() : 0;
		if (rig)
		{
			Require(clip.name == (shared ? shared->name : local->name) &&
				clip.duration == std::max(shared ? shared->duration : 0, local ? local->duration : 0) &&
				clip.tracks.size() == sharedTracks + (local ? local->tracks.size() : 0),
				"Bound clip differs from its SMB and local tracks");
			const auto sharedEvents = shared ? shared->events.size() : 0;
			Require(clip.events.size() == sharedEvents + (local ? local->events.size() : 0), "Bound clip events differ from their sources");
			for (std::size_t i = 0; i < clip.events.size(); ++i)
			{
				const auto &source = i < sharedEvents ? shared->events[i] : local->events[i - sharedEvents];
				const auto &event = clip.events[i];
				Require(event.time == source.time && event.name == source.name && event.payload == source.payload,
					"Bound clip event changed");
			}
		}
		Require(clip.duration >= 0, "Animation has a negative duration");
		for (std::size_t trackIndex = 0; trackIndex < clip.tracks.size(); ++trackIndex)
		{
			const auto &entry = clip.tracks[trackIndex];
			if (trackIndex < sharedTracks)
			{
				Require(entry == shared->tracks[trackIndex], "Bound model changed an SMB-owned track");
				continue; // Immutable channel data was validated by the SMB Model.
			}
			if (rig) Require(entry == local->tracks[trackIndex - sharedTracks] && entry->node >= rig->nodes.size(),
				"SMD local track addresses an external bone");
			const auto &track = *entry;
			Require(track.node < asset.nodes.size(), "Animation track refers to a missing node");
			Require(track.start >= 0 && track.end >= track.start && track.end <= clip.duration, "Invalid animation track interval");
			CheckKeys(track.translations, clip.duration);
			CheckKeys(track.scales, clip.duration);
			CheckKeys(track.rotations, clip.duration);
			Require(track.translationInterpolation <= Interpolation::CubicSpline && track.rotationInterpolation <= Interpolation::CubicSpline
				&& track.scaleInterpolation <= Interpolation::CubicSpline, "Unknown animation interpolation");
			Normalize(track.rest.rotation);
			for (const auto &key : track.rotations)
			{
				Normalize(key.value);
			}
			double previous = -std::numeric_limits<double>::infinity();
			for (const auto &segment : track.matrixRotations)
			{
				Require(segment.start >= previous && segment.end > segment.start && segment.end <= clip.duration, "Invalid affine animation interval");
				Require(segment.interpolation <= Interpolation::SineSquared, "Unknown interpolation mode");
				previous = segment.end;
			}
		}
		for (const auto &event : clip.events)
		{
			Require(event.time >= 0 && event.time <= clip.duration, "Animation event outside clip duration");
		}
	}
	for (const auto &camera : asset.cameras)
	{
		Perspective(camera.verticalFov, 1, camera.nearPlane, camera.farPlane);
	}
}

void GenerateNormals(Mesh &mesh)
{
	mesh.normals.assign(mesh.positions.size(), {});
	if (mesh.indices.size() % 3 != 0)
	{
		throw Error("Cannot generate normals from an invalid triangle stream");
	}
	for (std::size_t i = 0; i < mesh.indices.size(); i += 3)
	{
		const Index a = mesh.indices[i];
		const Index b = mesh.indices[i + 1];
		const Index c = mesh.indices[i + 2];
		Require(a < mesh.positions.size() && b < mesh.positions.size() && c < mesh.positions.size(), "Normal generation index out of range");
		const Vec3 normal = Cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]);
		mesh.normals[a] = mesh.normals[a] + normal;
		mesh.normals[b] = mesh.normals[b] + normal;
		mesh.normals[c] = mesh.normals[c] + normal;
	}
	for (auto &normal : mesh.normals)
	{
		normal = Normalize(normal);
	}
}

void GenerateTangents(Mesh &mesh, Index uvSet)
{
	Require(uvSet < mesh.uvSets.size() && mesh.uvSets[uvSet].size() == mesh.positions.size(), "Tangent generation requires a complete UV stream");
	if (mesh.normals.empty())
	{
		GenerateNormals(mesh);
	}
	Require(mesh.normals.size() == mesh.positions.size() && mesh.indices.size() % 3 == 0, "Invalid mesh for tangent generation");
	std::vector<Vec3> tangents(mesh.positions.size());
	std::vector<Vec3> bitangents(mesh.positions.size());
	const auto &uv = mesh.uvSets[uvSet];
	for (std::size_t i = 0; i < mesh.indices.size(); i += 3)
	{
		const Index a = mesh.indices[i];
		const Index b = mesh.indices[i + 1];
		const Index c = mesh.indices[i + 2];
		Require(a < mesh.positions.size() && b < mesh.positions.size() && c < mesh.positions.size(), "Tangent generation index out of range");
		const Vec3 edge1 = mesh.positions[b] - mesh.positions[a];
		const Vec3 edge2 = mesh.positions[c] - mesh.positions[a];
		const Vec2 d1 = {uv[b].x - uv[a].x, uv[b].y - uv[a].y};
		const Vec2 d2 = {uv[c].x - uv[a].x, uv[c].y - uv[a].y};
		const double determinant = d1.x * d2.y - d1.y * d2.x;
		if (std::abs(determinant) < 1e-20)
		{
			continue;
		}
		const Vec3 tangent = (edge1 * d2.y - edge2 * d1.y) * (1 / determinant);
		const Vec3 bitangent = (edge2 * d1.x - edge1 * d2.x) * (1 / determinant);
		for (const Index vertex : {a, b, c})
		{
			tangents[vertex] = tangents[vertex] + tangent;
			bitangents[vertex] = bitangents[vertex] + bitangent;
		}
	}
	mesh.tangents.resize(mesh.positions.size());
	for (std::size_t i = 0; i < mesh.positions.size(); ++i)
	{
		const Vec3 normal = mesh.normals[i];
		Vec3 tangent = Normalize(tangents[i] - normal * Dot(normal, tangents[i]));
		if (Dot(tangent, tangent) < 0.5)
		{
			const Vec3 axis = std::abs(normal.x) < 0.9 ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
			tangent = Normalize(Cross(axis, normal));
		}
		const double handedness = Dot(Cross(normal, tangent), bitangents[i]) < 0 ? -1 : 1;
		mesh.tangents[i] = {tangent.x, tangent.y, tangent.z, handedness};
	}
}
}
