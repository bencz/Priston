#include <smLib3d/Library.h>
#include "Schema.h"
#include "ImportSupport.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <unordered_map>

namespace smLib3d
{
namespace
{
constexpr std::size_t MatrixExtraIndices[] = {3, 7, 11, 12, 13, 14, 15};

bool SameBits(double a, double b)
{
	return std::memcmp(&a, &b, sizeof(double)) == 0;
}

// The end of a Priston source rotation: the source quaternion's matrix times
// the start matrix, kept as a float smFMATRIX.
Matrix SourceProduct(const Matrix &from, const Quaternion &delta)
{
	auto result = Multiply(detail::SourceQuaternion(delta.x, delta.y, delta.z, delta.w), from);
	for (auto &value : result.values) value = static_cast<float>(value);
	return result;
}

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
		// A source rotation is finite by construction; its end is not evaluated here.
		if (value.SourceDelta()) Require(std::isfinite(value.start) && std::isfinite(value.end), "Asset contains a non-finite number");
		else detail::Fields(*this, const_cast<MatrixSegment &>(value));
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

MatrixSegment::MatrixSegment(double start, double end, const Matrix &from, const Matrix &to, Interpolation interpolation)
	: start(start), end(end), interpolation(interpolation)
{
	auto complete = std::make_shared<std::array<double, 32>>();
	std::copy(from.values.begin(), from.values.end(), complete->begin());
	std::copy(to.values.begin(), to.values.end(), complete->begin() + 16);
	complete_ = std::move(complete);
}

MatrixSegment MatrixSegment::SourceRotation(double start, double end, const Matrix &from, const Quaternion &delta,
	Interpolation interpolation)
{
	// Single-precision, finite and bounded so that the end product is finite
	// without evaluating it: |q| <= 1e3 and |start| <= 1e6 keep it below 1e14.
	const auto single = [](double value, double bound) {
		return std::isfinite(value) && std::abs(value) <= bound && SameBits(static_cast<double>(static_cast<float>(value)), value);
	};
	bool exact = single(delta.x, 1e3) && single(delta.y, 1e3) && single(delta.z, 1e3) && single(delta.w, 1e3);
	for (const auto index : MatrixExtraIndices)
		exact = exact && SameBits(from.values[index], index == 15 ? 1.0 : 0.0);
	for (std::size_t column = 0; column < 3; ++column)
		for (std::size_t row = 0; row < 3; ++row) exact = exact && single(from.values[column * 4 + row], 1e6);
	MatrixSegment segment;
	segment.start = start;
	segment.end = end;
	segment.interpolation = interpolation;
	if (!exact)
	{
		return MatrixSegment(start, end, from, SourceProduct(from, delta), interpolation);
	}
	for (std::size_t column = 0; column < 3; ++column)
		for (std::size_t row = 0; row < 3; ++row)
			segment.source_[column * 3 + row] = static_cast<float>(from.values[column * 4 + row]);
	segment.source_[9] = static_cast<float>(delta.x);
	segment.source_[10] = static_cast<float>(delta.y);
	segment.source_[11] = static_cast<float>(delta.z);
	segment.source_[12] = static_cast<float>(delta.w);
	segment.isSource_ = true;
	return segment;
}

std::size_t MatrixSegment::ExtraStorageBytes() const noexcept
{
	return complete_ ? CompleteStorageBytes : 0;
}

std::optional<Quaternion> MatrixSegment::SourceDelta() const noexcept
{
	if (!isSource_) return std::nullopt;
	return Quaternion{source_[9], source_[10], source_[11], source_[12]};
}

Matrix MatrixSegment::From() const noexcept
{
	Matrix result;
	if (isSource_)
	{
		for (std::size_t column = 0; column < 3; ++column)
			for (std::size_t row = 0; row < 3; ++row) result.values[column * 4 + row] = source_[column * 3 + row];
	}
	else if (complete_)
	{
		std::copy(complete_->begin(), complete_->begin() + 16, result.values.begin());
	}
	return result;
}

Matrix MatrixSegment::To() const noexcept
{
	if (isSource_)
	{
		return SourceProduct(From(), *SourceDelta());
	}
	Matrix result;
	if (complete_) std::copy(complete_->begin() + 16, complete_->end(), result.values.begin());
	return result;
}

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
	for (const auto &light : asset.lights)
	{
		Require(std::isfinite(light.radius) && light.radius >= 0, "Light radius must be finite and not negative");
	}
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
		const auto &layers = material.layers;
		const auto unit = [](double value) { return std::isfinite(value) && value >= 0 && value <= 1; };
		const auto color = [&](const Vec3 &value) { return unit(value.x) && unit(value.y) && unit(value.z); };
		Require(unit(layers.clearcoat) && unit(layers.clearcoatRoughness) && std::isfinite(layers.clearcoatNormalScale) &&
			color(layers.sheenColor) &&
			unit(layers.sheenRoughness) && unit(layers.diffuseTransmission) && color(layers.diffuseTransmissionColor) &&
			color(layers.subsurface), "Invalid material layer parameters");
		const TextureBinding *height = nullptr;
		for (const auto &binding : material.textures)
		{
			Require(binding.texture < asset.textures.size() && binding.semantic <= TextureSemantic::DiffuseTransmissionColor &&
				binding.channel < 4, "Invalid texture binding");
			Require(binding.semantic < TextureSemantic::Clearcoat || material.model == MaterialModel::MetallicRoughness,
				"Material layer maps require a physically based material");
			if (binding.semantic == TextureSemantic::Height)
			{
				Require(!height, "Material has more than one height map");
				height = &binding;
			}
		}
		Require(std::isfinite(material.heightScale) && material.heightScale >= 0 && material.heightScale <= 0.5, "Invalid height map depth");
		if (material.heightScale > 0)
		{
			Require(height && material.model != MaterialModel::Priston, "Parallax depth requires a height map on a physically based material");
			// Parallax moves every map read through the height map's coordinates.
			for (const auto &binding : material.textures)
				Require(binding.semantic == TextureSemantic::Lightmap || binding.uvSet != height->uvSet ||
					(binding.offset.x == height->offset.x && binding.offset.y == height->offset.y &&
					binding.scale.x == height->scale.x && binding.scale.y == height->scale.y && binding.rotation == height->rotation),
					"Maps sharing the height map's UV set must share its texture transform");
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
			Require((track.translationTangents.empty() || track.translationTangents.size() == track.translations.size()) &&
				(track.rotationTangents.empty() || track.rotationTangents.size() == track.rotations.size()) &&
				(track.scaleTangents.empty() || track.scaleTangents.size() == track.scales.size()),
				"Spline tangents differ in count from their keys");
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

void RepairShadingNormals(Mesh &mesh, double weld)
{
	Require(mesh.indices.size() % 3 == 0 && mesh.normals.size() == mesh.positions.size(),
		"Shading normals need a triangle stream with a normal per vertex");
	for (const auto index : mesh.indices)
		Require(index < mesh.positions.size(), "Shading normal index out of range");
	const auto key = [weld](Vec3 p) {
		std::uint64_t hash = 14695981039346656037ull;
		for (const double value : {p.x, p.y, p.z})
			hash = (hash ^ static_cast<std::uint64_t>(std::llround(value / weld))) * 1099511628211ull;
		return hash;
	};
	// The area-weighted normal of every triangle at a position (within weld).
	std::unordered_map<std::uint64_t, Vec3> smooth;
	smooth.reserve(mesh.positions.size());
	double agreement = 0;
	std::vector<Vec3> areas(mesh.indices.size() / 3);
	for (std::size_t face = 0; face < areas.size(); ++face)
	{
		const Index a = mesh.indices[face * 3], b = mesh.indices[face * 3 + 1], c = mesh.indices[face * 3 + 2];
		// Classic geometry winds clockwise around its outward normal (the
		// conversion mirrors an axis; collision planes, the other cross, point in).
		areas[face] = Cross(mesh.positions[c] - mesh.positions[a], mesh.positions[b] - mesh.positions[a]);
		for (const Index corner : {a, b, c}) agreement += Dot(areas[face], mesh.normals[corner]);
	}
	// A mirrored mesh winds the other way: its authored normals decide.
	for (std::size_t face = 0; face < areas.size(); ++face)
	{
		const Vec3 area = agreement < 0 ? areas[face] * -1.0 : areas[face];
		for (unsigned corner = 0; corner < 3; ++corner)
		{
			const Vec3 position = mesh.positions[mesh.indices[face * 3 + corner]];
			smooth[key(position)] = smooth[key(position)] + area;
		}
	}
	for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex)
	{
		const auto found = smooth.find(key(mesh.positions[vertex]));
		if (found == smooth.end()) continue;
		const Vec3 surface = Normalize(found->second);
		if (Dot(surface, surface) > 0 && !(Dot(mesh.normals[vertex], surface) > 0))
			mesh.normals[vertex] = surface;
	}
}

bool UsesRebuiltNormals(const Asset &asset, const Mesh &mesh)
{
	return asset.kind == AssetKind::Model && mesh.tangents.empty() && !mesh.normals.empty() &&
		(mesh.vertexLighting == VertexLighting::PristonVector || mesh.vertexLighting == VertexLighting::PristonEndpoint);
}

bool HasPlaneShadingNormals(const Mesh &mesh)
{
	if (mesh.indices.empty() || mesh.normals.size() != mesh.positions.size() ||
		mesh.collisionNormals.size() * 3 != mesh.indices.size())
		return false;
	for (std::size_t k = 0; k < mesh.indices.size(); ++k)
	{
		const Vec3f plane = detail::StageShadingNormal(mesh.collisionNormals[k / 3]);
		const auto &normal = mesh.normals[mesh.indices[k]];
		if (normal.x != plane.x || normal.y != plane.y || normal.z != plane.z)
			return false;
	}
	return true;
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
}
