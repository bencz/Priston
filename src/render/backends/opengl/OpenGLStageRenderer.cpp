#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "priston_render_shaders.h"

#include <stddef.h>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/diagnostics/Log.h"
#include "render/backends/opengl/OpenGLVertexArray.h"
#include "smLib3d/smType.h"

namespace
{
	constexpr GLuint kStageConstantsBinding = 0;
	constexpr GLuint kBonePaletteBinding = 1;
	constexpr GLuint kActorLightingBinding = 2;
	constexpr GLsizeiptr kBonePaletteBytes =
		static_cast<GLsizeiptr>(Priston::Render::kMaxSkinningBones * 16 * sizeof(float));
	constexpr GLsizeiptr kActorLightingBytes = static_cast<GLsizeiptr>(
		Priston::Render::kMaxSkinningBones * sizeof(Priston::Render::ActorBoneLighting));
	constexpr float kShadowAlphaReference = 60.0f / 255.0f;
	static_assert(Priston::Render::kMaxSkinningBones == 128,
		"Update the GLSL bone palette declaration with the shared renderer contract");

	const char *kShaderVersion = Priston::Render::EmbeddedShaders::opengl_stage_version;

	// One OpenGL declaration mirrors StageShaderConstants for both programs and
	// both shader stages. The three receiver-origin scalars intentionally share the
	// 16-byte slot that starts with uAlphaRef; a std140 vec3 would start a new slot
	// and break the backend-neutral C++/HLSL layout.
	const char *kStageConstantsSource = Priston::Render::EmbeddedShaders::opengl_stage_constants;

	const char *kActorInterfaceSource = Priston::Render::EmbeddedShaders::opengl_actor_interface;

	// Stage and actor colours are produced by smLib3d.  Color_R/G/B/A are signed
	// adjustments added by GeomVertex2D, so the shader applies the same saturated
	// addition instead of treating them as a multiplicative tint.  Lighting that
	// is not present in the game scene must not be invented in this shader.
const char *kVertexShaderSource = Priston::Render::EmbeddedShaders::opengl_stage_vertex;

// Keep derivatives from the unshifted interpolator so animated UV offsets do not
// perturb mip selection.  The same colour/alpha contract is used by D3D11.
const std::string kFragmentShaderText =
    std::string(Priston::Render::EmbeddedShaders::opengl_stage_fragment_interface) +
    Priston::Render::EmbeddedShaders::opengl_shadow_receiver +
    Priston::Render::EmbeddedShaders::opengl_stage_fragment;
const char *kFragmentShaderSource = kFragmentShaderText.c_str();

const char *kSkinnedVertexShaderSource = Priston::Render::EmbeddedShaders::opengl_stage_skinned_vertex;

const char *kShadowVertexShaderSource = Priston::Render::EmbeddedShaders::opengl_shadow_vertex;

const char *kSkinnedShadowVertexShaderSource = Priston::Render::EmbeddedShaders::opengl_shadow_skinned_vertex;

const char *kShadowFragmentShaderSource = Priston::Render::EmbeddedShaders::opengl_shadow_fragment;

bool CheckShader(GLuint shader, const char *label)
{
	GLint ok = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (ok == GL_TRUE)
		return true;

	char log[1024] = {};
	glGetShaderInfoLog(shader, sizeof(log), 0, log);
	Log::getInstance()->output(LOG_ERROR, "OpenGL %s shader compile failed: %s", label, log);
	return false;
}

	bool CheckProgram(GLuint program)
	{
		GLint ok = GL_FALSE;
		glGetProgramiv(program, GL_LINK_STATUS, &ok);
		if(ok == GL_TRUE)
			return true;

		char log[1024] = {};
		glGetProgramInfoLog(program, sizeof(log), 0, log);
		Log::getInstance()->output(LOG_ERROR, "OpenGL stage shader link failed: %s", log);
		return false;
	}

	GLuint CompileShader(GLenum type, const char *source, const char *label,
		const char *additionalInterface = nullptr)
	{
		GLuint shader = glCreateShader(type);
		if(!shader)
			return 0;
		const char *sources[] = {
			kShaderVersion,
			kStageConstantsSource,
			additionalInterface ? additionalInterface : "",
			source
		};
		glShaderSource(shader, static_cast<GLsizei>(sizeof(sources) / sizeof(sources[0])), sources, 0);
		glCompileShader(shader);
		if(!CheckShader(shader, label))
		{
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	// Links a program from a vertex + fragment source, binding the given attribute
	// names to sequential locations 0..n-1 (NULL-terminated list).
	GLuint LinkProgram(const char *vsSource, const char *fsSource, const char *label,
		const char *const *attributes, const char *vertexInterface = nullptr)
	{
		GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vsSource, label, vertexInterface);
		GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fsSource, label);
		if(!vertexShader || !fragmentShader)
		{
			if(vertexShader)
				glDeleteShader(vertexShader);
			if(fragmentShader)
				glDeleteShader(fragmentShader);
			return 0;
		}

		GLuint program = glCreateProgram();
		glAttachShader(program, vertexShader);
		glAttachShader(program, fragmentShader);
		for(int i = 0; attributes && attributes[i]; ++i)
			glBindAttribLocation(program, (GLuint)i, attributes[i]);
		glLinkProgram(program);
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		if(!CheckProgram(program))
		{
			glDeleteProgram(program);
			return 0;
		}
		return program;
	}

	GLuint LinkShadowProgram(const char *vsSource, const char *label, bool skinned)
	{
		GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vsSource, label,
			skinned ? kActorInterfaceSource : nullptr);
		GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER,
			kShadowFragmentShaderSource, label);
		if(!vertexShader || !fragmentShader)
		{
			if(vertexShader)
				glDeleteShader(vertexShader);
			if(fragmentShader)
				glDeleteShader(fragmentShader);
			return 0;
		}

		GLuint program = glCreateProgram();
		glAttachShader(program, vertexShader);
		glAttachShader(program, fragmentShader);
		glBindAttribLocation(program, Priston::Render::OpenGLVertexAttribute::WorldPosition,
			"aPosition");
		glBindAttribLocation(program, skinned
			? Priston::Render::OpenGLVertexAttribute::SkinnedTexCoord
			: Priston::Render::OpenGLVertexAttribute::WorldTexCoord, "aTexCoord0");
		if(skinned)
			glBindAttribLocation(program,
				Priston::Render::OpenGLVertexAttribute::SkinnedBoneIndex, "aBoneIndex");
		glLinkProgram(program);
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);
		if(!CheckProgram(program))
		{
			glDeleteProgram(program);
			return 0;
		}
		return program;
	}

	bool BindUniformBlock(GLuint program, const char *programLabel,
		const char *blockName, GLuint binding, GLint expectedSize)
	{
		const GLuint block = glGetUniformBlockIndex(program, blockName);
		if(block == GL_INVALID_INDEX)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL %s shader is missing uniform block %s", programLabel, blockName);
			return false;
		}

		GLint compiledSize = 0;
		glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_DATA_SIZE, &compiledSize);
		if(compiledSize != expectedSize)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL %s block %s has %d bytes; renderer contract requires %d",
				programLabel, blockName, compiledSize, expectedSize);
			return false;
		}

		glUniformBlockBinding(program, block, binding);
		return true;
	}

	void SetBlendState(Priston::Render::BlendMode blendMode)
	{
		using Priston::Render::BlendMode;
		switch(blendMode)
		{
		case BlendMode::Opaque:
			glDisable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ZERO);
			break;
		case BlendMode::Color:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
			break;
		case BlendMode::Shadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_SRC_COLOR);
			break;
		case BlendMode::Additive:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		case BlendMode::AdditiveColor:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE);
			break;
		case BlendMode::InverseShadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
			break;
		case BlendMode::Alpha:
		case BlendMode::Count:
		default:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		}
	}

	bool BindMaterialTextureStages(const Priston::Render::WorldBatchState &state,
		const Priston::Render::OpenGLBatchTextureSet *textures,
		Priston::Render::StageShaderConstants *constants, GLuint *boundTextures,
		Priston::Render::DrawStatistics *statistics, int opacityStage = -1)
	{
		using namespace Priston::Render;
		if(!textures || !constants)
			return false;

		const MeshBatch &batch = state.geometry;
		unsigned int baseCount = state.baseTextureCount;
		bool enabled[kMaxMaterialTextureStages] = {};
		if(opacityStage >= 0)
		{
			if(static_cast<unsigned int>(opacityStage) >= kMaxMaterialTextureStages ||
				!state.texturePresent[opacityStage] ||
				!textures->stages[opacityStage])
				return false;
			enabled[opacityStage] = true;
		}
		else
		{
			if(baseCount == 0 || !state.texturePresent[0] || !textures->stages[0])
				return false;
			for(unsigned int stage = 0; stage < baseCount; ++stage)
			{
				if(!state.texturePresent[stage] || !textures->stages[stage])
					break;
				enabled[stage] = true;
			}
		}

		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const GLuint textureId = enabled[stage] ? textures->stages[stage] : 0;
			if(!boundTextures || boundTextures[stage] != textureId)
			{
				glActiveTexture(GL_TEXTURE0 + stage);
				glBindTexture(GL_TEXTURE_2D, textureId);
				if(boundTextures)
					boundTextures[stage] = textureId;
				if(statistics)
					++statistics->textureBindings;
			}
			const float uOffset = enabled[stage] ? state.uvOffset[stage][0] : 0.0f;
			const float vOffset = enabled[stage] ? state.uvOffset[stage][1] : 0.0f;
			const TextureOperation operation = opacityStage >= 0 ? TextureOperation::Modulate
				: batch.descriptor.textureOperation[stage];
			constants->textureStages[stage][0] = uOffset;
			constants->textureStages[stage][1] = vOffset;
			constants->textureStages[stage][2] = enabled[stage] ? 1.0f : 0.0f;
			constants->textureStages[stage][3] = enabled[stage]
				? static_cast<float>(static_cast<unsigned int>(operation)) : 0.0f;
		}
		glActiveTexture(GL_TEXTURE0);
		return true;
	}

	void UploadUniformBuffer(GLuint buffer, const void *data, GLsizeiptr size,
		Priston::Render::DrawStatistics *statistics, bool actorPalette = false)
	{
		glBindBuffer(GL_UNIFORM_BUFFER, buffer);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, size, data);
		if(!statistics)
			return;
		if(actorPalette)
		{
			++statistics->actorPaletteUpdates;
			statistics->actorPaletteBytes += static_cast<std::uint64_t>(size);
		}
		else
		{
			++statistics->constantBufferUpdates;
			statistics->constantBufferBytes += static_cast<std::uint64_t>(size);
		}
	}
}

namespace Priston
{
namespace Render
{
		OpenGLStageRenderer::OpenGLStageRenderer() :
			program_(0),
			stageConstantsBuffer_(0),
			bonePaletteBuffer_(0),
			actorLightingBuffer_(0),
			shadowProgram_(0),
			skinnedShadowProgram_(0),
			skinnedProgram_(0)
		{
		}

	OpenGLStageRenderer::~OpenGLStageRenderer()
	{
		Shutdown();
	}

	bool OpenGLStageRenderer::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();

		// Unconditional GL info dump so we always know the driver (llvmpipe vs a
		// real GPU) and GLSL version, independent of any feature detection.
		Log::getInstance()->output(LOG_DEBUG, "OpenGL info: vendor=%s renderer=%s version=%s glsl=%s", (const char *)glGetString(GL_VENDOR) ? (const char *)glGetString(GL_VENDOR) : "(null)",
								   (const char *)glGetString(GL_RENDERER) ? (const char *)glGetString(GL_RENDERER) : "(null)", (const char *)glGetString(GL_VERSION) ? (const char *)glGetString(GL_VERSION) : "(null)",
								   (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION) ? (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION) : "(null)");

		const char *stageAttribs[] = {"aPosition", "aLight", "aTexCoord0", "aTexCoord1",
			"aTexCoord2", "aTexCoord3", "aTexCoord4", "aTexCoord5", "aTexCoord6", "aTexCoord7", 0};
		program_ = LinkProgram(kVertexShaderSource, kFragmentShaderSource, "stage", stageAttribs);
		if (!program_)
			return false;

		// Actors share the material fragment shader and add the bone transform and
		// compact directional-light palettes.
		const char *skinnedAttribs[] = {"aPosition", "aNormal", "aBoneIndex", "aTexCoord0", "aTexCoord1",
			"aTexCoord2", "aTexCoord3", "aTexCoord4", "aTexCoord5", "aTexCoord6", "aTexCoord7", 0};
		skinnedProgram_ = LinkProgram(kSkinnedVertexShaderSource, kFragmentShaderSource,
			"skinned", skinnedAttribs, kActorInterfaceSource);
		if(!skinnedProgram_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL stage initialization failed: actor shader is unavailable");
			Shutdown();
			return false;
		}
		shadowProgram_ = LinkShadowProgram(kShadowVertexShaderSource,
			"stage shadow", false);
		skinnedShadowProgram_ = LinkShadowProgram(kSkinnedShadowVertexShaderSource,
			"skinned shadow", true);
		if(!shadowProgram_ || !skinnedShadowProgram_)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL shadow shader initialization failed");
			Shutdown();
			return false;
		}

		GLint maxUniformBlockSize = 0;
		glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &maxUniformBlockSize);
		if(maxUniformBlockSize < static_cast<GLint>(sizeof(StageShaderConstants)) ||
			maxUniformBlockSize < static_cast<GLint>(kBonePaletteBytes) ||
			maxUniformBlockSize < static_cast<GLint>(kActorLightingBytes))
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL uniform blocks support %d bytes; stage=%u, bone palette=%u and actor lighting=%u are required",
				maxUniformBlockSize, static_cast<unsigned int>(sizeof(StageShaderConstants)),
				static_cast<unsigned int>(kBonePaletteBytes),
				static_cast<unsigned int>(kActorLightingBytes));
			Shutdown();
			return false;
		}

		if(!BindUniformBlock(program_, "stage", "StageConstants", kStageConstantsBinding,
			static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "StageConstants", kStageConstantsBinding,
				static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "BonePalette", kBonePaletteBinding,
				static_cast<GLint>(kBonePaletteBytes)) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "ActorLighting", kActorLightingBinding,
				static_cast<GLint>(kActorLightingBytes)) ||
			!BindUniformBlock(shadowProgram_, "stage shadow", "StageConstants",
				kStageConstantsBinding, static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedShadowProgram_, "skinned shadow", "StageConstants",
				kStageConstantsBinding, static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedShadowProgram_, "skinned shadow", "BonePalette",
				kBonePaletteBinding, static_cast<GLint>(kBonePaletteBytes)))
		{
			Shutdown();
			return false;
		}

		bool completeInterface =
			glGetAttribLocation(program_, "aPosition") == static_cast<GLint>(OpenGLVertexAttribute::WorldPosition) &&
			glGetAttribLocation(program_, "aLight") == static_cast<GLint>(OpenGLVertexAttribute::WorldLight) &&
			glGetAttribLocation(skinnedProgram_, "aPosition") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedPosition) &&
			glGetAttribLocation(skinnedProgram_, "aNormal") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedNormal) &&
			glGetAttribLocation(skinnedProgram_, "aBoneIndex") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedBoneIndex);
		GLint stageSamplers[kMaxMaterialTextureStages] = {};
		GLint skinnedSamplers[kMaxMaterialTextureStages] = {};
		GLint stageShadowSamplers[kDirectionalShadowCascadeCount] = {};
		GLint skinnedShadowSamplers[kDirectionalShadowCascadeCount] = {};
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			char name[32];
			snprintf(name, sizeof(name), "aTexCoord%u", stage);
			const GLint texCoordAttribute = glGetAttribLocation(program_, name);
			const GLint skinnedTexCoordAttribute = glGetAttribLocation(skinnedProgram_, name);
			snprintf(name, sizeof(name), "uTexture[%u]", stage);
			stageSamplers[stage] = glGetUniformLocation(program_, name);
			skinnedSamplers[stage] = glGetUniformLocation(skinnedProgram_, name);
			completeInterface = completeInterface &&
				texCoordAttribute == static_cast<GLint>(OpenGLVertexAttribute::WorldTexCoord + stage) &&
				skinnedTexCoordAttribute == static_cast<GLint>(OpenGLVertexAttribute::SkinnedTexCoord + stage) &&
				stageSamplers[stage] >= 0 && skinnedSamplers[stage] >= 0;
		}
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			char name[32];
			snprintf(name, sizeof(name), "uShadowMap[%u]", cascade);
			stageShadowSamplers[cascade] = glGetUniformLocation(program_, name);
			skinnedShadowSamplers[cascade] = glGetUniformLocation(skinnedProgram_, name);
			completeInterface = completeInterface && stageShadowSamplers[cascade] >= 0 &&
				skinnedShadowSamplers[cascade] >= 0;
		}
		const GLint shadowAlphaSampler = glGetUniformLocation(shadowProgram_,
			"uShadowAlphaTexture");
		const GLint skinnedShadowAlphaSampler = glGetUniformLocation(skinnedShadowProgram_,
			"uShadowAlphaTexture");
		completeInterface = completeInterface && shadowAlphaSampler >= 0 &&
			skinnedShadowAlphaSampler >= 0;
		if(!completeInterface)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL stage/actor shader interface is incomplete");
			Shutdown();
			return false;
		}
		glUseProgram(program_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glUniform1i(stageSamplers[stage], static_cast<GLint>(stage));
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			glUniform1i(stageShadowSamplers[cascade], static_cast<GLint>(8 + cascade));
		glUseProgram(skinnedProgram_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glUniform1i(skinnedSamplers[stage], static_cast<GLint>(stage));
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			glUniform1i(skinnedShadowSamplers[cascade], static_cast<GLint>(8 + cascade));
		glUseProgram(shadowProgram_);
		glUniform1i(shadowAlphaSampler, 0);
		glUseProgram(skinnedShadowProgram_);
		glUniform1i(skinnedShadowAlphaSampler, 0);
		glUseProgram(0);

		while(glGetError() != GL_NO_ERROR) {}
		glGenSamplers(1, &shadowSampler_);
		glSamplerParameteri(shadowSampler_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glSamplerParameteri(shadowSampler_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glSamplerParameteri(shadowSampler_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(shadowSampler_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(shadowSampler_, GL_TEXTURE_COMPARE_MODE, GL_NONE);
		glGenBuffers(1, &stageConstantsBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, stageConstantsBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(StageShaderConstants), nullptr, GL_STREAM_DRAW);
		glGenBuffers(1, &bonePaletteBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, bonePaletteBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kBonePaletteBytes, nullptr, GL_STREAM_DRAW);
		glGenBuffers(1, &actorLightingBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, actorLightingBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kActorLightingBytes, nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		const GLenum bufferError = glGetError();
		if(!shadowSampler_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ || !actorLightingBuffer_ ||
			bufferError != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL uniform-buffer allocation failed: 0x%04X", bufferError);
			Shutdown();
			return false;
		}

		Log::getInstance()->output(LOG_DEBUG,
			"OpenGL uniform blocks: driverMax=%d stage=%u bonePalette=%u actorLighting=%u bones=%u",
			maxUniformBlockSize, static_cast<unsigned int>(sizeof(StageShaderConstants)),
			static_cast<unsigned int>(kBonePaletteBytes),
			static_cast<unsigned int>(kActorLightingBytes), kMaxSkinningBones);
		return true;
	}

	void OpenGLStageRenderer::Shutdown()
	{
		constantCache_.Invalidate();
		if(shadowSampler_)
			glDeleteSamplers(1, &shadowSampler_);
		shadowSampler_ = 0;
		if(stageConstantsBuffer_)
			glDeleteBuffers(1, &stageConstantsBuffer_);
		stageConstantsBuffer_ = 0;
		if(bonePaletteBuffer_)
			glDeleteBuffers(1, &bonePaletteBuffer_);
		bonePaletteBuffer_ = 0;
		if(actorLightingBuffer_)
			glDeleteBuffers(1, &actorLightingBuffer_);
		actorLightingBuffer_ = 0;
		if(shadowProgram_)
			glDeleteProgram(shadowProgram_);
		shadowProgram_ = 0;
		if(skinnedShadowProgram_)
			glDeleteProgram(skinnedShadowProgram_);
		skinnedShadowProgram_ = 0;
		for(GLuint &texture : shadowTextures_)
			texture = 0;
		if (program_)
		{
			glDeleteProgram(program_);
		}
		program_ = 0;
		if (skinnedProgram_)
		{
			glDeleteProgram(skinnedProgram_);
		}
		skinnedProgram_ = 0;
	}

	void OpenGLStageRenderer::UpdateStageConstants(const StageShaderConstants &data)
	{
		if(constantCache_.Matches(data))
			return;
		UploadUniformBuffer(stageConstantsBuffer_, &data, sizeof(data), &statistics_);
		constantCache_.Commit(data);
	}

	void OpenGLStageRenderer::Draw(OpenGLRenderBackend *context, const OpenGLMesh &mesh,
		const StageShaderConstants &constants, const FramePointLights &frameLights,
		const std::vector<WorldBatchState> &batches,
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if (mesh.Empty())
		{
			return;
		}

		if (!program_ || !stageConstantsBuffer_ || !mesh.HasGpuBuffers())
		{
			return;
		}

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(program_);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + cascade);
			glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
			glBindSampler(8 + cascade, shadowSampler_);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);

		glBindVertexArray(mesh.VertexArray());

		if (batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			statistics_.pointLightsSelected += SelectBatchPointLights(
				frameLights, nullptr, nullptr, &drawConstants);
			drawConstants.alphaRef = 0.0f;
			memset(drawConstants.textureStages, 0, sizeof(drawConstants.textureStages));
			UpdateStageConstants(drawConstants);
			glDepthMask(depthWriteEnabled ? GL_TRUE : GL_FALSE);
			SetBlendState(BlendMode::Opaque);
			const void *indexOffset = nullptr;
			++statistics_.submittedDraws;
			statistics_.submittedTriangles += mesh.IndexCount() / 3;
			glDrawElements(GL_TRIANGLES, (GLsizei)mesh.IndexCount(), GL_UNSIGNED_INT, indexOffset);
			glBindVertexArray(context ? context->DefaultVertexArray() : 0);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			glUseProgram(0);
			return;
		}

		GLuint boundTextures[kMaxMaterialTextureStages];
		for(GLuint &texture : boundTextures)
			texture = ~GLuint(0);
		BlendMode lastBlendMode = BlendMode::Count;
		int lastDepthWrite = -1;
		CullMode lastCullMode = static_cast<CullMode>(~0u);

		// smRENDER3D collects ordinary materials first, walks its rear list in
		// reverse registration order, then repeats both groups for render_latter.
		// Preserve that contract because layered fog/fire is order dependent.
		const ClipVolume clipVolume(constants.worldViewProjection, true);
		for (int pass = 0; pass < 4; ++pass)
		{
			for (size_t order = 0; order < batches.size(); ++order)
			{
				const bool reverse = (pass & 1) != 0;
				const size_t i = reverse ? batches.size() - 1 - order : order;
				const WorldBatchState &state = batches[i];
				const MeshBatch &batch = state.geometry;
				if (!batch.indexCount)
				{
					continue;
				}
				const bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if(latePass != reverse || renderLatter != (pass >= 2))
					continue;

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				// Texture-bearing legacy materials must not turn into opaque vertex-
				// coloured geometry when their image is absent or fails to decode.
				if (!state.texturePresent[0] || !textures || !textures->stages[0])
					continue;

				bool alphaTest = state.alphaTest;
				if (!VisibleBatch(batch, clipVolume))
				{
					continue;
				}
				StageShaderConstants drawConstants = constants;
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, nullptr, &drawConstants);
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				ConfigureShadowReceiver(BatchBlendMode(batch), constants, drawConstants);
				if(!BindMaterialTextureStages(state, textures, &drawConstants,
					boundTextures, &statistics_))
					continue;
				UpdateStageConstants(drawConstants);

				const BlendMode blendMode = BatchBlendMode(batch);
				if(blendMode != lastBlendMode)
				{
					SetBlendState(blendMode);
					lastBlendMode = blendMode;
					++statistics_.pipelineStateChanges;
				}
				const int depthWrite = depthWriteEnabled && BatchWritesDepth(batch) ? 1 : 0;
				if(depthWrite != lastDepthWrite)
				{
					glDepthMask(depthWrite ? GL_TRUE : GL_FALSE);
					lastDepthWrite = depthWrite;
					++statistics_.pipelineStateChanges;
				}
				if(batch.descriptor.cullMode != lastCullMode)
				{
					if(batch.descriptor.cullMode == CullMode::None)
						glDisable(GL_CULL_FACE);
					else
						glEnable(GL_CULL_FACE);
					lastCullMode = batch.descriptor.cullMode;
					++statistics_.pipelineStateChanges;
				}

				const void *indexOffset = reinterpret_cast<const void *>(static_cast<size_t>(batch.firstIndex) * sizeof(unsigned int));
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = state.opacityStage;
				if(opacityStage >= 0 && BindMaterialTextureStages(state, textures,
					&drawConstants, boundTextures, &statistics_, opacityStage))
				{
					if(lastBlendMode != BlendMode::Alpha)
					{
						SetBlendState(BlendMode::Alpha);
						lastBlendMode = BlendMode::Alpha;
						++statistics_.pipelineStateChanges;
					}
					ConfigureShadowReceiver(BlendMode::Alpha, constants, drawConstants);
					UpdateStageConstants(drawConstants);
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::DrawSkinned(
		OpenGLRenderBackend *context,
		GLuint vertexArray,
		const std::vector<WorldBatchState> &batches,
		const float *palette,
		const ActorBoneLighting *boneLighting,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!skinnedProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!actorLightingBuffer_ || !vertexArray || batches.empty() ||
			!palette || !boneLighting || boneCount <= 0)
			return;

		if(boneCount > static_cast<int>(kMaxSkinningBones))
			boneCount = static_cast<int>(kMaxSkinningBones);

		StageShaderConstants actorConstants = constants;
		bool prepared = false;
		auto prepare = [&]()
		{
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glUseProgram(skinnedProgram_);
			for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			{
				glActiveTexture(GL_TEXTURE0 + 8 + cascade);
				glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
				glBindSampler(8 + cascade, shadowSampler_);
			}
			glActiveTexture(GL_TEXTURE0);
			UploadUniformBuffer(bonePaletteBuffer_, palette,
				static_cast<GLsizeiptr>(boneCount * 16 * sizeof(float)), &statistics_, true);
			UploadUniformBuffer(actorLightingBuffer_, boneLighting,
				static_cast<GLsizeiptr>(boneCount * sizeof(ActorBoneLighting)), &statistics_, true);
			glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
			glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, bonePaletteBuffer_);
			glBindBufferBase(GL_UNIFORM_BUFFER, kActorLightingBinding, actorLightingBuffer_);
			statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
			statistics_.pointLightsSelected += SelectBatchPointLights(
				frameLights, nullptr, worldAnchor, &actorConstants);
			glFrontFace(GL_CCW);
			glCullFace(GL_BACK);

			glBindVertexArray(vertexArray);
		};

		GLuint boundTextures[kMaxMaterialTextureStages];
		for(GLuint &texture : boundTextures)
			texture = ~GLuint(0);
		BlendMode lastBlendMode = BlendMode::Count;
		int lastDepthWrite = -1;
		CullMode lastCullMode = static_cast<CullMode>(~0u);

		const ClipVolume clipVolume(constants.worldViewProjection, true);
		for(int pass = 0; pass < 4; ++pass)
		{
			for(size_t order = 0; order < batches.size(); ++order)
			{
				const bool reverse = (pass & 1) != 0;
				const size_t i = reverse ? batches.size() - 1 - order : order;
				const WorldBatchState &state = batches[i];
				const MeshBatch &batch = state.geometry;
				if (!batch.indexCount)
				{
					continue;
				}
				const bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if(latePass != reverse || renderLatter != (pass >= 2))
					continue;

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				if(!state.texturePresent[0] || !textures || !textures->stages[0])
					continue;

				bool alphaTest = state.alphaTest;
				if (!VisibleBatch(batch, clipVolume))
				{
					continue;
				}

				if(!prepared)
				{
					prepare();
					prepared = true;
				}

				StageShaderConstants drawConstants = actorConstants;
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				ConfigureShadowReceiver(BatchBlendMode(batch), actorConstants, drawConstants);
				if(!BindMaterialTextureStages(state, textures, &drawConstants,
					boundTextures, &statistics_))
					continue;
				UpdateStageConstants(drawConstants);

				const BlendMode blendMode = BatchBlendMode(batch);
				if(blendMode != lastBlendMode)
				{
					SetBlendState(blendMode);
					lastBlendMode = blendMode;
					++statistics_.pipelineStateChanges;
				}
				const int depthWrite = depthWriteEnabled && BatchWritesDepth(batch) ? 1 : 0;
				if(depthWrite != lastDepthWrite)
				{
					glDepthMask(depthWrite ? GL_TRUE : GL_FALSE);
					lastDepthWrite = depthWrite;
					++statistics_.pipelineStateChanges;
				}
				if(batch.descriptor.cullMode != lastCullMode)
				{
					if(batch.descriptor.cullMode == CullMode::None)
						glDisable(GL_CULL_FACE);
					else
						glEnable(GL_CULL_FACE);
					lastCullMode = batch.descriptor.cullMode;
					++statistics_.pipelineStateChanges;
				}

				const void *indexOffset = (const void *)((size_t)batch.firstIndex * sizeof(unsigned int));
				++statistics_.submittedDraws;
				++statistics_.skinnedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = state.opacityStage;
				if(opacityStage >= 0 && BindMaterialTextureStages(state, textures,
					&drawConstants, boundTextures, &statistics_, opacityStage))
				{
					if(lastBlendMode != BlendMode::Alpha)
					{
						SetBlendState(BlendMode::Alpha);
						lastBlendMode = BlendMode::Alpha;
						++statistics_.pipelineStateChanges;
					}
					ConfigureShadowReceiver(BlendMode::Alpha, actorConstants, drawConstants);
					UpdateStageConstants(drawConstants);
					++statistics_.submittedDraws;
					++statistics_.skinnedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		if(!prepared) return;
		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::SetShadowTextures(const GLuint *textures)
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			shadowTextures_[cascade] = textures ? textures[cascade] : 0;
	}

	void OpenGLStageRenderer::DrawShadow(const OpenGLMesh &mesh,
		const StageShaderConstants &constants,
		const std::vector<ShadowBatchState> &shadowBatches,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!shadowProgram_ || !stageConstantsBuffer_ || mesh.Empty())
			return;

		glUseProgram(shadowProgram_);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glBindVertexArray(mesh.VertexArray());
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glEnable(GL_POLYGON_OFFSET_FILL);
		// Receiver-plane comparisons handle slope; retain only roundoff bias.
		glPolygonOffset(0.0f, 1.0f);
		GLuint boundTexture = ~GLuint(0);

		if(shadowBatches.empty())
		{
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UpdateStageConstants(drawConstants);
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.IndexCount()),
				GL_UNSIGNED_INT, nullptr);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += mesh.IndexCount() / 3;
			glDisable(GL_POLYGON_OFFSET_FILL);
			glBindVertexArray(0);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			glUseProgram(0);
			return;
		}
		const ClipVolume clipVolume(constants.worldViewProjection, true);
		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]()
		{
			if(!opaqueCount)
				return;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UpdateStageConstants(drawConstants);
			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(opaqueFirst) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(opaqueCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
		};
		for(std::size_t index = 0; index < shadowBatches.size(); ++index)
		{
			const ShadowBatchState &shadowBatch = shadowBatches[index];
			const MeshBatch &batch = shadowBatch.geometry;
			if(!batch.indexCount || !BatchCastsDirectionalShadow(batch) ||
				!clipVolume.Intersects(batch))
				continue;

			const OpenGLBatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!shadowBatch.hasBaseTexture || !textures || !textures->stages[0])
				continue;
			const bool alphaTest = shadowBatch.alphaTest;
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex)
					flushOpaque();
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			flushOpaque();
			const unsigned int alphaStage = shadowBatch.alphaStage;
			const GLuint alphaTexture = alphaTest && textures
				? textures->stages[alphaStage] : 0;
			if(alphaTest && !alphaTexture)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			drawConstants.textureStages[0][0] = shadowBatch.uvOffset[0];
			drawConstants.textureStages[0][1] = shadowBatch.uvOffset[1];
			UpdateStageConstants(drawConstants);
			if(boundTexture != alphaTexture)
			{
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, alphaTexture);
				boundTexture = alphaTexture;
			}

			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(batch.firstIndex) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		flushOpaque();

		glDisable(GL_POLYGON_OFFSET_FILL);
		glBindVertexArray(0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::DrawSkinnedShadow(GLuint vertexArray,
		const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
		int boneCount, const StageShaderConstants &constants,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!skinnedShadowProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!vertexArray || !palette || boneCount <= 0 || shadowBatches.empty())
			return;
		boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));

		bool prepared = false;
		auto prepare = [&]()
		{
			glUseProgram(skinnedShadowProgram_);
			UploadUniformBuffer(bonePaletteBuffer_, palette,
				static_cast<GLsizeiptr>(boneCount * 16 * sizeof(float)), &statistics_, true);
			glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
			glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, bonePaletteBuffer_);
			glBindVertexArray(vertexArray);
			glDisable(GL_BLEND);
			glDisable(GL_CULL_FACE);
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_TRUE);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(0.0f, 1.0f);
		};
		const ClipVolume clipVolume(constants.worldViewProjection, true);
		GLuint boundTexture = ~GLuint(0);

		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]()
		{
			if(!opaqueCount)
				return;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UpdateStageConstants(drawConstants);
			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(opaqueFirst) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(opaqueCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
		};
		for(std::size_t index = 0; index < shadowBatches.size(); ++index)
		{
			const ShadowBatchState &shadowBatch = shadowBatches[index];
			const MeshBatch &batch = shadowBatch.geometry;
			if(!batch.indexCount || !BatchCastsDirectionalShadow(batch))
				continue;
			const OpenGLBatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!shadowBatch.hasBaseTexture || !textures || !textures->stages[0])
				continue;
			++statistics_.skinnedShadowTested;
			if(!clipVolume.Intersects(batch))
			{
				++statistics_.skinnedShadowRejected;
				continue;
			}
			if(shadowBatch.alphaTest && !textures->stages[shadowBatch.alphaStage])
				continue;
			if(!prepared)
			{
				prepare();
				prepared = true;
			}
			const bool alphaTest = shadowBatch.alphaTest;
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex)
					flushOpaque();
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			flushOpaque();
			const unsigned int alphaStage = shadowBatch.alphaStage;
			const GLuint alphaTexture = alphaTest && textures
				? textures->stages[alphaStage] : 0;
			if(alphaTest && !alphaTexture)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			drawConstants.textureStages[0][0] = shadowBatch.uvOffset[0];
			drawConstants.textureStages[0][1] = shadowBatch.uvOffset[1];
			UpdateStageConstants(drawConstants);
			if(boundTexture != alphaTexture)
			{
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, alphaTexture);
				boundTexture = alphaTexture;
			}

			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(batch.firstIndex) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		flushOpaque();

		if(!prepared) return;
		glDisable(GL_POLYGON_OFFSET_FILL);
		glBindVertexArray(0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

}
}
