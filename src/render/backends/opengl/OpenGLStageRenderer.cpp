#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLShaders.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/shared/WorldMaterialStages.h"
#include "render/shared/WorldBatchOrder.h"

#include <stddef.h>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/diagnostics/Log.h"

#ifndef GL_TEXTURE_BUFFER
#define GL_TEXTURE_BUFFER 0x8C2A
#endif
#ifndef GL_R32UI
#define GL_R32UI 0x8236
#endif
#include "render/backends/opengl/OpenGLVertexArray.h"
#include "render/materials/EffectMaterials.h"

namespace
{
	constexpr GLuint kStageConstantsBinding = 0;
	constexpr GLuint kBonePaletteBinding = 1;
	constexpr GLuint kPreviousPaletteBinding = 3;
	constexpr GLuint kActorNormalsBinding = 2;
	constexpr GLsizeiptr kBonePaletteBytes =
		static_cast<GLsizeiptr>(Priston::Render::kMaxSkinningBones * 16 * sizeof(float));
	constexpr GLsizeiptr kActorNormalsBytes = static_cast<GLsizeiptr>(
		Priston::Render::kMaxSkinningBones * sizeof(Priston::Render::ActorNormalMatrix));
	static_assert(Priston::Render::kMaxSkinningBones == 256,
		"Update actor_interface.glsl with the shared renderer contract");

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
		GLuint handles[kMaxMaterialTextureStages]{};
		if(!ConfigureTextureStages(state, textures, constants, handles, opacityStage)) return false;

		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const GLuint textureId = handles[stage];
			if(!boundTextures || boundTextures[stage] != textureId)
			{
				glActiveTexture(GL_TEXTURE0 + stage);
				glBindTexture(GL_TEXTURE_2D, textureId);
				if(boundTextures)
					boundTextures[stage] = textureId;
				if(statistics)
					++statistics->textureBindings;
			}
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
	bool OpenGLStageRenderer::BindAssetSamplers(const MaterialDescriptor &material, GLuint *boundSamplers)
	{
		const auto bind = [boundSamplers](unsigned stage, GLuint sampler)
		{
			if(!boundSamplers || boundSamplers[stage] != sampler)
			{
				glBindSampler(stage, sampler);
				if(boundSamplers) boundSamplers[stage] = sampler;
			}
		};
		if(material.shadingModel == ShadingModel::Priston)
		{
			for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) bind(stage, 0);
			return true;
		}
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const auto &source = material.textureSampling[stage];
			auto found = assetSamplers_.find(source.Key());
			if(found == assetSamplers_.end())
			{
				GLuint sampler = 0;
				glGenSamplers(1, &sampler);
				if(!sampler) return false;
				const GLint addresses[] = {GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT};
				glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, addresses[static_cast<unsigned>(source.u)]);
				glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, addresses[static_cast<unsigned>(source.v)]);
				glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, source.magLinear ? GL_LINEAR : GL_NEAREST);
				const GLint filters[][2] = {{GL_NEAREST, GL_LINEAR},
					{GL_NEAREST_MIPMAP_NEAREST, GL_LINEAR_MIPMAP_NEAREST},
					{GL_NEAREST_MIPMAP_LINEAR, GL_LINEAR_MIPMAP_LINEAR}};
				glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, filters[static_cast<unsigned>(source.mip)][source.minLinear]);
				// Trilinear world textures keep their detail at grazing angles.
				if(source.minLinear && source.magLinear && source.mip == MipFilter::Linear)
				{
					if(assetAnisotropy_ == 0.0f)
					{
						GLfloat maximum = 1.0f;
						glGetFloatv(0x84FF, &maximum); // GL_MAX_TEXTURE_MAX_ANISOTROPY, core in 4.6
						assetAnisotropy_ = maximum < 1.0f ? 1.0f : maximum > 16.0f ? 16.0f : maximum;
					}
					if(assetAnisotropy_ > 1.0f) glSamplerParameterf(sampler, 0x84FE, assetAnisotropy_); // GL_TEXTURE_MAX_ANISOTROPY
				}
				found = assetSamplers_.emplace(source.Key(), sampler).first;
			}
			bind(stage, found->second);
		}
		return true;
	}
		OpenGLStageRenderer::OpenGLStageRenderer() :
			program_(0),
			stageConstantsBuffer_(0),
			bonePaletteBuffer_(0),
			actorNormalsBuffer_(0),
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

		program_ = LinkOpenGLProgram(CompiledShaders::StageVertex, CompiledShaders::StageFragment, "stage");
		skinnedProgram_ = LinkOpenGLProgram(CompiledShaders::StageSkinnedVertex, CompiledShaders::StageFragment, "skinned");
		shadowProgram_ = LinkOpenGLProgram(CompiledShaders::ShadowVertex, CompiledShaders::ShadowFragment, "stage shadow");
		skinnedShadowProgram_ = LinkOpenGLProgram(CompiledShaders::ShadowSkinnedVertex, CompiledShaders::ShadowFragment,
			"skinned shadow");
		motionProgram_ = LinkOpenGLProgram(CompiledShaders::MotionVertex, CompiledShaders::MotionFragment, "stage motion");
		motionSkinnedProgram_ = LinkOpenGLProgram(CompiledShaders::MotionSkinnedVertex, CompiledShaders::MotionFragment,
			"skinned motion");
		if(!program_ || !skinnedProgram_ || !shadowProgram_ || !skinnedShadowProgram_ || !motionProgram_ ||
			!motionSkinnedProgram_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL stage initialization failed: a stage program is unavailable");
			Shutdown();
			return false;
		}

		GLint maxUniformBlockSize = 0;
		glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &maxUniformBlockSize);
		if(maxUniformBlockSize < static_cast<GLint>(sizeof(StageShaderConstants)) ||
			maxUniformBlockSize < static_cast<GLint>(kBonePaletteBytes) ||
			maxUniformBlockSize < static_cast<GLint>(kActorNormalsBytes))
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL uniform blocks support %d bytes; stage=%u, bone palette=%u and actor lighting=%u are required",
				maxUniformBlockSize, static_cast<unsigned int>(sizeof(StageShaderConstants)),
				static_cast<unsigned int>(kBonePaletteBytes),
				static_cast<unsigned int>(kActorNormalsBytes));
			Shutdown();
			return false;
		}

		const GLint stageBytes = static_cast<GLint>(sizeof(StageShaderConstants));
		if(!CheckOpenGLUniformBlock(program_, "stage", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(skinnedProgram_, "skinned", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(skinnedProgram_, "skinned", "BonePalette", static_cast<GLint>(kBonePaletteBytes)) ||
			!CheckOpenGLUniformBlock(skinnedProgram_, "skinned", "ActorNormals", static_cast<GLint>(kActorNormalsBytes)) ||
			!CheckOpenGLUniformBlock(shadowProgram_, "stage shadow", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(skinnedShadowProgram_, "skinned shadow", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(skinnedShadowProgram_, "skinned shadow", "BonePalette",
				static_cast<GLint>(kBonePaletteBytes)) ||
			!CheckOpenGLUniformBlock(motionProgram_, "stage motion", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(motionSkinnedProgram_, "skinned motion", "StageConstants", stageBytes) ||
			!CheckOpenGLUniformBlock(motionSkinnedProgram_, "skinned motion", "PreviousBonePalette",
				static_cast<GLint>(kBonePaletteBytes)))
		{
			Shutdown();
			return false;
		}

		while(glGetError() != GL_NO_ERROR) {}
		glGenSamplers(1, &shadowAlphaSampler_);
		glSamplerParameteri(shadowAlphaSampler_, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glSamplerParameteri(shadowAlphaSampler_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glSamplerParameteri(shadowAlphaSampler_, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glSamplerParameteri(shadowAlphaSampler_, GL_TEXTURE_WRAP_T, GL_REPEAT);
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
		glGenBuffers(1, &previousPaletteBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, previousPaletteBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kBonePaletteBytes, nullptr, GL_STREAM_DRAW);
		glGenBuffers(1, &actorNormalsBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, actorNormalsBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kActorNormalsBytes, nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		const GLenum bufferError = glGetError();
		if(!shadowSampler_ || !shadowAlphaSampler_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ || !actorNormalsBuffer_ ||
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
			static_cast<unsigned int>(kActorNormalsBytes), kMaxSkinningBones);
		return true;
	}

	void OpenGLStageRenderer::BindEnvironmentProbe() const
	{
		const GLenum targets[3] = {GL_TEXTURE_CUBE_MAP, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_2D};
		for(unsigned int index = 0; index < 3; ++index)
		{
			glActiveTexture(GL_TEXTURE0 + 12 + index);
			glBindTexture(targets[index], environmentTextures_[index]);
		}
		glActiveTexture(GL_TEXTURE0 + 16);
		glBindTexture(GL_TEXTURE_2D, occlusionTexture_);
		glBindSampler(16, 0);
		for(unsigned int index = 0; index < 2; ++index)
		{
			glActiveTexture(GL_TEXTURE0 + 17 + index);
			glBindTexture(GL_TEXTURE_2D, reflectionTextures_[index]);
			glBindSampler(17 + index, 0);
		}
		glActiveTexture(GL_TEXTURE0 + 15);
		glBindTexture(GL_TEXTURE_CUBE_MAP, localProbeTexture_);
		glBindSampler(15, 0);
	}

	void OpenGLStageRenderer::Shutdown()
	{
		shadowBindings_ = {};
		constantCache_.Invalidate();
		paletteCache_.BeginFrame();
		for(auto& buffer : framePaletteBuffers_)
		{
			if(buffer) glDeleteBuffers(1, &buffer);
			buffer = 0;
		}
		if(shadowSampler_)
			glDeleteSamplers(1, &shadowSampler_);
		shadowSampler_ = 0;
		if(shadowAlphaSampler_)
			glDeleteSamplers(1, &shadowAlphaSampler_);
		shadowAlphaSampler_ = 0;
		for(const auto &entry : assetSamplers_) glDeleteSamplers(1, &entry.second);
		assetSamplers_.clear();
		assetAnisotropy_ = 0.0f;
		for(auto &texture : lightClusterTextures_)
			if(texture) glDeleteTextures(1, &texture);
		for(auto &texture : lightClusterTexelTextures_)
			if(texture) glDeleteTextures(1, &texture);
		for(auto &buffer : lightClusterBuffers_)
			if(buffer) glDeleteBuffers(1, &buffer);
		lightClusterTextures_ = {};
		lightClusterTexelTextures_ = {};
		lightClusterBuffers_ = {};
		lightClusterGenerations_ = {};
		lightClusters_.Clear();
		if(stageConstantsBuffer_)
			glDeleteBuffers(1, &stageConstantsBuffer_);
		stageConstantsBuffer_ = 0;
		if(bonePaletteBuffer_)
			glDeleteBuffers(1, &bonePaletteBuffer_);
		bonePaletteBuffer_ = 0;
		if(actorNormalsBuffer_)
			glDeleteBuffers(1, &actorNormalsBuffer_);
		actorNormalsBuffer_ = 0;
		if(shadowProgram_)
			glDeleteProgram(shadowProgram_);
		shadowProgram_ = 0;
		if(skinnedShadowProgram_)
			glDeleteProgram(skinnedShadowProgram_);
		skinnedShadowProgram_ = 0;
		if(motionProgram_) glDeleteProgram(motionProgram_);
		if(motionSkinnedProgram_) glDeleteProgram(motionSkinnedProgram_);
		if(previousPaletteBuffer_) glDeleteBuffers(1, &previousPaletteBuffer_);
		motionProgram_ = motionSkinnedProgram_ = previousPaletteBuffer_ = 0;
		motionPass_ = false;
		for(GLuint &texture : shadowTextures_)
			texture = 0;
		pointShadowTexture_ = 0;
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

	GLuint OpenGLStageRenderer::PrepareSkinningPalette(const float* palette,
		int boneCount, std::uint64_t poseRevision)
	{
		auto* entry = paletteCache_.Acquire(poseRevision, boneCount);
		GLuint& buffer = entry ? framePaletteBuffers_[entry->slot] : bonePaletteBuffer_;
		if(entry && entry->uploaded) return buffer;
		if(!buffer)
		{
			glGenBuffers(1, &buffer);
			glBindBuffer(GL_UNIFORM_BUFFER, buffer);
			glBufferData(GL_UNIFORM_BUFFER, kBonePaletteBytes, nullptr, GL_STREAM_DRAW);
			const auto error = glGetError();
			if(!buffer || error != GL_NO_ERROR)
			{
				Log::getInstance()->output(LOG_ERROR,
					"OpenGL frame bone-palette allocation failed: 0x%04X", error);
				if(buffer) glDeleteBuffers(1, &buffer);
				buffer = 0;
				return 0;
			}
		}
		const auto bytes = static_cast<GLsizeiptr>(boneCount * 16 * sizeof(float));
		UploadUniformBuffer(buffer, palette, bytes, nullptr);
		const auto error = glGetError();
		if(error != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL bone-palette upload failed: 0x%04X", error);
			return 0;
		}
		if(entry) entry->uploaded = true;
		++statistics_.actorPaletteUpdates;
		statistics_.actorPaletteBytes += static_cast<std::uint64_t>(bytes);
		return buffer;
	}

	bool OpenGLStageRenderer::BindLightClusters(const FramePointLights &lights, StageShaderConstants &constants)
	{
		std::fill(std::begin(constants.lightClusterParameters), std::end(constants.lightClusterParameters), 0.0f);
		if(constants.pointLightParameters[1] <= 0.5f)
			return false;
		GLint viewport[4] = {};
		glGetIntegerv(GL_VIEWPORT, viewport);
		const auto resolved = lightClusters_.Resolve(lights, constants,
			static_cast<float>(viewport[2]), static_cast<float>(viewport[3]));
		const unsigned slot = resolved.slot;
		if(!lightClusterBuffers_[slot])
		{
			constexpr GLsizeiptr capacity = (kLightClusterCount + kMaxFramePointLights * kLightClusterWords +
				kLightClusterIndexCapacity) * sizeof(std::uint32_t);
			static_assert(capacity % 16 == 0, "light cluster texels cover whole words");
			glGenBuffers(1, &lightClusterBuffers_[slot]);
			glGenTextures(1, &lightClusterTextures_[slot]);
			glGenTextures(1, &lightClusterTexelTextures_[slot]);
			if(!lightClusterBuffers_[slot] || !lightClusterTextures_[slot] || !lightClusterTexelTextures_[slot])
				return false;
			glBindBuffer(GL_TEXTURE_BUFFER, lightClusterBuffers_[slot]);
			glBufferData(GL_TEXTURE_BUFFER, capacity, nullptr, GL_STREAM_DRAW);
			glActiveTexture(GL_TEXTURE0 + 19);
			glBindTexture(GL_TEXTURE_BUFFER, lightClusterTextures_[slot]);
			glTexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, lightClusterBuffers_[slot]);
			glActiveTexture(GL_TEXTURE0 + 20);
			glBindTexture(GL_TEXTURE_BUFFER, lightClusterTexelTextures_[slot]);
			glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32UI, lightClusterBuffers_[slot]);
			lightClusterGenerations_[slot] = 0;
		}
		if(lightClusterGenerations_[slot] != resolved.generation)
		{
			glBindBuffer(GL_TEXTURE_BUFFER, lightClusterBuffers_[slot]);
			glBufferSubData(GL_TEXTURE_BUFFER, 0,
				static_cast<GLsizeiptr>(resolved.data->words.size() * sizeof(std::uint32_t)), resolved.data->words.data());
			lightClusterGenerations_[slot] = resolved.generation;
		}
		glBindBuffer(GL_TEXTURE_BUFFER, 0);
		glActiveTexture(GL_TEXTURE0 + 19);
		glBindTexture(GL_TEXTURE_BUFFER, lightClusterTextures_[slot]);
		glBindSampler(19, 0);
		glActiveTexture(GL_TEXTURE0 + 20);
		glBindTexture(GL_TEXTURE_BUFFER, lightClusterTexelTextures_[slot]);
		glBindSampler(20, 0);
		glActiveTexture(GL_TEXTURE0);
		std::copy(std::begin(resolved.data->parameters), std::end(resolved.data->parameters), constants.lightClusterParameters);
		return constants.lightClusterParameters[0] > 0.0f;
	}

	void OpenGLStageRenderer::Draw(OpenGLRenderBackend *context, const OpenGLMesh &mesh,
		const StageShaderConstants &viewConstants, const FramePointLights &frameLights,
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
		shadowBindings_.Forget();
		StageShaderConstants constants = viewConstants;
		const bool clustered = BindLightClusters(frameLights, constants);

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(program_);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + cascade);
			glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
			glBindSampler(8 + cascade, shadowSampler_);
		}
		glActiveTexture(GL_TEXTURE0 + 11);
		glBindTexture(GL_TEXTURE_2D_ARRAY, pointShadowTexture_);
		glBindSampler(11, shadowSampler_);
		BindEnvironmentProbe();
		glActiveTexture(GL_TEXTURE0);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glFrontFace(mirroredWinding_ ? GL_CW : GL_CCW);
		glCullFace(GL_BACK);

		glBindVertexArray(mesh.VertexArray());

		if (batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			if(!clustered)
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

		// Local to this replay: UI, shadows and other renderer instances may
		// change sampler bindings between submissions. Always bind the first batch.
		GLuint boundSamplers[kMaxMaterialTextureStages];
		for(GLuint &sampler : boundSamplers) sampler = ~GLuint(0);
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
		for(const std::size_t i : WorldBatchOrder(batches, constants.cameraPosition))
		{
			const WorldBatchState &state = batches[i];
			const MeshBatch &batch = state.geometry;

			const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
				? &(*batchTextures)[i] : nullptr;
			// Texture-bearing legacy materials must not turn into opaque vertex-
			// coloured geometry when their image is absent or fails to decode.
			if (batch.descriptor.shadingModel == ShadingModel::Priston &&
				(!state.texturePresent[0] || !textures || !textures->stages[0]))
				continue;

			bool alphaTest = state.alphaTest;
			if (!VisibleBatch(batch, clipVolume))
			{
				continue;
			}
			StageShaderConstants drawConstants = constants;
			if(!clustered)
			{
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, nullptr, &drawConstants);
			}
			drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
			ConfigureShadowReceiver(BatchBlendMode(batch), constants, drawConstants, BatchSelfIlluminated(batch));
			ConfigureSurfaceMotion(batch, alphaTest, drawConstants);
			if(!BindMaterialTextureStages(state, textures, &drawConstants,
				boundTextures, &statistics_))
				continue;
			if(!BindAssetSamplers(batch.descriptor, boundSamplers))
			{
				for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) glBindSampler(stage, 0);
				return;
			}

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

			LodDraw draws[2];
			const unsigned int drawCount = WorldBatchDraws(state, draws);
			const auto submit = [&] {
				for(unsigned int draw = 0; draw < drawCount; ++draw)
				{
					drawConstants.lodParameters[0] = draws[draw].dither;
					UpdateStageConstants(drawConstants);
					const void *indexOffset = reinterpret_cast<const void *>(
						static_cast<size_t>(draws[draw].firstIndex) * sizeof(unsigned int));
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += draws[draw].indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)draws[draw].indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			};
			submit();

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
				submit();
			}
		}

		glDepthMask(GL_TRUE);
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) glBindSampler(stage, 0);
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
		const ActorNormalMatrix *normalMatrices,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures,
		std::uint64_t poseRevision)
	{
		if(!skinnedProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!actorNormalsBuffer_ || !vertexArray || batches.empty() ||
			!palette || !normalMatrices || boneCount <= 0)
			return;
		shadowBindings_.Forget();

		if(boneCount > static_cast<int>(kMaxSkinningBones))
			boneCount = static_cast<int>(kMaxSkinningBones);

		StageShaderConstants actorConstants = constants;
		const bool clustered = BindLightClusters(frameLights, actorConstants);
		bool prepared = false;
		auto prepare = [&]() -> bool
		{
			const auto paletteBuffer = PrepareSkinningPalette(palette, boneCount, poseRevision);
			if(!paletteBuffer) return false;
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glUseProgram(skinnedProgram_);
			for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			{
				glActiveTexture(GL_TEXTURE0 + 8 + cascade);
				glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
				glBindSampler(8 + cascade, shadowSampler_);
			}
			glActiveTexture(GL_TEXTURE0 + 11);
			glBindTexture(GL_TEXTURE_2D_ARRAY, pointShadowTexture_);
			glBindSampler(11, shadowSampler_);
			BindEnvironmentProbe();
			glActiveTexture(GL_TEXTURE0);
			UploadUniformBuffer(actorNormalsBuffer_, normalMatrices,
				static_cast<GLsizeiptr>(boneCount * sizeof(ActorNormalMatrix)), &statistics_, true);
			glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
			glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, paletteBuffer);
			glBindBufferBase(GL_UNIFORM_BUFFER, kActorNormalsBinding, actorNormalsBuffer_);
			glFrontFace(mirroredWinding_ ? GL_CW : GL_CCW);
			glCullFace(GL_BACK);

			glBindVertexArray(vertexArray);
			return true;
		};

		// Local to this replay: UI, shadows and other renderer instances may
		// change sampler bindings between submissions. Always bind the first batch.
		GLuint boundSamplers[kMaxMaterialTextureStages];
		for(GLuint &sampler : boundSamplers) sampler = ~GLuint(0);
		GLuint boundTextures[kMaxMaterialTextureStages];
		for(GLuint &texture : boundTextures)
			texture = ~GLuint(0);
		BlendMode lastBlendMode = BlendMode::Count;
		int lastDepthWrite = -1;
		CullMode lastCullMode = static_cast<CullMode>(~0u);

		const ClipVolume clipVolume(constants.worldViewProjection, true);
		for(const std::size_t i : WorldBatchOrder(batches, constants.cameraPosition))
		{
			const WorldBatchState &state = batches[i];
			const MeshBatch &batch = state.geometry;

			const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
				? &(*batchTextures)[i] : nullptr;
			if(batch.descriptor.shadingModel == ShadingModel::Priston &&
				(!state.texturePresent[0] || !textures || !textures->stages[0]))
				continue;

			bool alphaTest = state.alphaTest;
			if (!VisibleBatch(batch, clipVolume))
			{
				continue;
			}

			if(!prepared)
			{
				if(!prepare()) return;
				prepared = true;
			}

			StageShaderConstants drawConstants = actorConstants;
			if(!clustered)
			{
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, worldAnchor, &drawConstants);
			}
			drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
			ConfigureShadowReceiver(BatchBlendMode(batch), actorConstants, drawConstants, BatchSelfIlluminated(batch));
			ConfigureSurfaceMotion(batch, alphaTest, drawConstants);
			if(!BindMaterialTextureStages(state, textures, &drawConstants,
				boundTextures, &statistics_))
				continue;
			if(!BindAssetSamplers(batch.descriptor, boundSamplers))
			{
				for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) glBindSampler(stage, 0);
				return;
			}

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

			LodDraw draws[2];
			const unsigned int drawCount = WorldBatchDraws(state, draws);
			const auto submit = [&] {
				for(unsigned int draw = 0; draw < drawCount; ++draw)
				{
					drawConstants.lodParameters[0] = draws[draw].dither;
					UpdateStageConstants(drawConstants);
					const void *indexOffset = reinterpret_cast<const void *>(
						static_cast<size_t>(draws[draw].firstIndex) * sizeof(unsigned int));
					++statistics_.submittedDraws;
					++statistics_.skinnedDraws;
					statistics_.submittedTriangles += draws[draw].indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)draws[draw].indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			};
			submit();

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
				submit();
			}
		}

		if(!prepared) return;
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) glBindSampler(stage, 0);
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

	void OpenGLStageRenderer::EndShadowPass(OpenGLRenderBackend *)
	{
		motionPass_ = cameraViewPass_ = false;
		if(shadowBindings_.EndPass())
			ReleaseShadowPipeline();
	}

	void OpenGLStageRenderer::ReleaseShadowPipeline()
	{
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage) glBindSampler(stage, 0);
		glActiveTexture(GL_TEXTURE0);
		glDisable(GL_POLYGON_OFFSET_FILL);
		glDisable(GL_CULL_FACE);
		glBindVertexArray(0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::BindShadowPipeline(GLuint program, GLuint vertexArray, GLuint palette)
	{
		if(shadowBindings_.BindShared())
		{
			glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
			glDisable(GL_BLEND);
			glDisable(GL_CULL_FACE);
			shadowCull_ = static_cast<int>(CullMode::None);
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_TRUE);
			if(cameraViewPass_)
			{
				glDisable(GL_POLYGON_OFFSET_FILL);
				glFrontFace(mirroredWinding_ ? GL_CW : GL_CCW);
				glCullFace(GL_BACK);
			}
			else
			{
				glEnable(GL_POLYGON_OFFSET_FILL);
				// Receiver-plane comparisons handle slope; retain only roundoff bias.
				glPolygonOffset(0.0f, 1.0f);
			}
		}
		if(shadowBindings_.BindProgram(program))
			glUseProgram(program);
		if(shadowBindings_.BindGeometry(vertexArray))
			glBindVertexArray(vertexArray);
		if(palette && shadowBindings_.BindPalette(palette))
			glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, palette);
	}

	void OpenGLStageRenderer::DrawShadowRange(unsigned int first, unsigned int count,
		const StageShaderConstants &state, GLuint alpha, CullMode cull)
	{
		UpdateStageConstants(state);
		if(cameraViewPass_ && static_cast<int>(cull) != shadowCull_)
		{
			if(cull == CullMode::None)
				glDisable(GL_CULL_FACE);
			else
				glEnable(GL_CULL_FACE);
			shadowCull_ = static_cast<int>(cull);
		}
		if(state.materialParameters[0] < 0.5f && shadowBindings_.BindCutoutSampler())
			glBindSampler(0, shadowAlphaSampler_);
		if(state.alphaRef > 0.0f && shadowBindings_.BindAlpha(alpha))
		{
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, alpha);
		}
		const void *offset =
			reinterpret_cast<const void *>(static_cast<std::size_t>(first) * sizeof(unsigned int));
		glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, offset);
	}

	void OpenGLStageRenderer::DrawShadow(const OpenGLMesh &mesh,
		const StageShaderConstants &constants,
		const std::vector<ShadowBatchState> &shadowBatches,
		const std::vector<OpenGLBatchTextureSet> *batchTextures,
		const std::vector<ShadowBatchGroup>* groups, ShadowBatchFilter filter,
		const ShadowCascadeReplay* cascadeReplay)
	{
		if(!shadowProgram_ || !stageConstantsBuffer_ || mesh.Empty())
			return;
		if(shadowBatches.empty() && filter == ShadowBatchFilter::TimeVariant)
			return;
		shadowBindings_.BeginDraw();
		const auto prepare = [&]
		{
			BindShadowPipeline(motionPass_ ? motionProgram_ : shadowProgram_, mesh.VertexArray(), 0);
			return true;
		};

		if(shadowBatches.empty())
		{
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			prepare();
			DrawShadowRange(0, mesh.IndexCount(), drawConstants, 0, CullMode::None);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += mesh.IndexCount() / 3;
			if(!shadowBindings_.InPass())
				ReleaseShadowPipeline();
			return;
		}
        if (!ReplayShadowBatches(
                shadowBatches, batchTextures, constants, statistics_, false, prepare,
                [&](unsigned int first, unsigned int count, const StageShaderConstants &state, GLuint alpha,
                    CullMode cull) {
                    DrawShadowRange(first, count, state, alpha, cull);
                    return true;
                }, [&](const MaterialDescriptor &material, const OpenGLBatchTextureSet *) {
                    shadowBindings_.ForgetSamplers();
                    return BindAssetSamplers(material);
                }, groups, filter, cascadeReplay))
            return;
		if(!shadowBindings_.InPass())
			ReleaseShadowPipeline();
	}

	void OpenGLStageRenderer::DrawSkinnedShadow(GLuint vertexArray,
		const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
		int boneCount, const StageShaderConstants &constants,
		const std::vector<OpenGLBatchTextureSet> *batchTextures,
		std::uint64_t poseRevision, const std::vector<ShadowBatchGroup>* groups,
		const ShadowCascadeReplay* cascadeReplay, const float *previousPalette)
	{
		if(!skinnedShadowProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!vertexArray || !palette || boneCount <= 0 || shadowBatches.empty())
			return;
		boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));
		shadowBindings_.BeginDraw();

		bool prepared = false;
		const auto prepare = [&]() -> bool
		{
			const auto paletteBuffer = PrepareSkinningPalette(palette, boneCount, poseRevision);
			if(!paletteBuffer) return false;
			if(motionPass_)
			{
				glBindBuffer(GL_UNIFORM_BUFFER, previousPaletteBuffer_);
				glBufferData(GL_UNIFORM_BUFFER, kBonePaletteBytes, nullptr, GL_STREAM_DRAW);
				glBufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(boneCount) * 16 * sizeof(float),
					previousPalette ? previousPalette : palette);
				glBindBuffer(GL_UNIFORM_BUFFER, 0);
				glBindBufferBase(GL_UNIFORM_BUFFER, kPreviousPaletteBinding, previousPaletteBuffer_);
			}
			BindShadowPipeline(motionPass_ ? motionSkinnedProgram_ : skinnedShadowProgram_, vertexArray, paletteBuffer);
			prepared = true;
			return true;
		};
        if (!ReplayShadowBatches(
                shadowBatches, batchTextures, constants, statistics_, true, prepare,
                [&](unsigned int first, unsigned int count, const StageShaderConstants &state, GLuint alpha,
                    CullMode cull) {
                    DrawShadowRange(first, count, state, alpha, cull);
                    return true;
                }, [&](const MaterialDescriptor &material, const OpenGLBatchTextureSet *) {
                    shadowBindings_.ForgetSamplers();
                    return BindAssetSamplers(material);
                }, groups, ShadowBatchFilter::All, cascadeReplay))
            return;
		if(prepared && !shadowBindings_.InPass())
			ReleaseShadowPipeline();
	}

}
}
