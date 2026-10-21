#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/ShadowBatchState.h"
#include "render/scene/WorldBatchState.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;

void Require(bool value, const char *message)
{
	if(!value) throw std::runtime_error(message);
}

StageShaderConstants Matrix(float translateX)
{
	StageShaderConstants constants{};
	for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1.0f;
	constants.worldViewProjection[12] = translateX;
	return constants;
}

GLuint WhiteTexture()
{
	const unsigned char pixel[] = {255, 255, 255, 255};
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	Require(texture && glGetError() == GL_NO_ERROR, "white texture setup failed");
	return texture;
}

void MakeMesh(OpenGLRenderBackend &backend, OpenGLMesh *mesh, MeshBatch *outBatch)
{
	Require(mesh != nullptr && outBatch != nullptr, "clip-volume mesh output missing");
	std::vector<WorldVertex> vertices(3);
	vertices[0].x = -0.22f; vertices[0].y = -0.18f;
	vertices[1].x = 0.22f; vertices[1].y = -0.18f;
	vertices[2].x = 0.0f; vertices[2].y = 0.24f;
	for(WorldVertex &vertex : vertices)
	{
		vertex.z = 0.35f; vertex.nz = 1.0f;
		vertex.light[0] = 255; vertex.light[1] = 80; vertex.light[2] = 40; vertex.light[3] = 255;
	}
	std::vector<unsigned int> indices{0, 1, 2};
	std::vector<MeshBatch> batches(1);
	MeshBatch &batch = batches[0];
	batch.materialIndex = 0; batch.firstIndex = 0; batch.indexCount = 3;
	batch.hasBounds = true;
	batch.boundsMin[0] = -0.22f; batch.boundsMin[1] = -0.18f; batch.boundsMin[2] = 0.35f;
	batch.boundsMax[0] = 0.22f; batch.boundsMax[1] = 0.24f; batch.boundsMax[2] = 0.35f;
	batch.descriptor.textureCount = 1; batch.descriptor.writesDepth = true;
	batch.descriptor.cullMode = CullMode::None;
	StageMesh source;
	Require(source.SetData(vertices, indices, batches), "clip-volume mesh setup failed");
	Require(mesh->Upload(&backend, source), "clip-volume mesh upload failed");
	*outBatch = batch;
}

std::array<unsigned char, 4> Pixel()
{
	std::array<unsigned char, 4> pixel{};
	glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
	Require(glGetError() == GL_NO_ERROR, "scene pixel readback failed");
	return pixel;
}

bool IsBlack(const std::array<unsigned char, 4> &pixel)
{
	return pixel[0] < 8 && pixel[1] < 8 && pixel[2] < 8;
}

float MinimumDepth(GLuint texture)
{
	glBindTexture(GL_TEXTURE_2D, texture);
	std::vector<float> depth(256u * 256u);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
	Require(glGetError() == GL_NO_ERROR, "shadow depth readback failed");
	return *std::min_element(depth.begin(), depth.end());
}

void Run(SDL_Window *window)
{
	OpenGLRenderBackend backend;
	Require(backend.Initialize(window, 64, 64, false), "backend initialization failed");
	OpenGLStageRenderer renderer;
	Require(renderer.Initialize(&backend), "stage renderer initialization failed");
	MeshBatch batch{};
	OpenGLMesh mesh;
	MakeMesh(backend, &mesh, &batch);
	WorldBatchState world{};
	world.geometry = batch; world.texturePresent[0] = true; world.baseTextureCount = 1;
	std::vector<WorldBatchState> worldBatches{world};
	const GLuint white = WhiteTexture();
	std::vector<OpenGLBatchTextureSet> textures(1);
	textures[0].stages[0] = white;
	const FramePointLights lights{};

	Require(backend.BeginFrame(), "world frame begin failed");
	backend.Clear(0, 0, 0, 1);
	renderer.ResetStatistics();
	renderer.Draw(&backend, mesh, Matrix(0.0f), lights, worldBatches, true, &textures);
	Require(!IsBlack(Pixel()), "inside bounded world batch did not change the scene");
	Require(renderer.Statistics().submittedDraws == 1 && renderer.Statistics().rejectedBatches == 0,
		"inside bounded world batch did not submit exactly once");
	backend.Clear(0, 0, 0, 1);
	renderer.ResetStatistics();
	renderer.Draw(&backend, mesh, Matrix(3.0f), lights, worldBatches, true, &textures);
	Require(IsBlack(Pixel()), "outside bounded world batch changed the scene");
	Require(renderer.Statistics().submittedDraws == 0 && renderer.Statistics().rejectedBatches == 1,
		"outside bounded world batch was not rejected");
	backend.Clear(0, 0, 0, 1);
	renderer.ResetStatistics();
	renderer.Draw(&backend, mesh, Matrix(0.0f), lights, worldBatches, true, &textures);
	Require(!IsBlack(Pixel()), "matrix change back inside did not restore bounded world rendering");
	backend.EndFrame();

	OpenGLShadowMap shadows;
	Require(shadows.Initialize(256), "shadow target initialization failed");
	ShadowBatchState shadow{};
	shadow.geometry = batch; shadow.hasBaseTexture = true;
	std::vector<ShadowBatchState> shadowBatches{shadow};
	renderer.ResetStatistics();
	shadows.BeginCascade(0);
	renderer.DrawShadow(mesh, Matrix(0.0f), shadowBatches, &textures);
	shadows.EndCascades();
	const float insideDepth = MinimumDepth(shadows.DepthTextures()[0]);
	Require(insideDepth < 0.99f && renderer.Statistics().shadowDraws == 1,
		"inside bounded shadow batch did not write cascade depth");
	renderer.ResetStatistics();
	shadows.BeginCascade(0);
	renderer.DrawShadow(mesh, Matrix(3.0f), shadowBatches, &textures);
	shadows.EndCascades();
	const float outsideDepth = MinimumDepth(shadows.DepthTextures()[0]);
	Require(outsideDepth > 0.999f && renderer.Statistics().shadowDraws == 0,
		"shadow culling matrix did not leave the cascade depth clear");
	renderer.ResetStatistics();
	shadows.BeginCascade(0);
	renderer.DrawShadow(mesh, Matrix(0.0f), shadowBatches, &textures);
	shadows.EndCascades();
	Require(MinimumDepth(shadows.DepthTextures()[0]) == insideDepth && renderer.Statistics().shadowDraws == 1,
		"returning shadow matrix did not restore cascade depth");
	Require(glGetError() == GL_NO_ERROR, "clip-volume integration emitted GL error");

	shadows.Shutdown(); glDeleteTextures(1, &white); mesh.Shutdown(); renderer.Shutdown(); backend.Shutdown();
}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Clip volume render", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
	int result = 0;
	try { Run(window); } catch(const std::exception &error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
	SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
	return result;
}
