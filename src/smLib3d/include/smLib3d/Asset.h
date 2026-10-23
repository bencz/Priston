#pragma once

#include "Math.h"

#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace smLib3d
{
class Model;

using Index = std::uint64_t;
constexpr Index NoIndex = std::numeric_limits<Index>::max();

enum class AssetKind : std::uint32_t
{
	Model = 1,
	Stage = 2
};

enum class MaterialModel : std::uint32_t
{
	Priston,
	MetallicRoughness,
	Unlit
};

enum class TextureSemantic : std::uint32_t
{
	BaseColor,
	Normal,
	Roughness,
	Metallic,
	Height,
	Occlusion,
	Emissive,
	Lightmap,
	Layer,
	// Physically based layers (MaterialLayers): clearcoat intensity (R) and
	// roughness (G), the coat's normal map, sheen colour (RGB) and roughness
	// (A), diffuse transmission (A) and its colour (RGB).
	Clearcoat,
	ClearcoatRoughness,
	ClearcoatNormal,
	SheenColor,
	SheenRoughness,
	DiffuseTransmission,
	DiffuseTransmissionColor
};

enum class ColorSpace : std::uint32_t
{
	Linear,
	Srgb
};

enum class BlendMode : std::uint32_t
{
	Opaque,
	Alpha,
	Color,
	Shadow,
	Lamp,
	Add,
	InverseShadow
};

enum class Interpolation : std::uint32_t
{
	Step,
	Linear,
	SineSquared,
	CubicSpline
};

enum class AlphaMode : std::uint32_t
{
	Source,
	Opaque,
	Mask,
	Blend
};

// Priston's authored base illumination uses unnormalized vectors. Geometric
// unit normals remain independent for normal mapping, PBR and shadow receivers.
enum class VertexLighting : std::uint32_t
{
	Color,
	PristonVector,
	PristonEndpoint
};

struct Texture
{
	std::string path;
	std::string opacityPath;
	ColorSpace colorSpace = ColorSpace::Srgb;
	// Encoded PNG/JPEG bytes from a container; migration publishes external PNGs.
	std::vector<std::uint8_t> encodedImage;
	// Coverage carried by this image, independent of the material's blend mode.
	// Retained when source opacity images/TGA are published as PNG.
	bool alphaCoverage = false;
	// Authored identity survives publication under a content-addressed PNG name.
	// Empty until migration; readers of older chunks retain their current paths.
	std::string sourcePath;
	std::string sourceOpacityPath;
};

struct TextureBinding
{
	Index texture = NoIndex;
	TextureSemantic semantic = TextureSemantic::BaseColor;
	Index uvSet = 0;
	Vec2 offset;
	Vec2 scale = {1, 1};
	double rotation = 0;
	std::uint32_t channel = 0;
	std::uint32_t blendOperation = 4;
	std::uint32_t coordinateEffect = 0;
	// glTF sampler enumerants, retained independently for each material binding.
	std::uint32_t wrapS = 10497;
	std::uint32_t wrapT = 10497;
	std::uint32_t minFilter = 9987;
	std::uint32_t magFilter = 9729;
};

enum SurfaceFlags : std::uint32_t
{
	SurfaceSolid = 0x00001,
	SurfaceRenderLatter = 0x02000,
	SurfaceIce = 0x08000,
	SurfaceWater = 0x10000
};

// Material::renderFlags keeps the ASE material script bits.
enum RenderFlags : std::uint32_t
{
	RenderHidden = 0x00400
};

// Layers of a physically based material: a clearcoat (glTF
// KHR_materials_clearcoat), a sheen (KHR_materials_sheen), diffuse
// transmission through a thin surface (KHR_materials_diffuse_transmission)
// and subsurface scattering, the light each channel carries around the
// shading terminator (zero: none). The textures of the same names multiply
// the factors.
struct MaterialLayers
{
	double clearcoat = 0;
	double clearcoatRoughness = 0;
	double clearcoatNormalScale = 1;
	Vec3 sheenColor;
	double sheenRoughness = 0;
	double diffuseTransmission = 0;
	Vec3 diffuseTransmissionColor = {1, 1, 1};
	Vec3 subsurface;
};

struct Material
{
	std::string name;
	MaterialModel model = MaterialModel::MetallicRoughness;
	BlendMode blend = BlendMode::Opaque;
	Vec4 baseColor = {1, 1, 1, 1};
	Vec3 emissive;
	double roughness = 1;
	double metallic = 0;
	double alphaCutoff = 0.5;
	bool doubleSided = true;
	bool enabled = true;
	bool opacityMap = false;
	std::uint32_t shading = 0;
	std::uint32_t textureMode = 0;
	std::uint32_t textureClip = 0;
	std::uint32_t serial = 0;
	std::uint32_t renderFlags = 0;
	std::uint32_t surfaceFlags = SurfaceSolid;
	std::uint32_t displacementEffect = 0;
	std::vector<TextureBinding> textures;
	std::vector<Index> animationTextures;
	double textureFrameSeconds = 0.064;
	Index animationFrame = NoIndex;
	Index animationMask = NoIndex;
	AlphaMode alphaMode = AlphaMode::Source;
	double normalScale = 1;
	double occlusionStrength = 1;
	// Parallax depth of the Height binding, as a fraction of its texture's UV tile.
	double heightScale = 0;
	MaterialLayers layers;
};

struct Influence
{
	Index joint = NoIndex;
	double weight = 0;
};

struct InfluenceRange
{
	Index first = 0;
	Index count = 0;
};

struct Primitive
{
	Index firstIndex = 0;
	Index indexCount = 0;
	Index material = NoIndex;
};

struct Mesh
{
	std::string name;
	Index node = NoIndex;
	std::uint32_t colorEffect = 0;
	std::uint32_t clipFlags = 0;
	// Separate contiguous streams; absent optional streams consume no storage.
	// Vertex streams are single precision, as the renderer consumes them; the
	// Q8 positions of stages and the Q15 collision planes are exact in it.
	std::vector<Vec3f> positions;
	std::vector<Vec3f> normals;
	std::vector<Vec4f> tangents;
	std::vector<Vec4f> colors;
	std::vector<std::vector<Vec2f>> uvSets;
	std::vector<Index> indices;
	std::vector<Primitive> primitives;
	std::vector<InfluenceRange> skin;
	std::vector<Influence> influences;
	VertexLighting vertexLighting = VertexLighting::Color;
	// Y-up vectors in world units (source fixed values / 256). Endpoint vectors
	// use mesh bind space and deform linearly; Vector mode uses only the root.
	std::vector<Vec3> lightingVectors;
	// Optional inward collision-plane vectors, one per triangle in mesh space.
	// Source stage Q15 coefficients / 32768; preserve magnitude, including zero.
	// Separate from outward smooth rendering normals and authored model lighting.
	std::vector<Vec3f> collisionNormals;
};

struct Node
{
	std::string name;
	Index parent = NoIndex;
	Matrix local;
	Matrix inverseBind;
	bool joint = false;
};

// Authoring references used when composing Priston skeleton sources. These are
// native Y-up matrices, independent of FILE32 records and runtime skin palettes.
// A source can omit a parent that another input supplies, hence the name.
struct SkeletonReference
{
	std::string parent;
	Matrix world;
	Matrix inverse;
	Matrix animation;
	double motionEnd = 0;
};

struct VectorKey
{
	double time = 0;
	Vec3 value;
};

struct RotationKey
{
	double time = 0;
	Quaternion value;
};

// Incoming and outgoing derivatives of a cubic-spline key. Quaternion tangents
// are four-component derivatives, not unit quaternions.
struct VectorTangents
{
	Vec3 in;
	Vec3 out;
};

struct RotationTangents
{
	Vec4 in;
	Vec4 out;
};

// Imported affine rotation is not always orthonormal. Its exact segment shape
// is representable without retaining source structs or mis-normalizing it.
// A Priston source segment ends on the float product of a source quaternion and
// its start matrix, as the original smFMATRIX evaluation does; it keeps that
// start and quaternion in single precision. Any other segment keeps both
// complete matrices, bit for bit, out of line.
struct MatrixSegment
{
	double start = 0;
	double end = 0;
	Interpolation interpolation = Interpolation::Linear;
	MatrixSegment() = default;
	MatrixSegment(double start, double end, const Matrix &from, const Matrix &to, Interpolation interpolation);
	// Falls back to complete matrices when the start or quaternion is not single precision.
	static MatrixSegment SourceRotation(double start, double end, const Matrix &from, const Quaternion &delta,
		Interpolation interpolation);
	Matrix From() const noexcept;
	Matrix To() const noexcept;
	std::optional<Quaternion> SourceDelta() const noexcept;
	// Bytes held out of line: complete matrices of a segment that is not a source rotation.
	std::size_t ExtraStorageBytes() const noexcept;
	static constexpr std::size_t CompleteStorageBytes = 32 * sizeof(double);

private:
	// Source rotation: 3x3 start (column-major) and quaternion x, y, z, w.
	std::array<float, 13> source_ = {};
	bool isSource_ = false;
	// Otherwise the start and end matrices; none means two identities.
	std::shared_ptr<const std::array<double, 32>> complete_;
};

struct NodeTrack
{
	Index node = NoIndex;
	double start = 0;
	double end = 0;
	Transform rest;
	Matrix restRotation;
	bool affineRotation = false;
	bool quantizedScale = false;
	bool scaleBeforeRotation = false;
	bool endExclusive = false;
	bool constant = false;
	bool clampBeforeFirstKey = true;
	std::vector<VectorKey> translations;
	std::vector<RotationKey> rotations;
	std::vector<VectorKey> scales;
	// One entry per key of a channel that carries spline tangents; empty means
	// zero tangents. Only cubic-spline channels read them.
	std::vector<VectorTangents> translationTangents;
	std::vector<RotationTangents> rotationTangents;
	std::vector<VectorTangents> scaleTangents;
	std::vector<MatrixSegment> matrixRotations;
	Interpolation translationInterpolation = Interpolation::Linear;
	Interpolation rotationInterpolation = Interpolation::Linear;
	Interpolation scaleInterpolation = Interpolation::Linear;
};

struct AnimationEvent
{
	double time = 0;
	std::string name;
	std::string payload;
};

struct AnimationClip
{
	std::string name;
	double duration = 0;
	// Immutable tracks can be shared by body/head models and source/talk clips.
	// Importers edit private tracks and publish them only after construction.
	std::vector<std::shared_ptr<const NodeTrack>> tracks;
	std::vector<AnimationEvent> events;
};

struct Instance
{
	std::string assetPath;
	Matrix transform;
};

enum LightFlags : std::uint32_t
{
	LightNight = 0x00001,
	LightLens = 0x00002,
	LightPulse = 0x00004,
	LightObject = 0x00008,
	// Color is luminous intensity in candela (glTF's unit) and the light falls
	// off with the inverse square of distance, windowed to its range. Without
	// it, 1.0 per channel is the classic full lamp byte 255 with the classic
	// 1 - d^2/r^2 falloff.
	LightPhotometric = 0x00010,
	LightDynamic = 0x80000
};

struct Light
{
	std::string name;
	Vec3 position;
	Vec3 color = {1, 1, 1};
	// Classic Q16 range: 1 is 256 world units.
	double range = 1;
	std::uint32_t flags = 0;
	// Radius of the emitting sphere in world units; zero for a point.
	double radius = 0;
};

struct Camera
{
	std::string name;
	Matrix transform;
	double verticalFov = Pi / 3;
	double nearPlane = 0.1;
	double farPlane = 10000;
};

struct Asset
{
	AssetKind kind = AssetKind::Model;
	std::string name;
	// A separate double-precision origin avoids losing authored global placement.
	Vec3 origin;
	std::uint64_t sourceDigest = 0;
	std::uint64_t dependencyDigest = 0;
	std::uint32_t sourceRole = 0;
	bool texturesMigrated = false;
	// External rig ownership. Runtime nodes/clips form the resolved model view;
	// the codec writes only mesh-owned nodes and localAnimations to this SMD.
	// skeletonPath is relative to the SMD directory. The SMB owns the rig.
	std::string skeletonPath;
	std::shared_ptr<const Model> skeleton;
	std::vector<AnimationClip> localAnimations;
	// Source INX MotionFrame selectors address these timeline intervals in seconds.
	std::vector<Vec2> sourceMotionRanges;
	// Empty for ordinary native assets; otherwise one reference per node.
	std::vector<SkeletonReference> skeletonReferences;
	// Reference dimensions supplied by the author/importer, independent of pose
	// and render bounds. Empty when the source has no such dimensional contract.
	Bounds authoredBounds;
	// Authored model reference point, before asset.origin. Independent of joint
	// classification and whether the first exported node has drawable geometry.
	bool hasAuthoredPivot = false;
	Vec3 authoredPivot;
	Vec3 sourceLightDirection;
	double sourceContrast = 0;
	double sourceBrightness = 0;
	std::vector<Node> nodes;
	std::vector<Mesh> meshes;
	std::vector<Material> materials;
	std::vector<Texture> textures;
	std::vector<AnimationClip> animations;
	std::vector<Instance> instances;
	std::vector<Light> lights;
	std::vector<Camera> cameras;
};

struct Limits
{
	std::uint64_t fileBytes = 4ull * 1024 * 1024 * 1024;
	std::uint64_t allocationBytes = 2ull * 1024 * 1024 * 1024;
	std::uint64_t elements = 64000000;
	std::uint64_t stringBytes = 1024 * 1024;
	std::uint64_t imagePixels = 64ull * 1024 * 1024;
	std::uint64_t hierarchyDepth = 4096;
};

// Throws Error with an actionable description. No partial asset is published.
void Validate(const Asset &asset, const Limits &limits = {});
std::vector<Index> HierarchyOrder(const Asset &asset, const Limits &limits = {});
void GenerateNormals(Mesh &mesh);
// Classic model files sometimes store vertex normals reversed or missing. A
// vertex whose authored normal points away from the surface at its position
// (the area-weighted normal of every triangle there, within weld units) or is
// missing takes that surface normal; the others keep the artist's smoothing.
void RepairShadingNormals(Mesh &mesh, double weld = 0.01);
// Meshes of classic models (Priston vertex lighting, no normal map) whose
// shading normals RepairShadingNormals repairs when a Model is created; their
// lighting vectors keep the authored normals.
bool UsesRebuiltNormals(const Asset &asset, const Mesh &mesh);
void GenerateTangents(Mesh &mesh, Index uvSet = 0);
// True when every corner's normal is its triangle's collision plane reversed,
// the rule of terrain imported from classic SMD/ASE stages (faceted shading).
bool HasPlaneShadingNormals(const Mesh &mesh);
}
