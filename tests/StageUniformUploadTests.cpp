#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/WorldBatchState.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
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

constexpr unsigned int kBatchCount = 256;

void Require(bool value, const char *message)
{
	if(!value)
		throw std::runtime_error(message);
}

StageShaderConstants IdentityConstants()
{
	StageShaderConstants constants{};
	for(int axis = 0; axis < 4; ++axis)
		constants.worldViewProjection[axis * 5] = 1.0f;
	return constants;
}

std::uint64_t HashPixels()
{
	std::array<unsigned char, 64 * 64 * 4> pixels{};
	glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
	Require(glGetError() == GL_NO_ERROR, "pixel readback failed");
	std::uint64_t hash = 1469598103934665603ull;
	for(unsigned char value : pixels)
		hash = (hash ^ value) * 1099511628211ull;
	return hash;
}

GLuint MakeWhiteTexture()
{
	GLuint texture = 0;
	const unsigned char white[] = {255, 255, 255, 255};
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
	Require(texture && glGetError() == GL_NO_ERROR, "white texture creation failed");
	return texture;
}

struct Workload
{
	OpenGLMesh mesh;
	std::vector<WorldBatchState> batches;
	std::vector<OpenGLBatchTextureSet> textures;
};

void MakeWorkload(Workload *result, unsigned int variationPeriod)
{
	Require(result != nullptr, "missing workload");
	std::vector<MeshBatch> meshBatches(kBatchCount);
	result->batches.resize(kBatchCount);
	result->textures.resize(kBatchCount);
	for(unsigned int index = 0; index < kBatchCount; ++index)
	{
		MeshBatch &batch = meshBatches[index];
		batch.materialIndex = 0;
		batch.firstIndex = 0;
		batch.indexCount = 3;
		batch.descriptor.textureCount = 1;
		batch.descriptor.writesDepth = true;
		batch.descriptor.cullMode = CullMode::None;
		WorldBatchState &state = result->batches[index];
		state.geometry = batch;
		state.geometry.legacyMaterial = nullptr;
		state.texturePresent[0] = true;
		state.baseTextureCount = 1;
		if(variationPeriod)
		{
			const unsigned int group = index / variationPeriod;
			// The first group matches the stable workload's state: a two-sided
			// cut-out also transmits light, a different constant.
			state.alphaTest = (group % 3u) == 1;
			state.uvOffset[0][0] = static_cast<float>(group % 16u) / 16.0f;
			state.uvOffset[0][1] = static_cast<float>(group / 16u) / 16.0f;
		}
	}
}

void UploadWorkload(OpenGLRenderBackend &backend, Workload *workload)
{
	Require(workload != nullptr, "missing workload");
	std::vector<WorldVertex> vertices(3);
	vertices[0].x = -0.45f; vertices[0].y = -0.35f;
	vertices[1].x = 0.45f; vertices[1].y = -0.35f;
	vertices[2].x = 0.0f; vertices[2].y = 0.45f;
	for(WorldVertex &vertex : vertices)
	{
		vertex.z = 0.4f; vertex.nz = 1.0f;
		vertex.light[0] = 160; vertex.light[1] = 210; vertex.light[2] = 255; vertex.light[3] = 255;
	}
	std::vector<unsigned int> indices{0, 1, 2};
	std::vector<MeshBatch> batches;
	batches.reserve(workload->batches.size());
	for(const WorldBatchState &state : workload->batches)
		batches.push_back(state.geometry);
	StageMesh source;
	Require(source.SetData(vertices, indices, batches), "uniform workload upload source failed");
	Require(workload->mesh.Upload(&backend, source), "uniform workload GPU upload failed");
}

struct Measurement { double submitMs = 0; double gpuMs = 0; DrawStatistics statistics{}; std::uint64_t hash = 0; };

Measurement Run(OpenGLRenderBackend &backend, OpenGLStageRenderer &renderer,
	Workload &workload, GLuint white, unsigned int repetitions, const char *label,
	bool printSamples, std::uint64_t *clearHash)
{
	const StageShaderConstants constants = IdentityConstants();
	const FramePointLights lights{};
	for(OpenGLBatchTextureSet &set : workload.textures)
		set.stages[0] = white;
	Measurement measurement{};
	for(unsigned int repeat = 0; repeat < repetitions; ++repeat)
	{
		Require(backend.BeginFrame(), "backend BeginFrame failed");
		backend.Clear(0, 0, 0, 1);
		if(clearHash && repeat == 0)
			*clearHash = HashPixels();
		renderer.ResetStatistics();
		GLuint query = 0;
		glGenQueries(1, &query);
		const auto start = std::chrono::steady_clock::now();
		glBeginQuery(GL_TIME_ELAPSED, query);
		renderer.Draw(&backend, workload.mesh, constants, lights, workload.batches, true, &workload.textures);
		glEndQuery(GL_TIME_ELAPSED);
		const auto submitted = std::chrono::steady_clock::now();
		glFinish();
		GLuint64 gpuNs = 0;
		glGetQueryObjectui64v(query, GL_QUERY_RESULT, &gpuNs);
		glDeleteQueries(1, &query);
		Require(glGetError() == GL_NO_ERROR, "uniform workload draw failed");
		measurement.submitMs = std::chrono::duration<double, std::milli>(submitted - start).count();
		measurement.gpuMs = static_cast<double>(gpuNs) / 1000000.0;
		measurement.statistics = renderer.Statistics();
		measurement.hash = HashPixels();
		if(printSamples)
			std::printf("stage-uniform-upload case=%s sample=%u batches=%u submit_ms=%.3f gpu_ms=%.3f uploads=%llu bytes=%llu draws=%llu hash=%016llx\n",
				label, repeat + 1, kBatchCount, measurement.submitMs, measurement.gpuMs,
				static_cast<unsigned long long>(measurement.statistics.constantBufferUpdates),
				static_cast<unsigned long long>(measurement.statistics.constantBufferBytes),
				static_cast<unsigned long long>(measurement.statistics.submittedDraws),
				static_cast<unsigned long long>(measurement.hash));
		backend.EndFrame();
	}
	return measurement;
}

// Exercise actual shader output, storage lifetime and binding changes. The
// white-texture benchmark alone cannot detect stale UV/alpha constants.
void VerifyStateTransitions(OpenGLRenderBackend &backend, OpenGLStageRenderer &renderer,
    Workload &workload)
{
    Require(renderer.Initialize(&backend), "renderer reset failed");
    std::vector<WorldBatchState> batches(1, workload.batches.front());
    std::vector<OpenGLBatchTextureSet> textures(1);
    const GLuint texture = MakeWhiteTexture();
    const unsigned char texels[] = {255, 0, 0, 128, 0, 255, 0, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
    textures[0].stages[0] = texture;
    StageShaderConstants constants = IdentityConstants();
    constants.alphaRef = 0.75f;
    const FramePointLights lights{};
    using Pixel = std::array<unsigned char, 4>;
    auto draw = [&](OpenGLStageRenderer &target, float u, bool alphaTest)
    {
        batches[0].uvOffset[0][0] = u;
        batches[0].alphaTest = alphaTest;
        backend.Clear(0, 0, 0, 1);
        target.ResetStatistics();
        target.Draw(&backend, workload.mesh, constants, lights, batches, true, &textures);
        Pixel pixel{};
        glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        Require(glGetError() == GL_NO_ERROR, "state transition emitted a GL error");
        return pixel;
    };
    const auto red = draw(renderer, 0.0f, false);
    Require(red[0] > 100 && red[1] == 0, "first upload did not render red texel");
    Require(renderer.Statistics().constantBufferUpdates == 1, "first upload missing");
    Require(draw(renderer, 0.0f, false) == red, "identical constants changed pixels");
    Require(renderer.Statistics().constantBufferUpdates == 0, "duplicate upload not eliminated");
    const auto green = draw(renderer, 1.0f, false);
    Require(green[0] == 0 && green[1] > 100, "UV mutation did not reach shader");
    Require(renderer.Statistics().constantBufferUpdates == 1, "UV mutation not uploaded");
    Require(draw(renderer, 0.0f, false) == red, "A/B/A transition retained stale UV");
    Require(renderer.Statistics().constantBufferUpdates == 1, "A/B/A upload missing");
    const auto cutout = draw(renderer, 0.0f, true);
    Require(cutout == Pixel{0, 0, 0, 255}, "alpha threshold did not discard red texel");
    Require(renderer.Statistics().constantBufferUpdates == 1, "alpha mutation not uploaded");
    Require(draw(renderer, 0.0f, false) == red, "alpha restoration failed");

    // Another renderer owns another buffer and overwrites binding point zero.
    // Matching bytes permit skipping upload, but never permit skipping rebinding.
    OpenGLStageRenderer other;
    Require(other.Initialize(&backend), "second renderer initialization failed");
    Require(draw(other, 1.0f, false) == green, "second renderer fixture failed");
    Require(draw(renderer, 0.0f, false) == red, "cached buffer was not rebound");
    Require(renderer.Statistics().constantBufferUpdates == 0, "binding change forced unnecessary upload");
    other.Shutdown();

    // Shadow and color programs share the same buffer: cache contents must
    // follow both writers, including returning from a different light matrix.
    auto shadowConstants = constants;
    shadowConstants.worldViewProjection[12] = 0.25f;
    renderer.DrawShadow(workload.mesh, shadowConstants, {});
    Require(draw(renderer, 0.0f, false) == red, "shadow-to-color transition retained shadow constants");
    Require(renderer.Statistics().constantBufferUpdates == 1, "shadow-to-color upload missing");

    renderer.Shutdown();
    Require(renderer.Initialize(&backend), "renderer recreation failed");
    Require(draw(renderer, 0.0f, false) == red, "recreated buffer retained stale cache");
    Require(renderer.Statistics().constantBufferUpdates == 1, "recreated buffer was not uploaded");
    glDeleteTextures(1, &texture);
}

void Test(SDL_Window *window, bool benchmark)
{
	OpenGLRenderBackend backend;
	Require(backend.Initialize(window, 64, 64, false), "backend initialization failed");
	OpenGLStageRenderer renderer;
	Require(renderer.Initialize(&backend), "stage renderer initialization failed");
	Workload same;
	Workload varying;
	Workload mixed;
	MakeWorkload(&same, 0);
	MakeWorkload(&varying, 1);
	MakeWorkload(&mixed, 8);
	UploadWorkload(backend, &same);
	UploadWorkload(backend, &varying);
	UploadWorkload(backend, &mixed);
	const GLuint white = MakeWhiteTexture();
	for(unsigned int warmup = 0; warmup < 10; ++warmup)
	{
		Run(backend, renderer, same, white, 1, "stable", false, nullptr);
		Run(backend, renderer, varying, white, 1, "varying", false, nullptr);
		Run(backend, renderer, mixed, white, 1, "mixed", false, nullptr);
	}
	const unsigned int repetitions = benchmark ? 5 : 1;
	std::uint64_t clearHash = 0;
	const Measurement stable = Run(backend, renderer, same, white, repetitions, "stable", benchmark, &clearHash);
	const Measurement changed = Run(backend, renderer, varying, white, repetitions, "varying", benchmark, nullptr);
	const Measurement grouped = Run(backend, renderer, mixed, white, repetitions, "mixed", benchmark, nullptr);
	Require(stable.statistics.submittedDraws == kBatchCount && changed.statistics.submittedDraws == kBatchCount,
		"uniform workload did not submit every textured batch");
	Require(grouped.statistics.submittedDraws == kBatchCount,
		"mixed uniform workload did not submit every textured batch");
	Require(stable.hash != clearHash && changed.hash != clearHash && grouped.hash != clearHash,
		"white-texture workload did not change the cleared framebuffer");
	if(!benchmark)
	{
		Require(stable.statistics.constantBufferUpdates == 1, "stable batches were not deduplicated");
		Require(changed.statistics.constantBufferUpdates == kBatchCount - 1,
			"changed batches were skipped or identical boundary was uploaded");
		Require(grouped.statistics.constantBufferUpdates == kBatchCount / 8, "mixed batches were not deduplicated");
		VerifyStateTransitions(backend, renderer, same);
	}
	glDeleteTextures(1, &white);
	same.mesh.Shutdown(); varying.mesh.Shutdown(); mixed.mesh.Shutdown(); renderer.Shutdown(); backend.Shutdown();
}
}

int main(int argc, char **argv)
{
	const bool benchmark = argc == 2 && std::string(argv[1]) == "--benchmark";
	if(argc > 1 && !benchmark) return 2;
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Stage uniform uploads", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
	int result = 0;
	try { Test(window, benchmark); } catch(const std::exception &error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
	SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
	return result;
}
