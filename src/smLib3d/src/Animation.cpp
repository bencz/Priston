#include "ImportSupport.h"
#include "Schema.h"
#include <cstring>
#include <map>
#include <type_traits>

namespace smLib3d
{
namespace
{
class TrackFingerprint
{
public:
	std::uint64_t value = 14695981039346656037ull;
	template<class... T> void operator()(const T &...fields) { (Add(fields), ...); }

private:
	template<class T> void Add(const std::vector<T> &values)
	{
		Add(static_cast<std::uint64_t>(values.size()));
		for (const auto &entry : values) Add(entry);
	}
	// A source rotation is identified by its start and quaternion; its end follows from them.
	void Add(const MatrixSegment &segment)
	{
		if (const auto delta = segment.SourceDelta())
		{
			Add(segment.start);
			Add(segment.end);
			Add(segment.interpolation);
			Add(segment.From());
			Add(*delta);
		}
		else detail::Fields(*this, const_cast<MatrixSegment &>(segment));
	}
	template<class T> void Add(const T &field)
	{
		if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
		{
			std::uint64_t bits;
			if constexpr (std::is_same_v<T, double>) std::memcpy(&bits, &field, sizeof(bits));
			else bits = static_cast<std::uint64_t>(field);
			value = (value ^ bits) * 1099511628211ull;
		}
		else detail::Fields(*this, const_cast<T &>(field));
	}
};

// Compare named fields, never padding or STL object representations. The hash
// only selects candidates; every match must preserve the complete track.
bool Same(double a, double b) { return std::memcmp(&a, &b, sizeof(double)) == 0; }
bool Same(const Vec3 &a, const Vec3 &b) { return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z); }
bool Same(const Vec4 &a, const Vec4 &b) { return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z) && Same(a.w, b.w); }
bool Same(const Quaternion &a, const Quaternion &b) { return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z) && Same(a.w, b.w); }
bool Same(const Matrix &a, const Matrix &b)
{
	return std::memcmp(a.values.data(), b.values.data(), a.values.size() * sizeof(double)) == 0;
}
bool Same(const VectorKey &a, const VectorKey &b)
{
	return Same(a.time, b.time) && Same(a.value, b.value);
}
bool Same(const RotationKey &a, const RotationKey &b)
{
	return Same(a.time, b.time) && Same(a.value, b.value);
}
bool Same(const VectorTangents &a, const VectorTangents &b)
{
	return Same(a.in, b.in) && Same(a.out, b.out);
}
bool Same(const RotationTangents &a, const RotationTangents &b)
{
	return Same(a.in, b.in) && Same(a.out, b.out);
}
bool Same(const MatrixSegment &a, const MatrixSegment &b)
{
	if (!Same(a.start, b.start) || !Same(a.end, b.end) || a.interpolation != b.interpolation || !Same(a.From(), b.From()))
		return false;
	const auto x = a.SourceDelta(), y = b.SourceDelta();
	if (x && y) return Same(*x, *y);
	return Same(a.To(), b.To());
}
template<class T> bool Same(const std::vector<T> &a, const std::vector<T> &b)
{
	return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const T &x, const T &y) { return Same(x, y); });
}
bool Same(const NodeTrack &a, const NodeTrack &b)
{
	return a.node == b.node && Same(a.start, b.start) && Same(a.end, b.end) &&
		Same(a.rest.translation, b.rest.translation) && Same(a.rest.rotation, b.rest.rotation) && Same(a.rest.scale, b.rest.scale) &&
		Same(a.restRotation, b.restRotation) && a.affineRotation == b.affineRotation && a.quantizedScale == b.quantizedScale &&
		a.scaleBeforeRotation == b.scaleBeforeRotation && a.endExclusive == b.endExclusive && a.constant == b.constant &&
		a.clampBeforeFirstKey == b.clampBeforeFirstKey && a.translationInterpolation == b.translationInterpolation &&
		a.rotationInterpolation == b.rotationInterpolation && a.scaleInterpolation == b.scaleInterpolation &&
		Same(a.translations, b.translations) && Same(a.rotations, b.rotations) && Same(a.scales, b.scales) &&
		Same(a.translationTangents, b.translationTangents) && Same(a.rotationTangents, b.rotationTangents) &&
		Same(a.scaleTangents, b.scaleTangents) && Same(a.matrixRotations, b.matrixRotations);
}
}

void AnimationTrackCache::Share(Asset &asset)
{
	// Bound rigs already come from the caller's Model cache. Rehashing their
	// channels here would repeat work for every body/head using the same SMB.
	if (asset.skeleton) return;
	for (auto it = tracks_.begin(); it != tracks_.end();)
		if (it->second.expired()) it = tracks_.erase(it); else ++it;
	for (auto &clip : asset.animations)
		for (auto &track : clip.tracks)
		{
			detail::Require(static_cast<bool>(track), "Cannot share a null animation track");
			TrackFingerprint fingerprint;
			fingerprint(*track);
			const auto range = tracks_.equal_range(fingerprint.value);
			bool found = false;
			for (auto it = range.first; it != range.second; ++it)
				if (auto candidate = it->second.lock())
					if (candidate == track || Same(*candidate, *track))
					{
						track = std::move(candidate);
						found = true;
						break;
					}
			if (!found) tracks_.emplace(fingerprint.value, track);
		}
}

std::string detail::RepeatedNodeName(const std::string &name, std::size_t occurrence)
{
	return occurrence < 2 ? name : name + "#" + std::to_string(occurrence);
}

void detail::MakeRigNodeNamesUnique(Asset &asset)
{
	if (asset.kind != AssetKind::Model || !asset.meshes.empty()) return;
	std::unordered_map<std::string, std::size_t> taken;
	for (const auto &node : asset.nodes) ++taken[Fold(node.name)];
	std::unordered_map<std::string, std::size_t> seen;
	for (auto &node : asset.nodes)
	{
		if (node.name.empty() || ++seen[Fold(node.name)] < 2) continue;
		std::string renamed;
		for (auto occurrence = seen[Fold(node.name)];; ++occurrence)
		{
			renamed = RepeatedNodeName(node.name, occurrence);
			if (!taken.count(Fold(renamed))) break;
		}
		++taken[Fold(renamed)];
		node.name = std::move(renamed);
	}
}

void BindSkeleton(Asset &asset, std::shared_ptr<const Model> skeleton,
	const std::vector<std::string> &joints, const Limits &limits)
{
	detail::Require(skeleton && !skeleton->Data().skeleton && skeleton->Data().skeletonPath.empty(),
		"An external skeleton must be a standalone model");
	detail::Require(!asset.skeleton && asset.localAnimations.empty() && asset.kind == AssetKind::Model,
		"Cannot bind this asset to an external skeleton");
	const auto &rig = skeleton->Data();
	detail::Require(rig.kind == AssetKind::Model && rig.meshes.empty(), "An external skeleton must be a model without meshes");
	detail::Require(joints.size() <= rig.nodes.size() && joints.size() <= limits.elements,
		"Skeleton binding count exceeds limit");
	detail::Require(asset.nodes.size() <= limits.elements && rig.nodes.size() <= limits.elements - asset.nodes.size()
		&& rig.nodes.size() + asset.nodes.size() <= limits.allocationBytes / sizeof(Node), "Bound node count exceeds limit");
	std::vector<Index> palette;
	palette.reserve(joints.size());
	std::vector<bool> used(rig.nodes.size());
	for (const auto &name : joints)
	{
		detail::Require(!name.empty() && name.size() <= limits.stringBytes && name.find('\0') == std::string::npos,
			"Invalid skeleton binding name");
		auto node = skeleton->FindNode(name);
		detail::Require(node != NoIndex, "Skeleton is missing required node: " + name);
		for (std::size_t occurrence = 2; used[node]; ++occurrence)
		{
			node = skeleton->FindNode(detail::RepeatedNodeName(name, occurrence));
			detail::Require(node != NoIndex, "Skeleton binding contains a duplicate node: " + name);
		}
		used[node] = true;
		palette.push_back(node);
	}
	const auto localCount = asset.nodes.size();
	const auto remap = [&](Index node) {
		if (node == NoIndex) return node;
		if (node < palette.size()) return palette[node];
		detail::Require(node - palette.size() < localCount, "Skeleton binding index is out of range");
		return rig.nodes.size() + node - palette.size();
	};
	for (auto &node : asset.nodes) node.parent = remap(node.parent);
	for (auto &mesh : asset.meshes)
	{
		mesh.node = remap(mesh.node);
		for (auto &influence : mesh.influences) influence.joint = remap(influence.joint);
	}
	for (auto &clip : asset.animations)
		for (auto &entry : clip.tracks)
		{
			detail::Require(entry && entry->node >= palette.size(), "SMD contains an external bone animation track");
			const auto node = remap(entry->node);
			if (node != entry->node)
			{
				auto track = std::make_shared<NodeTrack>(*entry);
				track->node = node;
				entry = std::move(track);
			}
		}
	std::vector<Node> nodes = rig.nodes;
	nodes.reserve(rig.nodes.size() + localCount);
	for (auto &node : asset.nodes) nodes.push_back(std::move(node));
	asset.nodes = std::move(nodes);
	asset.localAnimations = std::move(asset.animations);
	detail::Require(std::max(rig.animations.size(), asset.localAnimations.size()) <= limits.elements,
		"Bound animation count exceeds limit");
	for (std::size_t i = 0; i < asset.localAnimations.size(); ++i)
	{
		const auto &local = asset.localAnimations[i];
		const auto sharedTracks = i < rig.animations.size() ? rig.animations[i].tracks.size() : 0;
		const auto sharedEvents = i < rig.animations.size() ? rig.animations[i].events.size() : 0;
		detail::Require(local.tracks.size() <= limits.elements && sharedTracks <= limits.elements - local.tracks.size() &&
			local.events.size() <= limits.elements && sharedEvents <= limits.elements - local.events.size(),
			"Bound animation storage exceeds limit");
	}
	asset.animations = rig.animations;
	asset.animations.resize(std::max(asset.animations.size(), asset.localAnimations.size()));
	for (std::size_t i = 0; i < asset.localAnimations.size(); ++i)
	{
		const auto &local = asset.localAnimations[i];
		auto &clip = asset.animations[i];
		if (i >= rig.animations.size()) clip.name = local.name;
		clip.duration = std::max(clip.duration, local.duration);
		clip.tracks.insert(clip.tracks.end(), local.tracks.begin(), local.tracks.end());
		clip.events.insert(clip.events.end(), local.events.begin(), local.events.end());
	}
	asset.sourceMotionRanges = rig.sourceMotionRanges;
	asset.skeleton = std::move(skeleton);
	Validate(asset, limits);
}

std::size_t BindSkeletonByName(Asset &asset, std::shared_ptr<const Model> skeleton, const Limits &limits)
{
	detail::Require(skeleton != nullptr, "An external skeleton is required");
	detail::Require(!asset.skeleton && asset.localAnimations.empty() && asset.kind == AssetKind::Model,
		"Cannot bind this asset to an external skeleton");
	const auto count = asset.nodes.size();
	std::vector<Index> rigNode(count);
	for (Index node = 0; node < count; ++node) rigNode[node] = skeleton->FindNode(asset.nodes[node].name);
	// Own nodes are the asset's nodes the rig does not name, then one bind node
	// per skin joint: a child of the rig joint holding the asset's inverse bind.
	// Parents stay asset indices until the palette is known.
	std::vector<Index> ownOf(count, NoIndex);
	std::vector<Node> own;
	for (Index node = 0; node < count; ++node)
		if (rigNode[node] == NoIndex)
		{
			ownOf[node] = own.size();
			own.push_back(asset.nodes[node]);
		}
	std::map<Index, Index> bindOf;
	for (const auto &mesh : asset.meshes)
		for (const auto &influence : mesh.influences)
		{
			const auto joint = influence.joint;
			detail::Require(joint < count && rigNode[joint] != NoIndex,
				"Skin joint '" + (joint < count ? asset.nodes[joint].name : std::string("?")) + "' is not in the external skeleton");
			if (bindOf.emplace(joint, own.size()).second)
			{
				Node bind;
				bind.name = asset.nodes[joint].name + "/bind";
				bind.parent = joint;
				bind.joint = true;
				bind.inverseBind = asset.nodes[joint].inverseBind;
				own.push_back(std::move(bind));
			}
		}
	// The palette lists the rig nodes the asset refers to, in first-use order.
	std::vector<std::string> palette;
	std::vector<Index> paletteOf(count, NoIndex);
	const auto use = [&](Index node) {
		if (node != NoIndex && rigNode[node] != NoIndex && paletteOf[node] == NoIndex)
		{
			paletteOf[node] = palette.size();
			palette.push_back(skeleton->Data().nodes[rigNode[node]].name);
		}
	};
	for (const auto &node : own) use(node.parent);
	for (const auto &mesh : asset.meshes) use(mesh.node);
	const auto target = [&](Index node) -> Index {
		if (node == NoIndex) return NoIndex;
		return rigNode[node] != NoIndex ? paletteOf[node] : palette.size() + ownOf[node];
	};
	for (auto &node : own) node.parent = target(node.parent);
	for (auto &mesh : asset.meshes)
	{
		mesh.node = target(mesh.node);
		for (auto &influence : mesh.influences) influence.joint = palette.size() + bindOf.at(influence.joint);
	}
	// The rig animates its own nodes; tracks the asset authored for them go.
	std::size_t dropped = 0;
	for (auto &clip : asset.animations)
	{
		std::vector<std::shared_ptr<const NodeTrack>> kept;
		for (const auto &entry : clip.tracks)
		{
			if (!entry || entry->node >= count || rigNode[entry->node] != NoIndex)
			{
				++dropped;
				continue;
			}
			auto track = std::make_shared<NodeTrack>(*entry);
			track->node = palette.size() + ownOf[entry->node];
			kept.push_back(std::move(track));
		}
		clip.tracks = std::move(kept);
	}
	asset.animations.erase(std::remove_if(asset.animations.begin(), asset.animations.end(),
		[](const AnimationClip &clip) { return clip.tracks.empty() && clip.events.empty(); }), asset.animations.end());
	asset.nodes = std::move(own);
	asset.sourceMotionRanges.clear();
	BindSkeleton(asset, std::move(skeleton), palette, limits);
	return dropped;
}

Index AnimatedTexture(const Material &material, double seconds)
{
	if (!std::isfinite(seconds) || seconds < 0)
	{
		throw Error("Texture animation time must be finite and nonnegative");
	}
	if (material.animationTextures.empty() || material.textureMode != 1)
	{
		return material.textures.empty() ? NoIndex : material.textures.front().texture;
	}
	Index frame = material.animationFrame;
	if (frame == NoIndex)
	{
		if (!(material.textureFrameSeconds > 0) || !std::isfinite(material.textureFrameSeconds))
		{
			throw Error("Invalid texture animation period");
		}
		const double sample = std::floor(seconds / material.textureFrameSeconds);
		if (!std::isfinite(sample))
		{
			throw Error("Texture animation sample exceeds the supported time range");
		}
		if (material.animationMask == NoIndex)
		{
			frame = static_cast<Index>(std::fmod(sample, static_cast<double>(material.animationTextures.size())));
		}
		else
		{
			// Imported masking operates on the original unsigned 32-bit time domain.
			frame = static_cast<Index>(std::fmod(sample, 4294967296.0)) & material.animationMask;
		}
	}
	return material.animationTextures[frame % material.animationTextures.size()];
}

Asset MergeSkeletons(const std::vector<Asset> &sources, const Limits &limits, SkeletonMergePolicy policy)
{
	detail::Require(policy == SkeletonMergePolicy::MatchingBind || policy == SkeletonMergePolicy::FirstSourceReference,
		"Unknown skeleton merge policy");
	const bool sourceReference = policy == SkeletonMergePolicy::FirstSourceReference;
	const auto equivalent = [](const Matrix &a, const Matrix &b) {
		for (std::size_t i = 0; i < a.values.size(); ++i)
			if (std::abs(a.values[i] - b.values[i]) > 1e-6 + 1e-8 * std::max(std::abs(a.values[i]), std::abs(b.values[i])))
				return false;
		return true;
	};
	Asset merged;
	merged.name = "merged_skeleton";
	AnimationClip timeline;
	std::vector<NodeTrack> timelineTracks, speechTracks;
	timeline.name = "source";
	const bool talk = !sources.empty() && std::all_of(sources.begin(), sources.end(), [](const Asset &source) {
		return source.sourceRole == static_cast<std::uint32_t>(ImportRole::Talk);
	});
	AnimationClip speech;
	speech.name = "talk";
	if (talk) merged.sourceRole = static_cast<std::uint32_t>(ImportRole::Talk);
	else if (!sources.empty() && sources.front().sourceRole == static_cast<std::uint32_t>(ImportRole::Skeleton))
		merged.sourceRole = static_cast<std::uint32_t>(ImportRole::Skeleton);
	std::unordered_map<std::string, Index> names;
	std::vector<bool> previousScale;
	for (const auto &source : sources)
	{
		Validate(source, limits);
		detail::NodeMap(source); // Ambiguous names cannot establish joint identity.
		double sourceDuration = 0;
		if (sourceReference)
		{
			detail::Require(!source.nodes.empty() && source.skeletonReferences.size() == source.nodes.size(),
				"First-source composition requires skeleton authoring references; reimport the source");
			detail::Require(source.sourceRole == static_cast<std::uint32_t>(talk ? ImportRole::Talk : ImportRole::Skeleton),
				"Cannot compose different skeleton import roles");
			detail::Require(source.sourceMotionRanges.empty() && (source.animations.size() == 1 ||
				(talk && source.animations.size() == 2 && source.animations[0].name == "source" && source.animations[1].name == "talk")),
				"First-source composition requires an unmerged source timeline");
			for (const auto &reference : source.skeletonReferences) sourceDuration = std::max(sourceDuration, reference.motionEnd);
		}
		const double sourceStart = timeline.duration;
		std::vector<Index> mapping(source.nodes.size());
		for (const auto index : HierarchyOrder(source, limits))
		{
			const auto &node = source.nodes[index];
			const auto name = detail::Fold(node.name);
			const auto found = names.find(name);
			const Index parent = node.parent == NoIndex ? NoIndex : mapping[node.parent];
			if (found == names.end())
			{
				mapping[index] = merged.nodes.size();
				names.emplace(name, mapping[index]);
				Node copy = node;
				copy.parent = parent;
				copy.joint = true;
				merged.nodes.push_back(std::move(copy));
				if (sourceReference) merged.skeletonReferences.push_back(source.skeletonReferences[index]);
				previousScale.push_back(false);
			}
			else
			{
				mapping[index] = found->second;
				if (!sourceReference)
				{
					const auto &reference = merged.nodes[found->second];
					detail::Require(reference.parent == parent, "Cannot merge a joint with a different parent: " + node.name);
					detail::Require(equivalent(reference.local, node.local) && equivalent(reference.inverseBind, node.inverseBind),
						"Cannot merge a joint with a different bind transform: " + node.name);
				}
			}
		}
		for (const auto &clip : source.animations)
		{
			// Imported speech has two views of one timeline, not two consecutive
			// motions. Merging creates active speech ranges from ordinary channels.
			if (talk && source.animations.size() == 2 && source.animations[0].name == "source" &&
				source.animations[1].name == "talk" && &clip == &source.animations[1]) continue;
			const double offset = timeline.duration;
			const double duration = sourceReference ? sourceDuration : clip.duration;
			std::vector<bool> sourceScale(merged.nodes.size());
			std::vector<NodeTrack> composed;
			if (sourceReference)
			{
				// Standalone imports split tracks where individual channels end.
				// A composed source instead selects those channels over its whole
				// motion range, including the tail after their final authored key.
				std::vector<Index> tracks(source.nodes.size(), NoIndex);
				for (const auto &entry : clip.tracks)
				{
					const auto &track = *entry;
					if (track.constant) continue;
					auto &index = tracks[track.node];
					if (index == NoIndex)
					{
						index = composed.size();
						composed.push_back(track);
					}
					else
					{
						auto &target = composed[index];
						if (target.translations.empty())
						{
							target.translations = track.translations;
							target.translationTangents = track.translationTangents;
						}
						if (target.rotations.empty())
						{
							target.rotations = track.rotations;
							target.rotationTangents = track.rotationTangents;
						}
						if (target.scales.empty())
						{
							target.scales = track.scales;
							target.scaleTangents = track.scaleTangents;
						}
						if (target.matrixRotations.empty()) target.matrixRotations = track.matrixRotations;
					}
				}
			}
			for (std::size_t trackIndex = 0; trackIndex < (sourceReference ? composed.size() : clip.tracks.size()); ++trackIndex)
			{
				const auto &original = sourceReference ? composed[trackIndex] : *clip.tracks[trackIndex];
				NodeTrack track = original;
				track.node = mapping[track.node];
				if (sourceReference)
				{
					if (original.constant) continue;
					const bool scale = !track.scales.empty();
					sourceScale[track.node] = sourceScale[track.node] || scale;
					const bool rotation = !track.matrixRotations.empty() || !track.rotations.empty();
					const bool position = !track.translations.empty();
					// The source's merged range becomes active for rotation/position,
					// or scale only after a prior scale stream has occupied index zero.
					if (!rotation && !position && !(scale && previousScale[track.node])) continue;
					track.start = 0;
					track.end = duration;
					if (track.end <= track.start) continue;
					const auto &reference = merged.skeletonReferences[track.node].animation;
					if (!rotation)
					{
						track.restRotation = reference;
						for (unsigned axis = 0; axis < 3; ++axis) track.restRotation(axis, 3) = 0;
					}
					if (!position) track.rest.translation = {reference(0, 3), reference(1, 3), reference(2, 3)};
				}
				if (track.constant)
				{
					track.start = 0;
					track.end = clip.duration;
					track.constant = false;
				}
				track.start += offset;
				track.end += offset;
				track.endExclusive = true;
				for (auto &key : track.translations)
				{
					key.time += offset;
				}
				for (auto &key : track.rotations)
				{
					key.time += offset;
				}
				for (auto &key : track.scales)
				{
					key.time += offset;
				}
				for (auto &segment : track.matrixRotations)
				{
					segment.start += offset;
					segment.end += offset;
				}
				if (talk && !sourceReference && !original.constant) speechTracks.push_back(track);
				timelineTracks.push_back(std::move(track));
			}
			for (auto event : clip.events)
			{
				event.time += offset;
				timeline.events.push_back(std::move(event));
			}
			timeline.duration += duration;
			for (std::size_t node = 0; node < sourceScale.size(); ++node)
				previousScale[node] = previousScale[node] || sourceScale[node];
		}
		// INX MotionFrame is one-based and selects the complete source file,
		// not a track or an individual clip within that file.
		merged.sourceMotionRanges.push_back({sourceStart, timeline.duration});
	}
	if (sourceReference)
	{
		std::vector<std::vector<Index>> nodeTracks(merged.nodes.size());
		for (Index i = 0; i < timelineTracks.size(); ++i) nodeTracks[timelineTracks[i].node].push_back(i);
		for (const auto &indices : nodeTracks)
			for (std::size_t i = 0; i < indices.size(); ++i)
			{
				auto &track = timelineTracks[indices[i]];
				const std::pair<std::vector<VectorKey> NodeTrack::*, std::vector<VectorTangents> NodeTrack::*> channels[] = {
					{&NodeTrack::translations, &NodeTrack::translationTangents}, {&NodeTrack::scales, &NodeTrack::scaleTangents}};
				for (const auto &channel : channels)
				{
					auto &keys = track.*channel.first;
					auto &tangents = track.*channel.second;
					if (keys.empty()) continue;
					for (std::size_t next = i + 1; next < indices.size() && keys.back().time < track.end; ++next)
					{
						const auto &following = timelineTracks[indices[next]];
						const auto &nextKeys = following.*channel.first;
						const auto &nextTangents = following.*channel.second;
						// Spline tangents stay aligned with their keys; absent ones are zero.
						if (tangents.empty() && !nextTangents.empty()) tangents.resize(keys.size());
						for (std::size_t k = 0; k < nextKeys.size(); ++k)
						{
							const auto &key = nextKeys[k];
							const auto tangent = nextTangents.empty() ? VectorTangents{} : nextTangents[k];
							detail::Require(key.time >= keys.back().time, "Composed source keys overlap in time");
							if (key.time == keys.back().time)
							{
								keys.back() = key;
								if (!tangents.empty()) tangents.back() = tangent;
							}
							else
							{
								keys.push_back(key);
								if (!tangents.empty()) tangents.push_back(tangent);
							}
							if (key.time >= track.end) break;
						}
					}
				}
				auto &segments = track.matrixRotations;
				if (segments.empty()) continue;
				for (std::size_t next = i + 1; next < indices.size() && segments.back().end < track.end; ++next)
				{
					const auto &following = timelineTracks[indices[next]].matrixRotations;
					if (following.empty()) continue;
					const auto last = segments.back();
					const auto &first = following.front();
					detail::Require(first.start >= last.end, "Composed source rotation keys overlap in time");
					if (first.start > last.end)
						segments.push_back({last.end, first.start, last.To(), Multiply(first.From(), last.To()), Interpolation::SineSquared});
					for (const auto &segment : following)
					{
						if (segments.back().end >= track.end) break;
						segments.push_back(segment);
					}
				}
			}
		// Speech shares the completed active channels, including cross-source
		// brackets, but retains its separate identity fallback below.
		if (talk) speechTracks = timelineTracks;
		std::vector<NodeTrack> inactive;
		inactive.reserve(merged.nodes.size() + timelineTracks.size());
		for (Index index = 0; index < merged.nodes.size(); ++index)
		{
			auto &node = merged.nodes[index];
			const auto &reference = merged.skeletonReferences[index];
			const auto parent = names.find(detail::Fold(reference.parent));
			node.parent = parent == names.end() ? NoIndex : parent->second;
			Matrix local = reference.world;
			Matrix sourceLocal = reference.world;
			if (node.parent != NoIndex)
			{
				const auto &parentReference = merged.skeletonReferences[node.parent];
				sourceLocal = detail::SourceRelativeBind(reference.world, parentReference.inverse);
				const auto inverse = Inverse(parentReference.world);
				local = inverse ? Multiply(*inverse, reference.world) : sourceLocal;
			}
			node.local = local;
			NodeTrack track;
			track.node = index;
			track.constant = true;
			track.affineRotation = true;
			track.restRotation = sourceLocal;
			track.rest.translation = {sourceLocal(0, 3), sourceLocal(1, 3), sourceLocal(2, 3)};
			for (unsigned axis = 0; axis < 3; ++axis) track.restRotation(axis, 3) = 0;
			inactive.push_back(std::move(track));
		}
		for (auto &track : timelineTracks) inactive.push_back(std::move(track));
		timelineTracks = std::move(inactive);
	}
	if (talk)
	{
		speech.duration = timeline.duration;
		std::vector<NodeTrack> tracks;
		tracks.reserve(merged.nodes.size() + speechTracks.size());
		for (Index node = 0; node < merged.nodes.size(); ++node)
		{
			NodeTrack identity;
			identity.node = node;
			identity.constant = true;
			tracks.push_back(std::move(identity));
		}
		for (auto &track : speechTracks) tracks.push_back(std::move(track));
		speechTracks = std::move(tracks);
	}
	for (auto &track : timelineTracks) timeline.tracks.push_back(std::make_shared<const NodeTrack>(std::move(track)));
	for (auto &track : speechTracks) speech.tracks.push_back(std::make_shared<const NodeTrack>(std::move(track)));
	merged.animations.push_back(std::move(timeline));
	if (talk) merged.animations.push_back(std::move(speech));
	Validate(merged, limits);
	return merged;
}
}
