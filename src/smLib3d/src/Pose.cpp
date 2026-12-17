#include <smLib3d/Library.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include "ImportSupport.h"

namespace smLib3d
{
namespace
{
void ValidateRootTransform(const Matrix &transform)
{
	for (const auto value : transform.values)
	{
		if (!std::isfinite(value))
		{
			throw Error("Root transform contains a non-finite value");
		}
	}
	if (transform(3, 0) != 0 || transform(3, 1) != 0 || transform(3, 2) != 0 || transform(3, 3) != 1)
	{
		throw Error("Root transform must be affine");
	}
}

Vec3 Sample(const std::vector<VectorKey> &keys, const std::vector<VectorTangents> &tangents, double time, Vec3 fallback,
	bool quantized, bool clampBeforeFirst, Interpolation mode)
{
	if (keys.empty())
	{
		return fallback;
	}
	const auto next = std::upper_bound(keys.begin(), keys.end(), time, [](double value, const VectorKey &key)
	{
		return value < key.time;
	});
	if (next == keys.begin())
	{
		return clampBeforeFirst ? next->value : fallback;
	}
	if (next == keys.end())
	{
		return keys.back().value;
	}
	const auto &previous = *(next - 1);
	if (mode == Interpolation::Step)
	{
		return previous.value;
	}
	double alpha = (time - previous.time) / (next->time - previous.time);
	if (mode == Interpolation::CubicSpline)
	{
		const double square = alpha * alpha;
		const double cube = square * alpha;
		const double interval = next->time - previous.time;
		const auto index = static_cast<std::size_t>(next - keys.begin());
		const Vec3 out = tangents.empty() ? Vec3{} : tangents[index - 1].out;
		const Vec3 in = tangents.empty() ? Vec3{} : tangents[index].in;
		return previous.value * (2 * cube - 3 * square + 1) + out * ((cube - 2 * square + alpha) * interval)
			+ next->value * (-2 * cube + 3 * square) + in * ((cube - square) * interval);
	}
	if (quantized)
	{
		double scaled = alpha * 256;
		// Source ticks become fractional seconds in the native asset. Division
		// can put an exact Q8 boundary just below its integer (e.g. 720/1920).
		// Snap only within the rounding uncertainty of those time operands.
		const double nearest = std::round(scaled);
		const double uncertainty = std::numeric_limits<double>::epsilon() * 512 *
			(std::abs(time) + std::abs(previous.time) + std::abs(next->time)) / (next->time - previous.time);
		if (std::abs(scaled - nearest) <= uncertainty) scaled = nearest;
		alpha = std::floor(scaled) / 256;
	}
	Vec3 value = previous.value + (next->value - previous.value) * alpha;
	if (quantized)
	{
		value = {std::floor(value.x * 256) / 256, std::floor(value.y * 256) / 256, std::floor(value.z * 256) / 256};
	}
	return value;
}

Quaternion Sample(const std::vector<RotationKey> &keys, const std::vector<RotationTangents> &tangents, double time,
	Quaternion fallback, Interpolation mode, const std::vector<Quaternion> *normalized = nullptr)
{
	if (keys.empty())
	{
		return fallback;
	}
	const auto next = std::upper_bound(keys.begin(), keys.end(), time, [](double value, const RotationKey &key)
	{
		return value < key.time;
	});
	if (next == keys.begin())
	{
		return next->value;
	}
	if (next == keys.end())
	{
		return keys.back().value;
	}
	const auto &previous = *(next - 1);
	if (mode == Interpolation::Step)
	{
		return previous.value;
	}
	if (mode == Interpolation::CubicSpline)
	{
		const double interval = next->time - previous.time;
		const double alpha = (time - previous.time) / interval;
		const double square = alpha * alpha;
		const double cube = square * alpha;
		const double a = 2 * cube - 3 * square + 1;
		const double b = (cube - 2 * square + alpha) * interval;
		const double c = -2 * cube + 3 * square;
		const double d = (cube - square) * interval;
		const auto index = static_cast<std::size_t>(next - keys.begin());
		const Vec4 out = tangents.empty() ? Vec4{} : tangents[index - 1].out;
		const Vec4 in = tangents.empty() ? Vec4{} : tangents[index].in;
		return Normalize(Quaternion{
			previous.value.x * a + out.x * b + next->value.x * c + in.x * d,
			previous.value.y * a + out.y * b + next->value.y * c + in.y * d,
			previous.value.z * a + out.z * b + next->value.z * c + in.z * d,
			previous.value.w * a + out.w * b + next->value.w * c + in.w * d});
	}
	const double amount = (time - previous.time) / (next->time - previous.time);
	if (normalized)
	{
		const auto index = static_cast<std::size_t>(next - keys.begin());
		return SlerpNormalized((*normalized)[index - 1], (*normalized)[index], amount);
	}
	return Slerp(previous.value, next->value, amount);
}

std::uint64_t NextPoseRevision() noexcept
{
	static std::atomic<std::uint64_t> next{0};
	return next.fetch_add(1, std::memory_order_relaxed) + 1;
}

Matrix Sample(const std::vector<MatrixSegment> &segments, double time, Matrix fallback,
	std::optional<double> rotationEnd, PoseSegmentCursor *cursor = nullptr)
{
	std::size_t found;
	if (cursor && cursor->valid && cursor->index < segments.size() && !(time < segments[cursor->index].start) &&
		(cursor->index + 1 == segments.size() || time < segments[cursor->index + 1].start))
	{
		found = cursor->index;
	}
	else
	{
		const auto next = std::upper_bound(segments.begin(), segments.end(), time, [](double value, const MatrixSegment &segment)
		{
			return value < segment.start;
		});
		if (next == segments.begin())
		{
			return fallback;
		}
		found = static_cast<std::size_t>(next - segments.begin()) - 1;
		if (cursor)
		{
			cursor->index = found;
			cursor->valid = false;
		}
	}
	const auto &segment = segments[found];
	const Matrix from = segment.From();
	if (rotationEnd && segment.end > *rotationEnd)
	{
		return from;
	}
	double alpha = std::clamp((time - segment.start) / (segment.end - segment.start), 0.0, 1.0);
	if (segment.interpolation == Interpolation::Step)
	{
		alpha = 0;
	}
	else if (segment.interpolation == Interpolation::SineSquared)
	{
		const double sine = std::sin(alpha * Pi * 0.5);
		alpha = sine * sine;
	}
	if (cursor && !cursor->valid)
	{
		cursor->to = segment.To();
		cursor->valid = true;
	}
	const Matrix to = cursor ? cursor->to : segment.To();
	for (std::size_t i = 0; i < fallback.values.size(); ++i)
	{
		fallback.values[i] = from.values[i] + (to.values[i] - from.values[i]) * alpha;
	}
	return fallback;
}
}

Model::Model(Asset asset, const Limits &limits) : asset_(std::move(asset))
{
	Validate(asset_, limits);
	// Shading uses normals of the bind-pose geometry; the authored vectors stay
	// the classic vertex lighting's input (lightingVectors).
	for (auto &mesh : asset_.meshes)
		if (UsesRebuiltNormals(asset_, mesh)) RepairShadingNormals(mesh);
	order_ = HierarchyOrder(asset_, limits);
	names_.reserve(asset_.nodes.size());
	for (Index i = 0; i < asset_.nodes.size(); ++i)
	{
		names_.push_back({detail::Fold(asset_.nodes[i].name), i});
	}
	std::sort(names_.begin(), names_.end());
	normalizedRotations_.resize(asset_.animations.size());
	for (std::size_t clip = 0; clip < asset_.animations.size(); ++clip)
	{
		const auto &tracks = asset_.animations[clip].tracks;
		normalizedRotations_[clip].resize(tracks.size());
		for (std::size_t index = 0; index < tracks.size(); ++index)
		{
			const auto &track = *tracks[index];
			if (track.affineRotation || track.rotationInterpolation != Interpolation::Linear || track.rotations.empty())
				continue;
			auto &keys = normalizedRotations_[clip][index];
			keys.reserve(track.rotations.size());
			for (const auto &key : track.rotations)
			{
				const double length = std::hypot(std::hypot(key.value.x, key.value.y), std::hypot(key.value.z, key.value.w));
				if (!std::isfinite(length) || length < 1e-30)
				{
					keys.clear();
					break;
				}
				keys.push_back(Normalize(key.value));
			}
		}
	}
}

const std::vector<Quaternion> *Model::NormalizedRotations(Index clip, std::size_t track) const noexcept
{
	if (clip >= normalizedRotations_.size() || track >= normalizedRotations_[clip].size())
		return nullptr;
	const auto &keys = normalizedRotations_[clip][track];
	return keys.empty() ? nullptr : &keys;
}

const Asset &Model::Data() const noexcept
{
	return asset_;
}

const std::vector<Index> &Model::Order() const noexcept
{
	return order_;
}

Index Model::FindNode(std::string_view name) const
{
	const auto folded = detail::Fold(std::string(name));
	const auto found = std::lower_bound(names_.begin(), names_.end(), folded, [](const auto &entry, const std::string &value)
	{
		return entry.first < value;
	});
	return found != names_.end() && found->first == folded ? found->second : NoIndex;
}

Index Model::FindMaterialByTexture(std::string_view path) const
{
	if (path.empty()) return NoIndex;
	const auto folded = detail::Fold(std::string(path));
	const auto matches = [&](Index index) {
		const auto &texture = asset_.textures[index];
		return detail::Fold(texture.sourcePath.empty() ? texture.path : texture.sourcePath) == folded;
	};
	for (Index index = 0; index < asset_.materials.size(); ++index)
	{
		const auto &material = asset_.materials[index];
		if (!material.enabled) continue;
		for (const auto &binding : material.textures)
			if (matches(binding.texture)) return index;
		for (const auto texture : material.animationTextures)
			if (matches(texture)) return index;
	}
	return NoIndex;
}

Pose::Pose(std::shared_ptr<const Model> model) : model_(std::move(model))
{
	if (!model_)
	{
		throw Error("Pose requires a model");
	}
	const auto count = model_->Data().nodes.size();
	local_.resize(count);
	world_.resize(count);
	palette_.resize(count);
	normalPalette_.resize(count);
	Evaluate(NoIndex, 0, false);
}

void Pose::Evaluate(Index clip, double seconds, bool loop, std::optional<double> rotationEnd)
{
	EvaluateLocal(clip, seconds, loop, rotationEnd);
	UpdateWorld();
}

void Pose::Evaluate(Index clip, double seconds, const Matrix &root, bool loop, std::optional<double> rotationEnd)
{
	ValidateRootTransform(root);
	EvaluateLocal(clip, seconds, loop, rotationEnd);
	rootTransform_ = root;
	UpdateWorld();
}

namespace
{
void ValidateSampleTime(double seconds, std::optional<double> rotationEnd)
{
	if (!std::isfinite(seconds))
	{
		throw Error("Animation time must be finite");
	}
	if (rotationEnd && (!std::isfinite(*rotationEnd) || *rotationEnd < 0))
	{
		throw Error("Rotation end must be finite and nonnegative");
	}
}

// The clip's time: wrapped when it loops, else clamped to its duration.
double ClipTime(const AnimationClip &animation, double seconds, bool loop)
{
	if (loop && animation.duration > 0)
	{
		seconds = std::fmod(seconds, animation.duration);
		if (seconds < 0)
		{
			seconds += animation.duration;
		}
	}
	else
	{
		seconds = std::clamp(seconds, 0.0, animation.duration);
	}
	return seconds;
}

bool TrackApplies(const NodeTrack &track, double seconds)
{
	return track.constant || !(seconds < track.start || seconds > track.end || (track.endExclusive && seconds == track.end));
}

// The local transform the track gives its node at that time.
Matrix SampleTrack(const NodeTrack &track, double seconds, std::optional<double> rotationEnd,
	PoseSegmentCursor *cursor = nullptr, const std::vector<Quaternion> *normalized = nullptr)
{
	Transform transform = track.rest;
	transform.translation = Sample(track.translations, track.translationTangents, seconds, transform.translation, false, track.clampBeforeFirstKey, track.translationInterpolation);
	transform.scale = Sample(track.scales, track.scaleTangents, seconds, transform.scale, track.quantizedScale, track.clampBeforeFirstKey, track.scaleInterpolation);
	if (track.affineRotation)
	{
		Matrix rotation = Sample(track.matrixRotations, seconds, track.restRotation, rotationEnd, cursor);
		const double scales[] = {transform.scale.x, transform.scale.y, transform.scale.z};
		for (std::size_t column = 0; column < 3; ++column)
		{
			for (std::size_t row = 0; row < 3; ++row)
			{
				rotation(row, column) *= scales[track.scaleBeforeRotation ? row : column];
			}
		}
		rotation(0, 3) = transform.translation.x;
		rotation(1, 3) = transform.translation.y;
		rotation(2, 3) = transform.translation.z;
		return rotation;
	}
	transform.rotation = Sample(track.rotations, track.rotationTangents, seconds, transform.rotation,
		track.rotationInterpolation, normalized);
	return Compose(transform);
}
}

void Pose::EvaluateLocal(Index clip, double seconds, bool loop, std::optional<double> rotationEnd)
{
	ValidateSampleTime(seconds, rotationEnd);
	const auto &asset = model_->Data();
	for (std::size_t i = 0; i < local_.size(); ++i)
	{
		local_[i] = asset.nodes[i].local;
	}
	if (clip != NoIndex)
	{
		if (clip >= asset.animations.size())
		{
			throw Error("Animation clip index out of range");
		}
		const auto &animation = asset.animations[clip];
		seconds = ClipTime(animation, seconds, loop);
		if (cursorClip_ != clip || cursors_.size() != animation.tracks.size())
		{
			cursors_.assign(animation.tracks.size(), {});
			cursorClip_ = clip;
		}
		for (std::size_t index = 0; index < animation.tracks.size(); ++index)
		{
			const auto &track = *animation.tracks[index];
			if (TrackApplies(track, seconds))
			{
				local_[track.node] = SampleTrack(track, seconds, rotationEnd, &cursors_[index],
					model_->NormalizedRotations(clip, index));
			}
		}
	}
}

Matrix Pose::EvaluateNodeWorld(const Model &model, Index node, Index clip, double seconds, const Matrix &root,
	bool loop, std::optional<double> rotationEnd)
{
	ValidateRootTransform(root);
	ValidateSampleTime(seconds, rotationEnd);
	const auto &asset = model.Data();
	if (node >= asset.nodes.size())
	{
		throw Error("Node index out of range");
	}
	// The chain from the node up to its root, and each member's local transform.
	thread_local std::vector<Index> chain;
	thread_local std::vector<Matrix> local;
	thread_local std::vector<std::size_t> position;
	chain.clear();
	for (Index current = node; current != NoIndex; current = asset.nodes[current].parent)
	{
		chain.push_back(current);
	}
	local.resize(chain.size());
	position.assign(asset.nodes.size(), chain.size());
	for (std::size_t index = 0; index < chain.size(); ++index)
	{
		local[index] = asset.nodes[chain[index]].local;
		position[chain[index]] = index;
	}
	if (clip != NoIndex)
	{
		if (clip >= asset.animations.size())
		{
			throw Error("Animation clip index out of range");
		}
		const auto &animation = asset.animations[clip];
		seconds = ClipTime(animation, seconds, loop);
		// The tracks in their order, as EvaluateLocal applies them: a later one of a node replaces an earlier one.
		for (std::size_t index = 0; index < animation.tracks.size(); ++index)
		{
			const auto &track = *animation.tracks[index];
			if (track.node < position.size() && position[track.node] < chain.size() && TrackApplies(track, seconds))
			{
				local[position[track.node]] = SampleTrack(track, seconds, rotationEnd, nullptr,
					model.NormalizedRotations(clip, index));
			}
		}
	}
	// From the root down, as UpdateWorld multiplies.
	Matrix world = Multiply(root, local.back());
	for (std::size_t index = chain.size() - 1; index-- > 0;)
	{
		world = Multiply(world, local[index]);
	}
	return world;
}

bool Pose::SameEvaluation(const Model &a, const Model &b)
{
	const auto &first = a.Data(), &second = b.Data();
	if (first.nodes.size() != second.nodes.size() || first.animations.size() != second.animations.size())
	{
		return false;
	}
	for (std::size_t index = 0; index < first.nodes.size(); ++index)
	{
		const auto &x = first.nodes[index], &y = second.nodes[index];
		if (x.parent != y.parent || x.local.values != y.local.values || x.inverseBind.values != y.inverseBind.values)
		{
			return false;
		}
	}
	for (std::size_t clip = 0; clip < first.animations.size(); ++clip)
	{
		const auto &x = first.animations[clip], &y = second.animations[clip];
		if (x.duration != y.duration || x.tracks != y.tracks)
		{
			return false;
		}
	}
	return a.Order() == b.Order();
}

void Pose::AdoptEvaluation(const Pose &other)
{
	if (other.local_.size() != local_.size())
	{
		throw Error("Adopted evaluation belongs to another skeleton");
	}
	local_ = other.local_;
	world_ = other.world_;
	palette_ = other.palette_;
	normalPaletteValid_ = other.normalPaletteValid_;
	if (normalPaletteValid_)
	{
		normalPalette_ = other.normalPalette_;
	}
	rootTransform_ = other.rootTransform_;
	revision_ = NextPoseRevision();
}

const std::vector<Matrix> &Pose::InverseSkinMatrices() const
{
	if (!normalPaletteValid_)
	{
		for (std::size_t node = 0; node < palette_.size(); ++node)
		{
			normalPalette_[node] = Inverse(palette_[node]).value_or(Matrix{});
		}
		normalPaletteValid_ = true;
	}
	return normalPalette_;
}

void Pose::UpdateWorld()
{
	const auto &asset = model_->Data();
	for (const auto nodeIndex : model_->Order())
	{
		const auto &node = asset.nodes[nodeIndex];
		world_[nodeIndex] = local_[nodeIndex];
		if (node.parent != NoIndex)
		{
			world_[nodeIndex] = Multiply(world_[node.parent], local_[nodeIndex]);
		}
		else
		{
			world_[nodeIndex] = Multiply(rootTransform_, local_[nodeIndex]);
		}
		palette_[nodeIndex] = Multiply(world_[nodeIndex], node.inverseBind);
	}
	normalPaletteValid_ = false;
	revision_ = NextPoseRevision();
}

void Pose::SetRootTransform(const Matrix &transform)
{
	ValidateRootTransform(transform);
	rootTransform_ = transform;
	UpdateWorld();
}

void Pose::SetNodeWorldTransform(Index node, const Matrix &transform)
{
	if (node >= local_.size()) throw Error("Node transform index out of range");
	for (const auto value : transform.values)
		if (!std::isfinite(value)) throw Error("Node transform must be finite");
	if (transform(3, 0) != 0 || transform(3, 1) != 0 || transform(3, 2) != 0 || transform(3, 3) != 1)
		throw Error("Node transform must be affine");
	const auto parent = model_->Data().nodes[node].parent;
	const auto inverse = Inverse(parent == NoIndex ? rootTransform_ : world_[parent]);
	if (!inverse) throw Error("Cannot constrain a node below a singular parent");
	local_[node] = Multiply(*inverse, transform);
	UpdateWorld();
}

void Pose::ApplyOverlay(const Pose &overlay, const std::vector<Index> &targetNodes, double weight)
{
	if (!std::isfinite(weight) || weight < 0 || weight > 1 || targetNodes.size() != overlay.local_.size())
	{
		throw Error("Invalid animation overlay mapping or weight");
	}
	for (Index source = 0; source < targetNodes.size(); ++source)
	{
		const Index target = targetNodes[source];
		if (target == NoIndex)
		{
			continue;
		}
		if (target >= local_.size())
		{
			throw Error("Animation overlay target is out of range");
		}
		for (std::size_t component = 0; component < 16; ++component)
		{
			local_[target].values[component] += (overlay.local_[source].values[component] - local_[target].values[component]) * weight;
		}
	}
	UpdateWorld();
}

void Pose::Blend(const Pose &other, double amount)
{
	if (model_.get() != other.model_.get() || !std::isfinite(amount) || amount < 0 || amount > 1)
	{
		throw Error("Pose blend requires the same model and a weight in [0, 1]");
	}
	// Affine crossfade preserves imported nonorthonormal source animation.
	// Evaluate produces ordinary quaternion interpolation for authored TRS tracks.
	for (std::size_t node = 0; node < local_.size(); ++node)
	{
		for (std::size_t component = 0; component < 16; ++component)
		{
			local_[node].values[component] += (other.local_[node].values[component] - local_[node].values[component]) * amount;
		}
	}
	UpdateWorld();
}

const std::vector<Matrix> &Pose::World() const noexcept
{
	return world_;
}

void Pose::Skin(Index meshIndex, std::vector<Vec3> &positions, std::vector<Vec3> *normals,
	std::vector<Vec4> *tangents, std::vector<Vec3> *lightingVectors) const
{
	const auto &asset = model_->Data();
	if (meshIndex >= asset.meshes.size())
	{
		throw Error("Skin mesh index out of range");
	}
	const auto &mesh = asset.meshes[meshIndex];
	positions.resize(mesh.positions.size());
	const std::vector<Matrix> &inverses = InverseSkinMatrices();
	if (normals != nullptr)
	{
		normals->resize(mesh.normals.size());
	}
	if (tangents != nullptr)
	{
		tangents->resize(mesh.tangents.size());
	}
	if (lightingVectors != nullptr)
	{
		lightingVectors->resize(mesh.lightingVectors.size());
	}
	const Matrix rigid = mesh.node == NoIndex ? rootTransform_ : world_[mesh.node];
	const Matrix rigidInverse = Inverse(rigid).value_or(Matrix{});
	for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex)
	{
		Vec3 position;
		Vec3 normal;
		Vec3 tangent;
		Vec3 lighting;
		const bool deformLighting = lightingVectors != nullptr && !mesh.lightingVectors.empty() &&
			mesh.vertexLighting == VertexLighting::PristonEndpoint;
		Vec3 linear[3]{};
		const bool hasTangent = tangents != nullptr && !mesh.tangents.empty();
		const bool hasNormal = (normals != nullptr || hasTangent) && !mesh.normals.empty();
		const auto addTangent = [&](const Matrix &matrix, double weight)
		{
			const auto &source = mesh.tangents[vertex];
			tangent = tangent + TransformVector(matrix, {source.x, source.y, source.z}) * weight;
			for (std::size_t column = 0; column < 3; ++column)
				linear[column] = linear[column] + Vec3{matrix(0, column), matrix(1, column), matrix(2, column)} * weight;
		};
		if (mesh.skin.empty())
		{
			position = TransformPoint(rigid, mesh.positions[vertex]);
			if (deformLighting)
				lighting = TransformVector(rigid, mesh.lightingVectors[vertex]);
			if (hasNormal)
			{
				normal = TransformNormal(rigidInverse, mesh.normals[vertex]);
			}
			if (hasTangent)
				addTangent(rigid, 1);
		}
		else
		{
			const auto &range = mesh.skin[vertex];
			for (Index i = range.first; i < range.first + range.count; ++i)
			{
				const auto &influence = mesh.influences[i];
				position = position + TransformPoint(palette_[influence.joint], mesh.positions[vertex]) * influence.weight;
				if (deformLighting)
					lighting = lighting + TransformVector(palette_[influence.joint], mesh.lightingVectors[vertex]) * influence.weight;
				if (hasNormal)
				{
					normal = normal + TransformNormal(inverses[influence.joint], mesh.normals[vertex]) * influence.weight;
				}
				if (hasTangent)
					addTangent(palette_[influence.joint], influence.weight);
			}
		}
		positions[vertex] = position + asset.origin;
		if (lightingVectors != nullptr && !mesh.lightingVectors.empty())
			(*lightingVectors)[vertex] = deformLighting ? lighting :
				TransformVector(rootTransform_, mesh.lightingVectors[vertex]);
		if (hasNormal)
		{
			normal = Normalize(normal);
			if (normals != nullptr)
				(*normals)[vertex] = normal;
		}
		if (hasTangent)
		{
			tangent = Normalize(tangent - normal * Dot(normal, tangent));
			const double determinant = Dot(linear[0], Cross(linear[1], linear[2]));
			const double handedness = mesh.tangents[vertex].w * (determinant < 0 ? -1 : 1);
			(*tangents)[vertex] = {tangent.x, tangent.y, tangent.z, handedness};
		}
	}
}
}
