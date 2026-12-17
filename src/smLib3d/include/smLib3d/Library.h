#pragma once

#include "Asset.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace smLib3d
{
class Error : public std::runtime_error
{
public:
	using std::runtime_error::runtime_error;
};

enum class MigrationPolicy
{
	ReadOnly,
	Upgrade
};

enum class MissingTexturePolicy
{
	Fail,
	PreserveReference
};

enum class ImportRole : std::uint32_t
{
	Model,
	Skeleton,
	Talk,
	Stage,
	Automatic
};

// Priston ASE terrain baking inputs, independent of runtime renderer state.
// Direction is Q8; brightness and contrast are the original integer controls.
struct AseStageLighting
{
	std::array<std::int32_t, 3> direction = {256, -256, 128};
	std::int32_t brightness = 160;
	std::int32_t contrast = 300;
};

struct LoadOptions
{
	Limits limits;
	MigrationPolicy migration = MigrationPolicy::Upgrade;
	MissingTexturePolicy missingTextures = MissingTexturePolicy::Fail;
	AssetKind aseKind = AssetKind::Model;
	ImportRole role = ImportRole::Automatic;
	std::filesystem::path contentRoot;
	std::filesystem::path skeleton;
	// Optional caller cache; returned rigs must be immutable, standalone Models.
	// The loader supplies the dependency path, with no game-role state.
	std::function<std::shared_ptr<const Model>(const std::filesystem::path &)> loadSkeleton;
	AseStageLighting stageLighting;
	bool migrateTextures = true;
	// Callers that never draw (the server) discard PNG/JPEG bytes embedded by
	// a GLB; texture references remain. An installed SMD that still carries
	// them is rewritten without them under MigrationPolicy::Upgrade.
	bool keepEmbeddedImages = true;
	bool keepSourceBackup = true;
	// Runtime requests use an installed SMD/SMB before its ASE/GLB source.
	// Authoring callers keep source/dependency validation by default.
	bool preferCompiled = false;
	// Require authoring input and rebuild generated data, including textures.
	// Binary requests resolve their ASE/GLB sibling; no source is an error.
	bool forceReimport = false;
};

struct LoadResult
{
	Asset asset;
	bool converted = false;
	std::filesystem::path output;
	std::filesystem::path backup;
	std::vector<std::string> diagnostics;
};

bool IsVersion2(const std::vector<std::uint8_t> &bytes) noexcept;
using SkeletonResolver = std::function<std::shared_ptr<const Model>(const std::string &)>;
Asset Decode(const std::vector<std::uint8_t> &bytes, const Limits &limits = {}, const SkeletonResolver &resolveSkeleton = {});
std::vector<std::uint8_t> Encode(const Asset &asset, const Limits &limits = {});
Asset ImportVersion1(const std::vector<std::uint8_t> &bytes, std::shared_ptr<const Model> skeleton = {}, const Limits &limits = {}, ImportRole role = ImportRole::Model);
Asset ImportAse(const std::string &text, AssetKind kind, std::shared_ptr<const Model> skeleton = {}, const Limits &limits = {}, ImportRole role = ImportRole::Model, const AseStageLighting &stageLighting = {});
// Resolve a mesh-only asset. Its indices address the named rig palette first,
// followed by its own nodes. Rig tracks remain shared; local tracks are remapped.
void BindSkeleton(Asset &asset, std::shared_ptr<const Model> skeleton,
	const std::vector<std::string> &joints, const Limits &limits = {});
// Resolve an asset that carries its own copy of a rig (a GLB mesh skinned to a
// class skeleton) against the external rig, as a bound SMD: nodes named as rig
// nodes become the rig's, their animation is the rig's, and each skin joint
// keeps the asset's own inverse bind. Returns the number of dropped tracks that
// animated rig nodes. Throws when a skin joint is not in the rig.
std::size_t BindSkeletonByName(Asset &asset, std::shared_ptr<const Model> skeleton, const Limits &limits = {});
// Self-contained glTF 2.0 binary containers. Coordinates remain right-handed Y-up, in meters.
Asset ImportGlb(const std::vector<std::uint8_t> &bytes, const Limits &limits = {}, ImportRole role = ImportRole::Model);
struct GlbExportOptions
{
	// Texture references resolve against these, as migration does.
	std::filesystem::path directory;
	std::filesystem::path contentRoot;
	// Largest error accepted when source animation curves become linear keys:
	// world units, radians and scale units.
	double positionTolerance = 0.01;
	double rotationTolerance = 0.0005;
	double scaleTolerance = 0.0005;
	// False writes skeleton and skin without clips, e.g. armor meshes of a class
	// whose shared motion timeline is exported once from its SMB.
	bool animations = true;
	// Converts names that are not UTF-8 (classic CP949 bytes) for the glTF JSON.
	std::function<std::string(const std::string &)> toUtf8;
	// Extra scene extras members: key and raw JSON value.
	std::vector<std::pair<std::string, std::string>> sceneExtras;
};
struct GlbExport
{
	std::vector<std::uint8_t> bytes;
	std::vector<std::string> diagnostics;
};
// Self-contained GLB that ImportGlb reads back as the same geometry, skin,
// animation timeline (every clip keeps its single timeline), surface semantics,
// lamps, motion intervals, authored bounds and pivot.
GlbExport ExportGlb(std::shared_ptr<const Model> model, const GlbExportOptions &options = {});
// Resolves an external texture using the same source/content-root lookup as
// migration. Missing/undecodable references return an empty path; ambiguous
// case-insensitive names and filesystem access errors propagate. No writes.
std::filesystem::path ResolveTexturePath(const std::string &reference,
    const std::filesystem::path &directory, const std::filesystem::path &contentRoot = {});
LoadResult Load(const std::filesystem::path &path, const LoadOptions &options = {});
void Save(const std::filesystem::path &path, const Asset &asset, const Limits &limits = {});
enum class SkeletonMergePolicy
{
	MatchingBind,
	// Priston motion lists establish parentage, bind and missing-channel defaults
	// from each joint's first occurrence. Requires imported authoring references.
	FirstSourceReference
};
Asset MergeSkeletons(const std::vector<Asset> &sources, const Limits &limits = {},
	SkeletonMergePolicy policy = SkeletonMergePolicy::MatchingBind);
Index AnimatedTexture(const Material &material, double seconds);

// Caller-owned, weak interning of identical native tracks. Call Share only on
// validated assets before publishing a Model; callers serialize cache access.
// Models/poses own the tracks, so this cache cannot extend their lifetime.
class AnimationTrackCache
{
public:
	void Share(Asset &asset);
	void Clear() noexcept { tracks_.clear(); }

private:
	std::unordered_multimap<std::uint64_t, std::weak_ptr<const NodeTrack>> tracks_;
};

struct Image
{
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	std::vector<std::uint8_t> rgba;
	bool hasAlpha = false;
};

Image DecodeImage(const std::vector<std::uint8_t> &bytes, const Limits &limits = {});
// Keeps existing non-opaque coverage; otherwise uses the mask's mean RGB.
// Both images must be complete RGBA8. Dimensions must match only when the
// mask supplies coverage; an unused mask does not constrain the base size.
void MergeOpacity(Image &image, const Image &opacity);
std::vector<std::uint8_t> EncodePng(const Image &image);
// Top-down RGBA8; JPEG discards alpha. Quality is in [1, 100].
std::vector<std::uint8_t> EncodeJpeg(const Image &image, int quality = 90);
std::vector<Image> GenerateMipmaps(const Image &image, ColorSpace colorSpace, bool normalMap = false);

// Owns an immutable validated asset. Evaluation storage belongs to each player,
// so distinct players can share the model and evaluate on different threads.
class Model
{
public:
	explicit Model(Asset asset, const Limits &limits = {});
	const Asset &Data() const noexcept;
	const std::vector<Index> &Order() const noexcept;
	Index FindNode(std::string_view name) const;
	// First enabled material referencing this authored path, including animation
	// frames. Case/separator comparison follows FindNode; no filesystem/image I/O.
	Index FindMaterialByTexture(std::string_view path) const;
	// A linear quaternion track's keys normalized once, which its slerps take as they are (null for another kind of
	// rotation track).
	const std::vector<Quaternion> *NormalizedRotations(Index clip, std::size_t track) const noexcept;

private:
	Asset asset_;
	std::vector<std::vector<std::vector<Quaternion>>> normalizedRotations_;
	std::vector<Index> order_;
	std::vector<std::pair<std::string, Index>> names_;
};

// The segment a matrix track of a pose sampled last, with its end matrix (MatrixSegment::To, a product for source
// segments): the pose's next sample in the same segment reuses both.
struct PoseSegmentCursor
{
	std::size_t index = 0;
	bool valid = false;
	Matrix to;
};

class Pose
{
public:
	explicit Pose(std::shared_ptr<const Model> model);
	const Model &Source() const noexcept { return *model_; }
	// For imported affine rotations, hold the segment's starting matrix when
	// its next key lies beyond rotationEnd. Translation/scale keep sampling.
	void Evaluate(Index clip, double seconds, bool loop = true, std::optional<double> rotationEnd = {});
	// Sample with an instance root, then build world/skin matrices once. For
	// successful samples this matches SetRootTransform followed by Evaluate.
	void Evaluate(Index clip, double seconds, const Matrix &root, bool loop = true,
		std::optional<double> rotationEnd = {});
	void Blend(const Pose &other, double amount);
	void ApplyOverlay(const Pose &overlay, const std::vector<Index> &targetNodes, double weight = 1);
	void SetRootTransform(const Matrix &transform);
	// Constrain one node in world space; descendants retain their local pose.
	// A singular parent or a non-affine/non-finite transform is rejected.
	void SetNodeWorldTransform(Index node, const Matrix &transform);
	const std::vector<Matrix> &World() const noexcept;
	// Evaluated skin matrices and their inverses. Normals use the transpose of
	// the inverse; a singular matrix uses the same identity fallback as Skin.
	// References remain owned by this pose and change when its pose changes.
	const std::vector<Matrix> &SkinMatrices() const noexcept { return palette_; }
	// Computed on first use after an evaluation: GPU skinning derives its normals without them.
	const std::vector<Matrix> &InverseSkinMatrices() const;
	const Matrix &RootTransform() const noexcept { return rootTransform_; }
	void Skin(Index mesh, std::vector<Vec3> &positions, std::vector<Vec3> *normals = nullptr,
		std::vector<Vec4> *tangents = nullptr, std::vector<Vec3> *lightingVectors = nullptr) const;
	// The world transform node takes in Evaluate(clip, seconds, root, loop, rotationEnd), from its chain alone (the
	// node and its ancestors): the same samples and products, so the same bits, without the rest of the skeleton
	// or the skin matrices.
	static Matrix EvaluateNodeWorld(const Model &model, Index node, Index clip, double seconds, const Matrix &root,
		bool loop = true, std::optional<double> rotationEnd = {});
	// True when every evaluation of one model's pose equals the other's: the same nodes (hierarchy, rest and bind
	// transforms) and the same animation tracks, as a body and a head built on one skeleton.
	static bool SameEvaluation(const Model &a, const Model &b);
	// Takes the evaluation of a pose whose model has the same evaluation (SameEvaluation): its local, world and skin
	// matrices, without sampling again.
	void AdoptEvaluation(const Pose &other);
	// Changes whenever the pose's matrices change, to a value no other pose had (a copy keeps its source's value
	// with its matrices).
	std::uint64_t Revision() const noexcept { return revision_; }

private:
	void EvaluateLocal(Index clip, double seconds, bool loop, std::optional<double> rotationEnd);
	void UpdateWorld();
	std::shared_ptr<const Model> model_;
	std::vector<Matrix> local_;
	std::vector<Matrix> world_;
	std::vector<Matrix> palette_;
	mutable std::vector<Matrix> normalPalette_;
	// Per track of the clip last sampled: its matrix segment and that segment's end matrix.
	std::vector<PoseSegmentCursor> cursors_;
	Index cursorClip_ = NoIndex;
	// normalPalette_ holds the current evaluation's inverses.
	mutable bool normalPaletteValid_ = false;
	Matrix rootTransform_;
	std::uint64_t revision_ = 0;
};

}
