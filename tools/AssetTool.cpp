#include "AssetPipeline/Animation.h"
#include "Assets/AssetIO.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace
{

using namespace Priston::Assets;

void Require(bool success, const std::string &error)
{
	if (!success)
	{
		throw std::runtime_error(error);
	}
}

void JsonString(const std::string &value)
{
	std::cout << '"';
	for (unsigned char character : value)
	{
		if (character == '"' || character == '\\')
		{
			std::cout << '\\' << character;
		}
		else if (character < 32)
		{
			const char *hex = "0123456789abcdef";
			std::cout << "\\u00" << hex[character >> 4] << hex[character & 15];
		}
		else
		{
			std::cout << character;
		}
	}
	std::cout << '"';
}

void PrintMesh(const MeshAsset &mesh)
{
	std::cout << "{\"name\":";
	JsonString(mesh.name);
	std::cout << ",\"id\":\"" << mesh.id << "\",\"skeleton_id\":\"" << mesh.skeletonId << "\",\"vertices\":" << mesh.vertices.size();
	std::cout << ",\"triangles\":" << mesh.indices.size() / 3 << ",\"primitives\":" << mesh.primitives.size() << ",\"skin_vertices\":" << mesh.skin.size();
	std::cout << ",\"materials\":[";
	for (std::size_t index = 0; index < mesh.materials.size(); ++index)
	{
		if (index != 0)
		{
			std::cout << ',';
		}
		const auto &material = mesh.materials[index];
		std::cout << "{\"name\":";
		JsonString(material.name);
		std::cout << ",\"metallic\":" << material.metallic << ",\"roughness\":" << material.roughness << ",\"textures\":[";
		for (std::size_t slot = 0; slot < material.textures.size(); ++slot)
		{
			if (slot != 0)
			{
				std::cout << ',';
			}
			JsonString(material.textures[slot]);
		}
		std::cout << "]}";
	}
	std::cout << "]}" << std::endl;
}

void SaveBytes(const char *path, const std::vector<std::uint8_t> &bytes)
{
	std::ofstream stream(path, std::ios::binary | std::ios::trunc);
	stream.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	stream.close();
	Require(static_cast<bool>(stream), std::string("Cannot write asset: ") + path);
}

float ParseSeconds(const char *text)
{
	std::size_t consumed = 0;
	const float value = std::stof(text, &consumed);
	Require(consumed == std::string(text).size() && std::isfinite(value), "Invalid sample time");
	return value;
}

void PrintSample(const MeshAsset &mesh, const SkeletonAsset &rig, float seconds, std::size_t clip)
{
	PoseWorkspace pose(rig.joints.size());
	std::vector<Vec3> positions(mesh.vertices.size());
	Require(pose.Sample(rig, clip, seconds, false), "Cannot sample requested animation clip");
	Require(SkinPositions(mesh, pose.Palette(), positions.data(), positions.size()), "Cannot skin mesh positions");
	std::cout << "{\"positions\":[";
	for (std::size_t index = 0; index < positions.size(); ++index)
	{
		if (index != 0)
		{
			std::cout << ',';
		}
		const Vec3 &point = positions[index];
		std::cout << '[' << point[0] << ',' << point[1] << ',' << point[2] << ']';
	}
	std::cout << "]}" << std::endl;
}

void Benchmark(const MeshAsset &mesh, const SkeletonAsset &rig, const char *iterationText)
{
	std::size_t consumed = 0;
	const auto iterations = std::stoul(iterationText, &consumed);
	Require(consumed == std::string(iterationText).size() && iterations > 0 && iterations <= 1000000, "Iterations must be in [1, 1000000]");
	PoseWorkspace pose(rig.joints.size());
	std::vector<Vec3> positions(mesh.vertices.size());
	std::vector<double> timings;
	double checksum = 0;
	for (unsigned run = 0; run < 6; ++run)
	{
		const auto start = std::chrono::steady_clock::now();
		for (unsigned long iteration = 0; iteration < iterations; ++iteration)
		{
			const float seconds = static_cast<float>(iteration % 1000) / 60;
			if (!pose.Sample(rig, 0, seconds, true) || !SkinPositions(mesh, pose.Palette(), positions.data(), positions.size()))
			{
				throw std::runtime_error("Benchmark animation evaluation failed");
			}
			checksum += positions[iteration % positions.size()][1];
		}
		const double microseconds = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / iterations;
		if (run != 0)
		{
			timings.push_back(microseconds);
		}
	}
	std::sort(timings.begin(), timings.end());
	std::cout << "{\"kernel\":\"portable-reference-pose-and-position-skin\",\"iterations_per_run\":" << iterations;
	std::cout << ",\"runs\":5,\"joints\":" << rig.joints.size() << ",\"vertices\":" << mesh.vertices.size();
	std::cout << ",\"microseconds_min\":" << timings.front() << ",\"microseconds_median\":" << timings[2] << ",\"microseconds_max\":" << timings.back();
	std::cout << ",\"checksum\":" << checksum << '}' << std::endl;
}

void CheckAttachment(const SkeletonAsset &body, const SkeletonAsset &head, const char *root)
{
	std::string error;
	PoseAttachment attachment;
	Require(attachment.Bind(body, head, root, error), error);
	PoseWorkspace bodyPose(body.joints.size());
	PoseWorkspace headPose(head.joints.size());
	PoseWorkspace reference(body.joints.size());
	float maximumError = 0;
	std::size_t sampleCount = 0;
	for (std::size_t index = 0; index < body.clips.size(); ++index)
	{
		const auto &clip = body.clips[index];
		const auto found = std::find_if(head.clips.begin(), head.clips.end(), [&clip](const AnimationClip &candidate)
		{
			return candidate.name == clip.name;
		});
		Require(found != head.clips.end(), "Head is missing a body clip");
		const auto headIndex = static_cast<std::size_t>(found - head.clips.begin());
		const float headDuration = static_cast<float>(found->frameCount - 1) / found->sampleRate;
		for (std::uint32_t frame = 0; frame < clip.frameCount; ++frame)
		{
			const float seconds = static_cast<float>(frame) / clip.sampleRate;
			const float phase = clip.frameCount > 1 ? static_cast<float>(frame) / (clip.frameCount - 1) : 0;
			Require(reference.Sample(body, index, seconds, false), "Reference sampling failed");
			Require(bodyPose.SampleLocal(body, index, seconds, false) && headPose.SampleLocal(head, headIndex, phase * headDuration, false), "Head sampling failed");
			Require(attachment.Compose(body, bodyPose, head, headPose), "Attachment composition failed");
			for (std::size_t joint = 0; joint < body.joints.size(); ++joint)
			{
				for (std::size_t component = 0; component < 16; ++component)
				{
					maximumError = std::max(maximumError, std::abs(reference.Palette()[joint][component] - bodyPose.Palette()[joint][component]));
				}
			}
			++sampleCount;
		}
	}
	Require(maximumError <= 0.0001f, "Separating the head changed the synchronized body pose");
	std::cout << "{\"samples\":" << sampleCount << ",\"maximum_palette_error\":" << maximumError << '}' << std::endl;
}

}

int main(int argc, char **argv)
{
	try
	{
		std::cout << std::setprecision(9);
		Require(argc >= 3, "Usage: PristonAssetTool inspect MESH | skeleton RIG | sample MESH RIG SECONDS [CLIP] | benchmark MESH RIG ITERATIONS | rewrite-mesh INPUT OUTPUT | rewrite-rig INPUT OUTPUT");
		const std::string command = argv[1];
		std::string error;
		if (command == "attachment")
		{
			Require(argc == 5, "Usage: PristonAssetTool attachment BODY.smb HEAD.smb ROOT");
			SkeletonAsset body;
			SkeletonAsset head;
			Require(LoadSkeleton(argv[2], body, error) && LoadSkeleton(argv[3], head, error), error);
			CheckAttachment(body, head, argv[4]);
			return 0;
		}
		if (command == "skeleton" || command == "rewrite-rig")
		{
			Require(argc == (command == "skeleton" ? 3 : 4), "Invalid argument count");
			SkeletonAsset rig;
			Require(LoadSkeleton(argv[2], rig, error), error);
			if (command == "rewrite-rig")
			{
				std::vector<std::uint8_t> bytes;
				Require(WriteSkeleton(rig, bytes, error), error);
				SaveBytes(argv[3], bytes);
			}
			std::cout << "{\"joints\":" << rig.joints.size() << ",\"clips\":" << rig.clips.size() << '}' << std::endl;
			return 0;
		}
		Require(command == "inspect" || command == "sample" || command == "benchmark" || command == "rewrite-mesh", "Unknown command");
		int requiredArguments = 5;
		if (command == "inspect")
		{
			requiredArguments = 3;
		}
		else if (command == "rewrite-mesh")
		{
			requiredArguments = 4;
		}
		Require(argc == requiredArguments || (command == "sample" && argc == 6), "Invalid argument count");
		MeshAsset mesh;
		Require(LoadMesh(argv[2], mesh, error), error);
		if (command == "inspect")
		{
			PrintMesh(mesh);
			return 0;
		}
		if (command == "rewrite-mesh")
		{
			std::vector<std::uint8_t> bytes;
			Require(WriteMesh(mesh, bytes, error), error);
			SaveBytes(argv[3], bytes);
			PrintMesh(mesh);
			return 0;
		}
		SkeletonAsset rig;
		Require(LoadSkeleton(argv[3], rig, error), error);
		Require(ValidateBinding(mesh, rig, error), error);
		if (command == "sample")
		{
			std::size_t clip = 0;
			if (argc == 6)
			{
				std::size_t consumed = 0;
				clip = std::stoul(argv[5], &consumed);
				Require(consumed == std::string(argv[5]).size() && clip < rig.clips.size(), "Invalid clip index");
			}
			PrintSample(mesh, rig, ParseSeconds(argv[4]), clip);
		}
		else
		{
			Benchmark(mesh, rig, argv[4]);
		}
		return 0;
	}
	catch (const std::exception &exception)
	{
		std::cerr << exception.what() << std::endl;
		return 1;
	}
}
