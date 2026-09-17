#include "render/scene/ClipVolume.h"
#include "render/scene/RenderMesh.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;

#if defined(_MSC_VER)
#define PRISTON_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) && !defined(__clang__)
#define PRISTON_NOINLINE __attribute__((noinline, noipa))
#else
#define PRISTON_NOINLINE __attribute__((noinline))
#endif

// Frozen copy of BatchIntersectsClip as it existed before ClipVolume extraction.
PRISTON_NOINLINE bool LegacyIntersectsClip(const MeshBatch &batch, const float *matrix,
	bool zeroToOneDepth)
{
	if(!batch.hasBounds)
		return true;
	for(int plane = 0; plane < 6; ++plane)
	{
		const int axis = plane / 2;
		const float sign = (plane & 1) ? -1.0f : 1.0f;
		const bool nearZero = zeroToOneDepth && plane == 4;
		float distance = nearZero ? matrix[14] : matrix[15] + sign * matrix[12 + axis];
		for(int component = 0; component < 3; ++component)
		{
			const float coefficient = nearZero ? matrix[component * 4 + 2] :
				matrix[component * 4 + 3] + sign * matrix[component * 4 + axis];
			distance += coefficient * (coefficient >= 0 ? batch.boundsMax[component] : batch.boundsMin[component]);
		}
		if(distance < -0.01f)
			return false;
	}
	return true;
}

void Require(bool value, const char *message)
{
	if(!value)
		throw std::runtime_error(message);
}

MeshBatch Bounds(float minX, float minY, float minZ, float maxX, float maxY, float maxZ)
{
	MeshBatch batch{};
	batch.hasBounds = true;
	batch.boundsMin[0] = minX; batch.boundsMin[1] = minY; batch.boundsMin[2] = minZ;
	batch.boundsMax[0] = maxX; batch.boundsMax[1] = maxY; batch.boundsMax[2] = maxZ;
	return batch;
}

std::array<float, 16> Identity()
{
	std::array<float, 16> result{};
	for(int axis = 0; axis < 4; ++axis)
		result[axis * 5] = 1.0f;
	return result;
}

void Compare(const MeshBatch &batch, const float *matrix, bool zeroToOneDepth)
{
	const bool oldResult = LegacyIntersectsClip(batch, matrix, zeroToOneDepth);
	const bool newResult = ClipVolume(matrix, zeroToOneDepth).Intersects(batch);
	Require(oldResult == newResult, "ClipVolume decision differs from frozen legacy culling");
	Require(oldResult == BatchIntersectsClip(batch, matrix, zeroToOneDepth), "one-shot API differs");
}

void TestEquivalence()
{
	const auto identity = Identity();
	MeshBatch unbounded{};
	Compare(unbounded, identity.data(), false);
	Compare(unbounded, identity.data(), true);
	Require(BatchIntersectsClip(unbounded, nullptr, true), "unbounded one-shot API read matrix");
	const auto nearBoundary = Bounds(0, 0, -0.01f, 0, 0, -0.01f);
	Require(ClipVolume(identity.data(), true).Intersects(nearBoundary), "exact tolerance was rejected");
	const float below = std::nextafter(-0.01f, -std::numeric_limits<float>::infinity());
	Require(!ClipVolume(identity.data(), true).Intersects(Bounds(0, 0, below, 0, 0, below)),
		"point beyond tolerance was retained");
	const auto negativeDepth = Bounds(0, 0, -0.5f, 0, 0, -0.5f);
	Require(ClipVolume(identity.data(), false).Intersects(negativeDepth) &&
		!ClipVolume(identity.data(), true).Intersects(negativeDepth), "depth conventions conflated");
	// Exercise exceptional bounds independently of exceptional matrices so one
	// NaN plane cannot hide a mistake on another plane.
	for(float value : {0.0f, -0.0f, std::numeric_limits<float>::infinity(),
		-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
	{
		for(int component = 0; component < 6; ++component)
		{
			auto batch = Bounds(-0.2f, -0.2f, 0.1f, 0.2f, 0.2f, 0.5f);
			(component < 3 ? batch.boundsMin[component] : batch.boundsMax[component - 3]) = value;
			Compare(batch, identity.data(), false);
			Compare(batch, identity.data(), true);
		}
	}
	Compare(Bounds(2, 2, 2, -2, -2, -2), identity.data(), true);

	// Strict legacy tolerance: exactly -0.01 stays visible, any smaller value culls.
	Compare(Bounds(-1.01f, 0, 0, -1.01f, 0, 0), identity.data(), false);
	Compare(Bounds(-1.0101f, 0, 0, -1.0101f, 0, 0), identity.data(), false);
	Compare(Bounds(0, 0, -0.01f, 0, 0, -0.01f), identity.data(), true);
	Compare(Bounds(0, 0, -0.0101f, 0, 0, -0.0101f), identity.data(), true);

	std::array<float, 16> exceptional = identity;
	exceptional[0] = -0.0f;
	exceptional[5] = std::numeric_limits<float>::infinity();
	exceptional[10] = -std::numeric_limits<float>::infinity();
	exceptional[14] = std::numeric_limits<float>::quiet_NaN();
	Compare(Bounds(-2, -2, -2, 2, 2, 2), exceptional.data(), false);
	Compare(Bounds(-2, -2, -2, 2, 2, 2), exceptional.data(), true);

	std::mt19937 random(0xC11F00Du);
	std::uniform_real_distribution<float> values(-4.0f, 4.0f);
	for(unsigned int sample = 0; sample < 20000; ++sample)
	{
		std::array<float, 16> matrix{};
		for(float &value : matrix)
			value = values(random);
		if(sample % 29u == 0) matrix[sample % matrix.size()] = -0.0f;
		if(sample % 43u == 0) matrix[(sample + 3u) % matrix.size()] = std::numeric_limits<float>::infinity();
		if(sample % 71u == 0) matrix[(sample + 7u) % matrix.size()] = std::numeric_limits<float>::quiet_NaN();
		const float x0 = values(random), x1 = values(random);
		const float y0 = values(random), y1 = values(random);
		const float z0 = values(random), z1 = values(random);
		const MeshBatch batch = Bounds(std::fmin(x0, x1), std::fmin(y0, y1), std::fmin(z0, z1),
			std::fmax(x0, x1), std::fmax(y0, y1), std::fmax(z0, z1));
		Compare(batch, matrix.data(), false);
		Compare(batch, matrix.data(), true);
	}
}

std::vector<MeshBatch> MakeWorkload(std::size_t count, const char *kind)
{
	std::vector<MeshBatch> batches;
	batches.reserve(count);
	for(std::size_t index = 0; index < count; ++index)
	{
		const bool outside = std::string(kind) == "outside" ||
			(std::string(kind) == "mixed" && (index & 1u));
		batches.push_back(outside ? Bounds(4, -0.1f, 0.1f, 5, 0.1f, 0.2f) :
			Bounds(-0.1f, -0.1f, 0.1f, 0.1f, 0.1f, 0.2f));
		if(std::string(kind) == "unbounded") batches.back().hasBounds = false;
	}
	return batches;
}

std::size_t FrameCount(std::size_t batches)
{
	if(batches >= 4096) return 500;
	if(batches >= 256) return 4000;
	if(batches >= 8) return 50000;
	return 250000;
}

std::uint64_t CountLegacy(const std::vector<MeshBatch> &batches, const float *input,
	bool zeroToOneDepth, std::size_t frames)
{
	std::array<float, 16> matrix{};
	std::copy(input, input + 16, matrix.begin());
	std::uint64_t hits = 0;
	for(std::size_t frame = 0; frame < frames; ++frame)
	{
		matrix[12] = static_cast<float>(frame % 16) * 0.001f;
		for(const MeshBatch &batch : batches)
			hits += LegacyIntersectsClip(batch, matrix.data(), zeroToOneDepth) ? 1u : 0u;
	}
	return hits;
}

std::uint64_t CountPrepared(const std::vector<MeshBatch> &batches, const float *input,
	bool zeroToOneDepth, std::size_t frames)
{
	std::array<float, 16> matrix{};
	std::copy(input, input + 16, matrix.begin());
	std::uint64_t hits = 0;
	for(std::size_t frame = 0; frame < frames; ++frame)
	{
		matrix[12] = static_cast<float>(frame % 16) * 0.001f;
		const ClipVolume volume(matrix.data(), zeroToOneDepth);
		for(const MeshBatch &batch : batches)
			hits += volume.Intersects(batch) ? 1u : 0u;
	}
	return hits;
}

void Benchmark()
{
	const auto matrix = Identity();
	const std::array<std::size_t, 4> sizes{{1, 8, 256, 4096}};
	const std::array<const char *, 4> kinds{{"inside", "outside", "mixed", "unbounded"}};
	for(std::size_t size : sizes)
	{
		for(const char *kind : kinds)
		{
			const auto batches = MakeWorkload(size, kind);
			const std::size_t frames = FrameCount(size);
			// Warm the same code paths without recording a measurement.
			Require(CountLegacy(batches, matrix.data(), true, frames / 10 + 1) ==
				CountPrepared(batches, matrix.data(), true, frames / 10 + 1), "benchmark warmup mismatch");
			for(unsigned int sample = 0; sample < 5; ++sample)
			{
				const auto oldStart = std::chrono::steady_clock::now();
				const std::uint64_t oldHits = CountLegacy(batches, matrix.data(), true, frames);
				const auto oldEnd = std::chrono::steady_clock::now();
				const auto newStart = std::chrono::steady_clock::now();
				const std::uint64_t newHits = CountPrepared(batches, matrix.data(), true, frames);
				const auto newEnd = std::chrono::steady_clock::now();
				Require(oldHits == newHits, "benchmark checksum mismatch");
				const double oldUs = std::chrono::duration<double, std::micro>(oldEnd - oldStart).count() / frames;
				const double newUs = std::chrono::duration<double, std::micro>(newEnd - newStart).count() / frames;
				std::printf("clip-volume batches=%zu kind=%s sample=%u old_us_frame=%.3f prepared_us_frame=%.3f checksum=%llu\n",
					size, kind, sample + 1, oldUs, newUs, static_cast<unsigned long long>(oldHits));
			}
		}
	}
}
}

int main(int argc, char **argv)
{
	const bool benchmark = argc == 2 && std::string(argv[1]) == "--benchmark";
	if(argc > 1 && !benchmark)
		return 2;
	try
	{
		TestEquivalence();
		if(benchmark)
			Benchmark();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
