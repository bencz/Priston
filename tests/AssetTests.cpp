#include "AssetPipeline/Animation.h"
#include "Assets/AssetFormat.h"
#include "Assets/AssetIO.h"

#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{

using namespace Priston::Assets;

void Check(bool condition, const std::string &message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

MeshAsset Triangle()
{
	MeshAsset mesh;
	mesh.id = 0x1234567800000001ull;
	mesh.name = "triangle";
	mesh.vertices = {
		{{{0, 0, 0}}, {{0, 0, 1}}, {{1, 0, 0, 1}}, {{0, 0}}},
		{{{1, 0, 0}}, {{0, 0, 1}}, {{1, 0, 0, 1}}, {{1, 0}}},
		{{{0, 1, 0}}, {{0, 0, 1}}, {{1, 0, 0, 1}}, {{0, 1}}}
	};
	mesh.indices = {0, 1, 2};
	mesh.primitives = {{0, 3, 0}};
	Material material;
	material.name = "gold";
	material.metallic = 1;
	material.roughness = 0.25f;
	material.textures[0] = "textures/gold.png";
	mesh.materials.push_back(material);
	return mesh;
}

SkeletonAsset Rig()
{
	SkeletonAsset rig;
	rig.id = 0x8765432100000001ull;
	rig.name = "rig";
	for (unsigned index = 0; index < 70; ++index)
	{
		Joint joint;
		joint.name = "joint_" + std::to_string(index);
		joint.inverseBind = TransformMatrix(joint.rest);
		rig.joints.push_back(joint);
	}
	AnimationClip clip;
	clip.name = "move";
	clip.sampleRate = 1;
	clip.frameCount = 2;
	clip.samples.resize(rig.joints.size() * 2);
	clip.samples[rig.joints.size() + 69].translation = {{2, 4, 6}};
	rig.clips.push_back(clip);
	return rig;
}

void Store(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint64_t value, unsigned size)
{
	for (unsigned index = 0; index < size; ++index)
	{
		bytes.at(offset + index) = static_cast<std::uint8_t>(value >> (8 * index));
	}
}

std::uint64_t Fetch(const std::vector<std::uint8_t> &bytes, std::size_t offset, unsigned size)
{
	std::uint64_t value = 0;
	for (unsigned index = 0; index < size; ++index)
	{
		value |= std::uint64_t(bytes.at(offset + index)) << (8 * index);
	}
	return value;
}

void RoundTrips()
{
	std::string error;
	const MeshAsset source = Triangle();
	std::vector<std::uint8_t> bytes;
	Check(WriteMesh(source, bytes, error), error);
	Check(std::memcmp(bytes.data(), "PTSMD2\r\n", 8) == 0, "Mesh magic mismatch");
	const auto meshFormat = InspectHeader(bytes.data(), bytes.size());
	Check(meshFormat.kind == AssetKind::Mesh && meshFormat.major == 2 && meshFormat.minor == 0, "Versioned mesh detection failed");
	Check(Fetch(bytes, 8, 2) == 2 && Fetch(bytes, 16, 8) == bytes.size(), "Header endian/length mismatch");
	MeshAsset loaded;
	Check(ReadMesh(bytes, loaded, error), error);
	Check(loaded.id == source.id && loaded.indices == source.indices && loaded.materials[0].textures == source.materials[0].textures, "Mesh data lost on round trip");
	std::vector<std::uint8_t> repeated;
	Check(WriteMesh(loaded, repeated, error) && repeated == bytes, "Mesh encoding is not deterministic");
	const SkeletonAsset skeleton = Rig();
	Check(WriteSkeleton(skeleton, bytes, error), error);
	Check(InspectHeader(bytes.data(), bytes.size()).kind == AssetKind::Skeleton, "Versioned skeleton detection failed");
	SkeletonAsset loadedRig;
	Check(ReadSkeleton(bytes, loadedRig, error), error);
	Check(loadedRig.id == skeleton.id && loadedRig.joints.size() == 70, "64-bit ID or extended skeleton lost");
	Check(WriteSkeleton(loadedRig, repeated, error) && repeated == bytes, "Skeleton encoding is not deterministic");
	bytes[8] = 3;
	Check(InspectHeader(bytes.data(), bytes.size()).major == 3, "Unknown version lost its asset family");
	Check(!ReadSkeleton(bytes, loadedRig, error), "Unknown version was accepted or fell back to legacy");
	const char legacyModel[] = "SMD Model data Ver 0.62";
	Check(InspectHeader(reinterpret_cast<const std::uint8_t *>(legacyModel), sizeof(legacyModel)).kind == AssetKind::LegacyModel, "Legacy model detection failed");
	const char legacyStage[] = "SMD Stage data Ver 0.72";
	Check(InspectHeader(reinterpret_cast<const std::uint8_t *>(legacyStage), sizeof(legacyStage)).kind == AssetKind::LegacyStage, "Legacy stage detection failed");
	Check(InspectHeader(bytes.data(), 7).kind == AssetKind::Unknown, "Truncated header was classified as valid");
}

void InvalidContainers()
{
	std::string error;
	std::vector<std::uint8_t> bytes;
	Check(WriteMesh(Triangle(), bytes, error), error);
	MeshAsset sentinel = Triangle();
	sentinel.name = "unchanged";
	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + size);
		Check(!ReadMesh(truncated, sentinel, error) && !error.empty(), "Accepted truncated mesh");
		Check(sentinel.name == "unchanged", "Failed read modified destination");
	}
	auto corrupt = bytes;
	Store(corrupt, 40, 0xfffffffffffffff8ull, 8);
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted overflowing 64-bit chunk offset");
	corrupt = bytes;
	Store(corrupt, 48, 0xffffffffffffffffull, 8);
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted overflowing 64-bit chunk size");
	corrupt = bytes;
	Store(corrupt, 80, Fetch(bytes, 40, 8), 8);
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted overlapping chunks");
	corrupt = bytes;
	Store(corrupt, 96, 0xffffffffffffffffull, 8);
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted oversized vertex count");
	corrupt = bytes;
	corrupt[32] = 'X';
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted missing required INFO chunk");
	corrupt = bytes;
	corrupt[8] = 3;
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted unknown major version");
	corrupt = bytes;
	const auto vertexOffset = static_cast<std::size_t>(Fetch(bytes, 80, 8));
	Store(corrupt, vertexOffset, 0x7fc00000u, 4);
	Check(!ReadMesh(corrupt, sentinel, error), "Accepted NaN position");
	LoadLimits limits;
	limits.vertices = 2;
	Check(!ReadMesh(bytes, sentinel, error, limits), "Ignored vertex budget");
	limits = {};
	limits.fileBytes = bytes.size() - 1;
	Check(!ReadMesh(bytes, sentinel, error, limits), "Ignored file budget");
}

void InvalidData()
{
	std::string error;
	auto mesh = Triangle();
	mesh.indices[2] = 3;
	Check(!ValidateMesh(mesh, {}, error), "Accepted bad vertex reference");
	mesh = Triangle();
	mesh.primitives[0].indexCount = 6;
	Check(!ValidateMesh(mesh, {}, error), "Accepted bad primitive range");
	mesh = Triangle();
	mesh.materials[0].textures[0] = "../escape.png";
	Check(!ValidateMesh(mesh, {}, error), "Accepted parent texture path");
	mesh = Triangle();
	mesh.name = std::string("bad\0name", 8);
	Check(!ValidateMesh(mesh, {}, error), "Accepted embedded NUL");
	mesh.name = std::string("\xc0\x80", 2);
	Check(!ValidateMesh(mesh, {}, error), "Accepted overlong UTF-8");
	auto rig = Rig();
	rig.joints[0].parent = 1;
	Check(!ValidateSkeleton(rig, {}, error), "Accepted invalid joint hierarchy");
	rig = Rig();
	rig.joints[0].inverseBind[12] = 3;
	Check(!ValidateSkeleton(rig, {}, error), "Accepted incompatible inverse bind");
	rig = Rig();
	rig.clips[0].samples[0].rotation = {{0, 0, 0, 0}};
	Check(!ValidateSkeleton(rig, {}, error), "Accepted zero quaternion");
	rig = Rig();
	mesh = Triangle();
	mesh.skeletonId = rig.id;
	mesh.skin.resize(3, {{{0, 1, 2, 69}}, {{0.25f, 0.25f, 0.25f, 0.25f}}});
	Check(ValidateMesh(mesh, {}, error) && ValidateBinding(mesh, rig, error), "Rejected valid four-weight skin");
	mesh.skin[0].weights[0] = 0;
	Check(!ValidateMesh(mesh, {}, error), "Accepted non-normalized weights");
	mesh.skin[0].weights[0] = 0.25f;
	mesh.skin[0].joints[3] = 70;
	Check(!ValidateBinding(mesh, rig, error), "Accepted out-of-range joint");
	std::vector<std::uint8_t> preserved = {1, 2, 3};
	mesh.indices[0] = 90;
	Check(!WriteMesh(mesh, preserved, error) && preserved == std::vector<std::uint8_t>({1, 2, 3}), "Failed write modified destination");
}

void OptionalChunks()
{
	std::string error;
	std::vector<std::uint8_t> bytes;
	Check(WriteMesh(Triangle(), bytes, error), error);
	const std::size_t originalCount = static_cast<std::size_t>(Fetch(bytes, 24, 4));
	const std::size_t directoryEnd = 32 + originalCount * 40;
	bytes.insert(bytes.begin() + directoryEnd, 40, 0);
	for (std::size_t index = 0; index < originalCount; ++index)
	{
		const auto offset = Fetch(bytes, 40 + index * 40, 8);
		Store(bytes, 40 + index * 40, offset + 40, 8);
	}
	bytes.resize((bytes.size() + 7) & ~std::size_t(7));
	std::memcpy(bytes.data() + directoryEnd, "FUTR", 4);
	Store(bytes, directoryEnd + 4, 7, 2);
	Store(bytes, directoryEnd + 8, bytes.size(), 8);
	Store(bytes, 16, bytes.size(), 8);
	Store(bytes, 24, originalCount + 1, 4);
	MeshAsset loaded;
	Check(ReadMesh(bytes, loaded, error), "Could not skip unknown optional chunk");
	Store(bytes, directoryEnd + 6, 1, 2);
	Check(!ReadMesh(bytes, loaded, error), "Accepted unknown required chunk");
	Store(bytes, directoryEnd + 6, 2, 2);
	Check(!ReadMesh(bytes, loaded, error), "Accepted unknown chunk flag bits");
	Store(bytes, directoryEnd + 6, 0, 2);
	Store(bytes, directoryEnd + 4, 1, 2);
	std::memcpy(bytes.data() + directoryEnd, "VERT", 4);
	Check(!ReadMesh(bytes, loaded, error), "Accepted duplicate chunk tag");
}

void InvalidSkeletonContainers()
{
	std::string error;
	std::vector<std::uint8_t> bytes;
	Check(WriteSkeleton(Rig(), bytes, error), error);
	SkeletonAsset output;
	output.name = "unchanged";
	auto corrupt = bytes;
	const auto clipOffset = static_cast<std::size_t>(Fetch(bytes, 120, 8));
	Store(corrupt, clipOffset + 12, 0xffffffffu, 4);
	Check(!ReadSkeleton(corrupt, output, error), "Accepted animation allocation bomb");
	Check(output.name == "unchanged", "Failed skeleton read modified destination");
	corrupt = bytes;
	Store(corrupt, 96, 4096, 8);
	Check(!ReadSkeleton(corrupt, output, error), "Accepted joint count exceeding its payload");
	LoadLimits limits;
	limits.animationSamples = 139;
	Check(!ReadSkeleton(bytes, output, error, limits), "Ignored animation sample budget");
	corrupt = bytes;
	corrupt.resize(corrupt.size() - 1);
	Check(!ReadSkeleton(corrupt, output, error), "Accepted truncated skeleton");
}

void AnimationReference()
{
	const auto rig = Rig();
	auto mesh = Triangle();
	mesh.skeletonId = rig.id;
	mesh.skin.resize(3, {{{0, 1, 2, 69}}, {{0.25f, 0.25f, 0.25f, 0.25f}}});
	PoseWorkspace pose(rig.joints.size());
	const Matrix *storage = pose.Palette().data();
	std::vector<Vec3> positions(3);
	Check(pose.Sample(rig, 0, 0.5f, false), "Pose sampling failed");
	Check(SkinPositions(mesh, pose.Palette(), positions.data(), positions.size()), "Position skinning failed");
	Check(std::abs(positions[0][0] - 0.25f) < 1e-6f && std::abs(positions[0][1] - 0.5f) < 1e-6f && std::abs(positions[0][2] - 0.75f) < 1e-6f, "Four-weight skin or interpolation is wrong");
	Check(pose.Sample(rig, 0, 100, false), "Clamped pose failed");
	Check(std::abs(pose.Palette()[69][12] - 2) < 1e-6f, "Clamp did not reach final frame");
	Check(pose.Sample(rig, 0, -0.5f, true), "Negative loop sample failed");
	Check(std::abs(pose.Palette()[69][12] - 1) < 1e-6f, "Negative time loop is wrong");
	const auto interruptedPose = pose.LocalPose();
	const Matrix interruptedMatrix = pose.Palette()[69];
	Check(pose.Sample(rig, 0, 1.0f, false, &interruptedPose, 0.0f), "Transition start failed");
	Check(pose.Palette()[69] == interruptedMatrix, "Transition start changed the displayed pose");
	Check(pose.Sample(rig, 0, 1.0f, false, &interruptedPose, 0.5f), "Pose blend failed");
	Check(std::abs(pose.Palette()[69][12] - 1.5f) < 1e-6f, "Local pose blend is incorrect");
	Check(!pose.Sample(rig, 0, 1.0f, false, &interruptedPose, -0.5f), "Accepted invalid blend weight");
	Check(pose.Palette().data() == storage, "Sampling reallocated palette");
	Check(!pose.Sample(rig, 0, std::numeric_limits<float>::infinity(), false), "Accepted infinite sample time");
	Check(!SkinPositions(mesh, pose.Palette(), positions.data(), 2), "Accepted undersized output");
	Transform rotation;
	rotation.rotation = {{0, 0, std::sqrt(0.5f), std::sqrt(0.5f)}};
	const auto point = TransformPoint(TransformMatrix(rotation), {{1, 0, 0}});
	Check(std::abs(point[0]) < 1e-6f && std::abs(point[1] - 1) < 1e-6f, "Matrix convention mismatch");
	auto rotatingRig = Rig();
	rotatingRig.clips[0].samples[139].translation = {{0, 0, 0}};
	rotatingRig.clips[0].samples[139].rotation = rotation.rotation;
	Check(pose.Sample(rotatingRig, 0, 0.5f, false), "Rotational interpolation failed");
	const auto halfway = TransformPoint(pose.Palette()[69], {{1, 0, 0}});
	Check(std::abs(halfway[0] - std::sqrt(0.5f)) < 1e-6f && std::abs(halfway[1] - std::sqrt(0.5f)) < 1e-6f, "Quaternion SLERP is incorrect");
	for (float &component : rotatingRig.clips[0].samples[139].rotation)
	{
		component = -component;
	}
	Check(pose.Sample(rotatingRig, 0, 0.5f, false), "Opposite-sign quaternion sample failed");
	const auto equivalent = TransformPoint(pose.Palette()[69], {{1, 0, 0}});
	Check(std::abs(equivalent[0] - halfway[0]) < 1e-6f && std::abs(equivalent[1] - halfway[1]) < 1e-6f, "Quaternion sign changed the interpolated pose");
}

void IndependentHeadAttachment()
{
	SkeletonAsset body;
	body.id = 101;
	body.name = "body";
	const char *names[] = {"root", "neck", "head", "jaw"};
	for (int index = 0; index < 4; ++index)
	{
		Joint joint;
		joint.name = names[index];
		joint.parent = index - 1;
		joint.inverseBind = TransformMatrix(Transform());
		body.joints.push_back(joint);
	}
	AnimationClip clip;
	clip.name = "idle";
	clip.sampleRate = 1;
	clip.frameCount = 2;
	clip.samples.resize(8);
	clip.samples[4].translation = {{3, 0, 0}};
	clip.samples[5].rotation = {{0, 0, std::sqrt(0.5f), std::sqrt(0.5f)}};
	body.clips.push_back(clip);
	auto head = body;
	head.id = 102;
	head.name = "head";
	head.clips[0].samples[4] = Transform();
	head.clips[0].samples[5] = Transform();
	head.clips[0].samples[6].translation = {{1, 0, 0}};
	head.clips[0].samples[7].translation = {{0, 2, 0}};
	PoseAttachment attachment;
	std::string error;
	Check(attachment.Bind(body, head, "head", error), error);
	PoseWorkspace bodyPose(4);
	PoseWorkspace headPose(4);
	Check(bodyPose.SampleLocal(body, 0, 1, false) && headPose.SampleLocal(head, 0, 1, false), "Attachment sampling failed");
	Check(attachment.Compose(body, bodyPose, head, headPose), "Attachment composition failed");
	const auto jaw = TransformPoint(headPose.Palette()[3], {{0, 0, 0}});
	Check(std::abs(jaw[0] - 1) < 1e-5f && std::abs(jaw[1] - 1) < 1e-5f, "Head lost moving/rotating body ancestors");
	Check(bodyPose.Palette()[2] == headPose.Palette()[2] && bodyPose.Palette()[3] == headPose.Palette()[3], "Head and body seam transforms differ");
	Check(headPose.LocalPose()[0].translation == bodyPose.LocalPose()[0].translation, "Head did not inherit body root motion");
	auto incompatible = head;
	Check(!attachment.Compose(body, bodyPose, incompatible, headPose), "Attachment accepted an unbound skeleton with the same size");
	incompatible.joints[2].rest.translation[0] = 0.01f;
	Check(!attachment.Bind(body, incompatible, "head", error), "Attachment accepted incompatible bind transforms");
	Check(!attachment.Compose(body, bodyPose, head, headPose), "Failed rebind retained an active attachment");
	Check(!attachment.Bind(body, head, "missing", error), "Attachment accepted a missing root");
}

}

int main()
{
	try
	{
		RoundTrips();
		InvalidContainers();
		InvalidData();
		OptionalChunks();
		InvalidSkeletonContainers();
		AnimationReference();
		IndependentHeadAttachment();
		std::cout << "Modern asset round trips, malformed inputs, budgets and animation reference passed" << std::endl;
		return 0;
	}
	catch (const std::exception &exception)
	{
		std::cerr << exception.what() << std::endl;
		return 1;
	}
}
