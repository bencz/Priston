#include "render/resources/CaptureImage.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
using Pixels = std::vector<unsigned char>;
using Pixel = std::array<unsigned char, 4>;

constexpr unsigned int kBatchCount = 256;
constexpr int kSize = 64;
// The scroll animation's offset is ((renderTime >> 6) & 255) / 256.
constexpr DWORD kHalfScroll = 128u << 6;

void Require(bool value, const char *message)
{
	if(!value)
		throw std::runtime_error(message);
}

struct TemporaryFile
{
	std::filesystem::path path;
	~TemporaryFile() { std::error_code error; std::filesystem::remove(path, error); }
};

std::filesystem::path TemporaryPath(const char *extension)
{
	static unsigned int counter = 0;
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count() % 1000000;
	return std::filesystem::temp_directory_path() /
		("pt-uniform-" + std::to_string(stamp) + "-" + std::to_string(++counter) + extension);
}

// Uncompressed 32-bit top-left TGA: the world loader keeps its alpha.
void WriteTga(const std::filesystem::path &path, int width, int height, const std::vector<unsigned char> &rgba)
{
	std::vector<unsigned char> bytes(18, 0);
	bytes[2] = 2;
	bytes[12] = static_cast<unsigned char>(width);
	bytes[13] = static_cast<unsigned char>(width >> 8);
	bytes[14] = static_cast<unsigned char>(height);
	bytes[15] = static_cast<unsigned char>(height >> 8);
	bytes[16] = 32;
	bytes[17] = 0x28;
	for(std::size_t texel = 0; texel + 3 < rgba.size(); texel += 4)
		bytes.insert(bytes.end(), {rgba[texel + 2], rgba[texel + 1], rgba[texel], rgba[texel + 3]});
	std::ofstream file(path, std::ios::binary);
	file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	Require(file.good(), "fixture texture write failed");
}

struct Material
{
	TextureReference texture{};
	EffectMaterial material{};

	explicit Material(const std::filesystem::path &path)
	{
		const std::string name = path.string();
		Require(name.size() < sizeof(texture.Name), "fixture texture path too long");
		std::strncpy(texture.Name, name.c_str(), sizeof(texture.Name) - 1);
		material.TextureCounter = 1;
		material.smTexture[0] = &texture;
	}
};

StageShaderConstants ViewConstants(float alphaRef)
{
	StageShaderConstants constants{};
	for(int axis = 0; axis < 4; ++axis)
		constants.worldViewProjection[axis * 5] = 1.0f;
	constants.alphaRef = alphaRef;
	return constants;
}

MeshBatch MakeBatch(const Material &material)
{
	MeshBatch batch{};
	batch.indexCount = 3;
	batch.legacyMaterial = &material.material;
	batch.descriptor.textureCount = 1;
	batch.descriptor.cullMode = CullMode::None;
	batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;
	return batch;
}

// The centre of the screen lies inside the triangle; every vertex samples u = 0.25.
StageMesh MakeTriangle(std::vector<MeshBatch> batches)
{
	std::vector<WorldVertex> vertices(3);
	const float positions[3][2] = {{-0.45f, -0.35f}, {0.45f, -0.35f}, {0.0f, 0.45f}};
	for(int index = 0; index < 3; ++index)
	{
		WorldVertex &vertex = vertices[index];
		vertex.x = positions[index][0];
		vertex.y = positions[index][1];
		vertex.z = 0.4f;
		vertex.nz = 1.0f;
		vertex.light[0] = 160; vertex.light[1] = 210; vertex.light[2] = 255; vertex.light[3] = 255;
		vertex.uv[0][0] = 0.25f;
		vertex.uv[0][1] = 0.5f;
	}
	std::vector<unsigned int> indices{0, 1, 2};
	StageMesh mesh;
	Require(mesh.SetData(vertices, indices, batches), "fixture mesh creation failed");
	return mesh;
}

void Upload(ModernRenderSystem &renderer, ModernStageResources &resource, const StageMesh &mesh)
{
	Require(renderer.UploadStageResources(resource, mesh), "fixture GPU upload failed");
	Require(renderer.UpdateStageTextures(resource, 0), "fixture texture upload failed");
	Require(resource.BatchTextures()[0].stages[0] != ModernTextureHandle{}, "fixture texture is not resident");
}

void Begin(ModernRenderSystem &renderer, bool sun = false)
{
	const float black[4] = {0, 0, 0, 1};
	Require(renderer.BeginFrame(kSize, kSize, black), "BeginFrame failed");
	DirectionalShadowFrame shadow{};
	shadow.enabled = sun;
	shadow.strength = 0.7f;
	shadow.lightDirection[0] = 0.8f;
	shadow.lightDirection[1] = 0.7f;
	shadow.lightDirection[2] = 0.2f;
	renderer.SetDirectionalShadowFrame(sun ? &shadow : nullptr);
}

Pixels ReadScene(ModernRenderSystem &renderer)
{
	Pixels pixels;
	int width = 0, height = 0;
	Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
		"scene readback failed");
	return pixels;
}

Pixel Centre(const Pixels &pixels)
{
	const auto *pixel = pixels.data() + (static_cast<std::size_t>(32) * kSize + 32) * 4;
	return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

std::uint64_t Hash(const Pixels &pixels)
{
	std::uint64_t hash = 1469598103934665603ull;
	for(unsigned char value : pixels)
		hash = (hash ^ value) * 1099511628211ull;
	return hash;
}

struct Workload
{
	std::vector<MeshBatch> batches;
	ModernStageResources resource;
};

// Every batch draws the same white triangle. variationPeriod 0 keeps every
// constant equal; otherwise consecutive groups of that many batches differ in
// their scroll offset, and every third group is alpha tested.
void MakeWorkload(ModernRenderSystem &renderer, Workload &workload, const Material &white, unsigned int variationPeriod)
{
	static constexpr unsigned int kScrollStates[] = {0, smTEXSTATE_FS_SCROLL, smTEXSTATE_FS_SCROLL2,
		smTEXSTATE_FS_SCROLL3, smTEXSTATE_FS_SCROLL4, smTEXSTATE_FS_SCROLL5, smTEXSTATE_FS_SCROLL6,
		smTEXSTATE_FS_SCROLL7, smTEXSTATE_FS_SCROLL8, smTEXSTATE_FS_SCROLL9, smTEXSTATE_FS_SCROLL10};
	workload.batches.assign(kBatchCount, MakeBatch(white));
	if(variationPeriod)
		for(unsigned int index = 0; index < kBatchCount; ++index)
		{
			const unsigned int group = index / variationPeriod;
			MeshBatch &batch = workload.batches[index];
			batch.descriptor.textureFormState[0] = kScrollStates[group % std::size(kScrollStates)];
			batch.descriptor.mapOpacity = (group % 3u) == 1;
		}
	Upload(renderer, workload.resource, MakeTriangle(workload.batches));
}

struct Measurement
{
	double frameMs = 0;
	DrawStatistics statistics{};
	Pixels pixels;
};

Measurement Run(ModernRenderSystem &renderer, Workload &workload, unsigned int repetitions, const char *label,
	bool printSamples)
{
	// Opaque white texels pass the threshold of alpha-tested batches.
	const StageShaderConstants constants = ViewConstants(0.5f);
	const FramePointLights lights{};
	Measurement measurement{};
	for(unsigned int repeat = 0; repeat < repetitions; ++repeat)
	{
		const auto start = std::chrono::steady_clock::now();
		Begin(renderer);
		renderer.DrawMesh(workload.resource, constants, lights, 37u << 6, true);
		renderer.CompleteWorld();
		measurement.pixels = ReadScene(renderer);
		measurement.statistics = renderer.Statistics();
		Require(renderer.EndFrame(kSize, kSize), "workload EndFrame failed");
		measurement.frameMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		if(printSamples)
			std::printf("stage-uniform-upload case=%s sample=%u batches=%u frame_ms=%.3f uploads=%llu bytes=%llu draws=%llu hash=%016llx\n",
				label, repeat + 1, kBatchCount, measurement.frameMs,
				static_cast<unsigned long long>(measurement.statistics.constantBufferUpdates),
				static_cast<unsigned long long>(measurement.statistics.constantBufferBytes),
				static_cast<unsigned long long>(measurement.statistics.submittedDraws),
				static_cast<unsigned long long>(Hash(measurement.pixels)));
	}
	return measurement;
}

Pixels ClearFrame(ModernRenderSystem &renderer)
{
	Begin(renderer);
	renderer.CompleteWorld();
	const Pixels pixels = ReadScene(renderer);
	Require(renderer.EndFrame(kSize, kSize), "clear EndFrame failed");
	return pixels;
}

// Actual shader output: the white-texture workload alone cannot detect stale
// UV or alpha constants. The texture is a red texel of alpha 128 beside an
// opaque green one; TGA coverage makes the batch alpha tested.
void VerifyStateTransitions(ModernRenderSystem &renderer, Priston::Platform::NativeWindowHandle window,
	const Material &material, const Pixels &clear)
{
	const StageMesh mesh = MakeTriangle({MakeBatch(material)});
	ModernStageResources resource;
	Upload(renderer, resource, mesh);
	const FramePointLights lights{};
	const auto draw = [&](DWORD renderTime, float alphaRef, bool sun = false)
	{
		Begin(renderer, sun);
		renderer.DrawMesh(resource, ViewConstants(alphaRef), lights, renderTime, true);
		renderer.CompleteWorld();
		const Pixels pixels = ReadScene(renderer);
		const DrawStatistics statistics = renderer.Statistics();
		Require(renderer.EndFrame(kSize, kSize), "state transition EndFrame failed");
		Require(!sun || statistics.shadowDraws > 0, "sun frame drew no shadow casters");
		return pixels;
	};
	// Pixels the triangle covers in a frame, against the cleared scene.
	const auto covered = [&](const Pixels &pixels, std::size_t texel)
	{
		return !std::equal(pixels.begin() + texel * 4, pixels.begin() + texel * 4 + 3, clear.begin() + texel * 4);
	};
	const Pixels red = draw(0, 0.0f);
	const Pixel redCentre = Centre(red);
	Require(redCentre[0] > 100 && redCentre[1] < 30 && redCentre[2] < 30, "first upload did not render red texel");
	Require(draw(0, 0.0f) == red, "identical constants changed pixels");
	const Pixel green = Centre(draw(kHalfScroll, 0.0f));
	Require(green[0] < 30 && green[1] > 100, "UV mutation did not reach shader");
	Require(draw(0, 0.0f) == red, "A/B/A transition retained stale UV");
	Require(draw(0, 0.75f) == clear, "alpha threshold did not discard red texel");
	Require(draw(0, 0.25f) == red, "lower alpha threshold discarded red texel");
	Require(draw(0, 0.0f) == red, "alpha restoration failed");

	// Matching constants after another pipeline drew between them still reach
	// the second draw, which covers the screen quad over the first one.
	Begin(renderer);
	renderer.DrawMesh(resource, ViewConstants(0.0f), lights, 0, true);
	const UiSpriteVertex tl{{24, 24, 0}, {0, 0}, 0xffff0000u}, tr{{40, 24, 0}, {1, 0}, 0xffff0000u};
	const UiSpriteVertex bl{{24, 40, 0}, {0, 1}, 0xffff0000u}, br{{40, 40, 0}, {1, 1}, 0xffff0000u};
	const UiSpriteVertex quad[] = {tl, tr, bl, bl, tr, br};
	renderer.DrawScreenTriangles(-1, quad, 6, UiBlendMode::Opaque, UiDepthMode::Off, UiSamplingMode::Point,
		UiAddressMode::Clamp, UiAddressMode::Clamp, 0.0f, kSize, kSize);
	renderer.DrawMesh(resource, ViewConstants(0.0f), lights, 0, true);
	renderer.CompleteWorld();
	const Pixels interleaved = ReadScene(renderer);
	Require(renderer.EndFrame(kSize, kSize), "interleaved EndFrame failed");
	unsigned int quadOnly = 0;
	for(std::size_t texel = 0; texel < red.size() / 4; ++texel)
	{
		if(covered(red, texel))
			Require(std::equal(red.begin() + texel * 4, red.begin() + texel * 4 + 4, interleaved.begin() + texel * 4),
				"draw after another pipeline lost its matching constants");
		else if(covered(interleaved, texel))
			++quadOnly;
	}
	Require(quadOnly > 0, "interleaved screen quad was not drawn");

	// The shadow pass draws the same mesh through the light's matrix first; the
	// colour pass then covers the camera's silhouette with the red texel.
	const Pixels shadowed = draw(0, 0.0f, true);
	for(std::size_t texel = 0; texel < red.size() / 4; ++texel)
	{
		const unsigned char *pixel = shadowed.data() + texel * 4;
		Require(covered(shadowed, texel) == covered(red, texel) &&
			(!covered(red, texel) || (pixel[0] > 20 && pixel[1] < 10 && pixel[2] < 10)),
			"shadow-to-color transition retained shadow constants");
	}
	Require(draw(0, 0.0f) == red, "color after a shadow frame retained shadow constants");
	resource.Shutdown();

	renderer.Shutdown();
	Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer recreation failed");
	Upload(renderer, resource, mesh);
	Require(draw(0, 0.0f) == red, "recreated renderer retained stale constants");
	resource.Shutdown();
}

void Test(Priston::Platform::NativeWindowHandle window, bool benchmark)
{
	TemporaryFile whiteFile{TemporaryPath(".bmp")};
	Require(Capture::Save(whiteFile.path.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
		"white texture write failed");
	TemporaryFile stateFile{TemporaryPath(".tga")};
	WriteTga(stateFile.path, 2, 1, {255, 0, 0, 128, 0, 255, 0, 255});
	const Material white(whiteFile.path);
	const Material state(stateFile.path);

	ModernRenderSystem renderer;
	Require(renderer.Initialize(window, kSize, kSize, false, 1), "render system initialization failed");
	const Pixels clear = ClearFrame(renderer);
	Workload same, varying, mixed;
	MakeWorkload(renderer, same, white, 0);
	MakeWorkload(renderer, varying, white, 1);
	MakeWorkload(renderer, mixed, white, 8);
	for(unsigned int warmup = 0; warmup < 10; ++warmup)
	{
		Run(renderer, same, 1, "stable", false);
		Run(renderer, varying, 1, "varying", false);
		Run(renderer, mixed, 1, "mixed", false);
	}
	const unsigned int repetitions = benchmark ? 5 : 1;
	const Measurement stable = Run(renderer, same, repetitions, "stable", benchmark);
	const Measurement changed = Run(renderer, varying, repetitions, "varying", benchmark);
	const Measurement grouped = Run(renderer, mixed, repetitions, "mixed", benchmark);
	Require(stable.statistics.submittedDraws == kBatchCount && changed.statistics.submittedDraws == kBatchCount,
		"uniform workload did not submit every textured batch");
	Require(grouped.statistics.submittedDraws == kBatchCount,
		"mixed uniform workload did not submit every textured batch");
	Require(stable.pixels != clear, "white-texture workload did not change the cleared scene");
	Require(changed.pixels == stable.pixels && grouped.pixels == stable.pixels,
		"per-batch constant changes altered the white-texture workload");
	// A batch that changes only its material uploads the draw region alone;
	// each pass writes the view and light regions once.
	const std::uint64_t drawBytes = kStageLightsOffset, restBytes = sizeof(StageShaderConstants) - kStageLightsOffset;
	const std::uint64_t fullUploads =
		(changed.statistics.constantBufferBytes - changed.statistics.constantBufferUpdates * drawBytes) / restBytes;
	Require(changed.statistics.constantBufferBytes ==
				changed.statistics.constantBufferUpdates * drawBytes + fullUploads * restBytes && fullUploads <= 4,
		"per-batch material changes uploaded the view or light regions");
	same.resource.Shutdown(); varying.resource.Shutdown(); mixed.resource.Shutdown();
	if(!benchmark)
		VerifyStateTransitions(renderer, window, state, clear);
	renderer.Shutdown();
}
}

int main(int argc, char **argv)
{
	const bool benchmark = argc == 2 && std::string(argv[1]) == "--benchmark";
	if(argc > 1 && !benchmark) return 2;
	return RunRenderTest(L"Stage uniform uploads", kSize, kSize,
		[&](Priston::Platform::NativeWindowHandle window) { Test(window, benchmark); });
}
