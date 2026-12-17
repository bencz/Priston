#include "render/scene/RenderSystem.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/TemporalAntialiasing.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
	void ModernRenderSystem::CompleteWorld()
	{
		if(worldCompleted_)
			return;
		worldCompleted_ = true;
		UpdateAtmosphere(*backend_.Context());
		// A prior clear/UI/texture barrier may already have drawn color with the
		// previous shadow maps. Never replace those maps halfway through its scene.
		const bool early = sceneCaptureActive_ && sceneReplaySegments_ == 0;
		// The passes before the color replay record in parallel; the replay
		// follows the occlusion and the ray scene it reads.
		std::vector<unsigned int> replayAfter;
		if(early)
		{
			int camera = -1, ray = -1;
			if(PlanCameraDepth(true))
				camera = static_cast<int>(parallelPasses_.Add([this](ModernContext &context) { RecordCameraDepth(context); },
					{}, {cameraDepth_.DepthView(), cameraDepthMotion_ ? cameraDepth_.MotionView() : ModernTextureHandle{}}));
			if(PlanPointShadows())
				parallelPasses_.Add([this](ModernContext &context) { RecordPointShadows(context); }, {},
					{pointShadowAtlas_.View()});
			if(PlanDirectionalShadows())
			{
				for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
					parallelPasses_.Add([this, cascade](ModernContext &context) { RecordShadowCascade(context, cascade); },
						{}, {shadowMap_.DepthViews()[cascade]});
				if(rayCapturePlanned_)
				{
					ray = static_cast<int>(parallelPasses_.Add([this](ModernContext &context) { RecordRayScene(context); }));
					replayAfter.push_back(static_cast<unsigned int>(ray));
				}
			}
			if(PlanAmbientOcclusion())
			{
				std::vector<unsigned int> after;
				for(const int pass : {camera, ray})
					if(pass >= 0)
						after.push_back(static_cast<unsigned int>(pass));
				replayAfter.push_back(parallelPasses_.Add(
					[this](ModernContext &context) { RecordAmbientOcclusion(context); }, after,
					{ambientOcclusion_.View(), ambientOcclusion_.IndirectView()}));
			}
			currentWorldShadows_ = DirectionalShadowsReady();
			PrepareVolumetricLight();
			currentPointShadows_ = pointShadowFrameActive_;
		}
		// Every pose the world and its shadows draw, uploaded once before the passes record in parallel.
		std::vector<ModernStageRenderer::PaletteSource> palettes;
		palettes.reserve(worldFrameResources_.Size() + actorShadowSubmissions_.size());
		for(std::size_t index = 0; index < worldFrameResources_.Size(); ++index)
		{
			const auto &snapshot = worldFrameResources_.Get(index);
			if(snapshot.skinnedGeometry && snapshot.poseRevision && !snapshot.palette.empty())
				palettes.push_back({snapshot.poseRevision, snapshot.palette.data(),
					static_cast<int>(snapshot.palette.size() / kSkinningPaletteFloats)});
		}
		for(const ActorShadowSubmission &submission : actorShadowSubmissions_)
			if(submission.poseRevision && submission.paletteCount &&
				submission.paletteOffset + submission.paletteCount <= shadowPaletteData_.size())
			{
				palettes.push_back({submission.poseRevision, shadowPaletteData_.data() + submission.paletteOffset,
					static_cast<int>(submission.paletteCount / kSkinningPaletteFloats)});
				if(submission.hasPreviousPalette && submission.previousPoseRevision &&
					submission.previousPaletteOffset + submission.paletteCount <= shadowPaletteData_.size())
					palettes.push_back({submission.previousPoseRevision,
						shadowPaletteData_.data() + submission.previousPaletteOffset,
						static_cast<int>(submission.paletteCount / kSkinningPaletteFloats)});
			}
		stageRenderer_.UploadFramePalettes(*backend_.Context(), palettes);
		// Later draws (effects, portraits) take neither occlusion nor jitter.
		screenSpaceFrameActive_ = false;
		parallelPasses_.Run(*backend_.Device(), [this](ModernContext &) { FlushWorld(); }, replayAfter,
			!Render::CurrentDeveloperSettings().serialRecording);
		stageRenderer_.MergeStatistics();
		if(early)
			FinishDirectionalShadows();
		worldReplayed_ = true;
		SetDirectionalShadowFrame(nullptr);
		SetPointShadowFocus(nullptr);
		SetEnvironmentLightingFrame(nullptr);
	}

	void ModernRenderSystem::ReplayWorldSnapshot(std::size_t index)
	{
		const auto &snapshot = worldFrameResources_.Get(index);
		StageShaderConstants constants = snapshot.constants;
		constants.outputParameters[0] = filterEffect_.SceneLinear() ? 1.0f : 0.0f;
		if(currentWorldShadows_ && snapshot.receiveDirectionalShadow)
			PopulateDirectionalShadowConstants(&constants);
		if(currentPointShadows_ && snapshot.receivePointShadow)
			PopulatePointShadowConstants(&constants);
		if(screenReflectionFrame_ && constants.ambientOcclusion[0] > 0.5f)
		{
			constants.screenReflection[0] = 1.0f;
			constants.screenReflection[1] = kScreenReflectionDistance;
			constants.screenReflection[2] = kScreenReflectionThickness;
			constants.screenReflection[3] = kScreenReflectionRoughness;
			ViewDepthParameters(frameCamera_, constants.screenDepth);
			constants.screenDepth[3] = static_cast<float>(temporalPhase_ % kTemporalJitterPhases);
			std::copy_n(previousCamera_, 16, constants.previousViewProjection);
		}
		if(temporalFrameActive_ && constants.ambientOcclusion[0] > 0.5f)
		{
			// A smaller scene samples textures as finely as the output does.
			constants.outputParameters[1] = kTemporalTextureBias +
				std::log2(static_cast<float>(sceneWidth_) / static_cast<float>(std::max(outputWidth_, 1)));
			constants.outputParameters[2] = temporalJitter_[0];
			constants.outputParameters[3] = temporalJitter_[1];
		}
		if(worldViewRequested_ && constants.ambientOcclusion[0] > 0.5f)
			PopulateLocalProbe(constants);
		else
			std::fill(std::begin(constants.localProbeCenter), std::end(constants.localProbeCenter), 0.0f);
		if(constants.ambientOcclusion[0] > 0.5f)
		{
			constants.fogParameters[3] = 1.0f - std::clamp(environmentLighting_.haze, 0.0f, 1.0f);
			float startScale = 1.0f, densityScale = 1.0f;
			if(environmentLighting_.enabled)
				WeatherFog(environmentLighting_.skyRain, environmentLighting_.mist, &startScale, &densityScale);
			constants.fogParameters[1] *= startScale;
			constants.fogParameters[2] *= densityScale;
		}
		PopulateAmbientOcclusion(constants);
		if(constants.atmosphere[0] > 0.5f)
			PopulateAtmosphere(constants);
		PopulateCloudShadow(constants);
		const auto draw = [&]
		{
			if(snapshot.skinnedGeometry)
				stageRenderer_.DrawSkinned(backend_.Context(),
					*snapshot.skinnedGeometry,
					snapshot.batches, snapshot.palette.data(),
					static_cast<int>(snapshot.palette.size() / kSkinningPaletteFloats), constants,
					snapshot.Lights(), snapshot.worldAnchor, snapshot.depthWrite, &snapshot.textures,
					snapshot.poseRevision);
			else
				stageRenderer_.Draw(backend_.Context(), snapshot.mesh, constants,
					snapshot.Lights(), snapshot.batches, snapshot.depthWrite, &snapshot.textures);
		};
		if(constants.actorOutlineOffset[3] > 0.5f)
		{
			const auto baseConstants = constants;
			constants.environmentAmbient[3] = 0;
			constants.pointLightParameters[1] = 0; // The authored underlay uses vertex diffuse.
			constants.shadowParameters[0] = constants.shadowParameters[3] = 0;
			constants.pointShadowParameters[0] = 0;
			draw();
			constants = baseConstants;
			constants.actorOutlineOffset[3] = 0;
		}
		draw();
	}

	void ModernRenderSystem::DrawCommutativeRun(const std::vector<SceneCommands::Entry> &entries, std::size_t first,
		std::size_t end, float scaleX, float scaleY)
	{
		// A state is looked for among the run's last kStateSearch states, bounding the search; one found farther
		// back only draws apart.
		constexpr std::size_t kStateSearch = 32;
		auto &states = commutativeStates_;
		auto &groupOf = commutativeGroupOf_;
		auto &firstVertex = commutativeFirstVertex_;
		states.clear();
		groupOf.resize(end - first);
		for(std::size_t member = 0; member < end - first; ++member)
		{
			const auto &command = sceneCommands_.GetProjected(entries[first + member].index);
			std::size_t group = states.size();
			for(std::size_t searched = 0; searched < std::min(states.size(), kStateSearch); ++searched)
				if(states[states.size() - 1 - searched]->SameState(command))
				{
					group = states.size() - 1 - searched;
					break;
				}
			if(group == states.size())
				states.push_back(&command);
			groupOf[member] = static_cast<std::uint32_t>(group);
		}
		firstVertex.assign(states.size() + 1, 0);
		for(std::size_t member = 0; member < end - first; ++member)
			firstVertex[groupOf[member] + 1] += sceneCommands_.GetProjected(entries[first + member].index).count;
		for(std::size_t group = 0; group < states.size(); ++group)
			firstVertex[group + 1] += firstVertex[group];
		auto &vertices = commutativeVertices_;
		vertices.resize(firstVertex.back());
		commutativeCursor_.assign(firstVertex.begin(), firstVertex.end() - 1);
		for(std::size_t member = 0; member < end - first; ++member)
		{
			const auto &command = sceneCommands_.GetProjected(entries[first + member].index);
			const ProjectedPrimitiveVertex *source = sceneCommands_.Vertices(command);
			std::copy(source, source + command.count, vertices.begin() + commutativeCursor_[groupOf[member]]);
			commutativeCursor_[groupOf[member]] += command.count;
		}
		const bool scaled = scaleX != 1.0f || scaleY != 1.0f;
		if(scaled)
			for(auto &vertex : vertices)
			{
				vertex.position[0] *= scaleX;
				vertex.position[1] *= scaleY;
			}
		const auto scaledSize = [](int size, float scale) {
			return std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * scale)));
		};
		for(std::size_t group = 0; group < states.size(); ++group)
		{
			const auto &state = *states[group];
			projectedPrimitiveRenderer_.Draw(backend_.Context(), vertices.data() + firstVertex[group],
				firstVertex[group + 1] - firstVertex[group], state.textures, state.state, state.blend, state.depth,
				state.alphaRef, scaled ? scaledSize(state.width, scaleX) : state.width,
				scaled ? scaledSize(state.height, scaleY) : state.height);
		}
	}

	void ModernRenderSystem::FlushWorld()
	{
		if(sceneCommands_.Entries().empty())
			return;
		// Begin only at the first scene replay, so early shadow work is not counted
		// inside the World timing interval. Later segments share that interval.
		frameMetrics_.Begin(GpuProfilePass::World);
		ResolveTemporalFrame();
		++sceneReplaySegments_;
		sceneReplayedCommands_ += sceneCommands_.Entries().size();
		sceneCapturedVertexBytes_ += sceneCommands_.VertexBytes();
		bool projectedPass = false, screenPass = false;
		const bool sceneLinear = filterEffect_.SceneLinear();
		// Screen-pixel commands drawn into a scene smaller than the output; the
		// overlay target that follows a captured world layer has the output's size.
		float scaleX = 1.0f, scaleY = 1.0f;
		bool scaled = false;
		const auto updateScale = [&]
		{
			SceneScale(&scaleX, &scaleY);
			scaled = scaleX != 1.0f || scaleY != 1.0f;
		};
		updateScale();
		const auto scaledSize = [](int size, float scale) {
			return std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * scale)));
		};
		projectedPrimitiveRenderer_.SetSceneLinear(sceneLinear);
		int screenWidth = 0, screenHeight = 0;
		const auto endScreen = [&]
		{
			if(screenPass) uiRenderer_.End(backend_.Context());
			screenPass = false;
		};
		const auto &entries = sceneCommands_.Entries();
		for(std::size_t entryIndex = 0; entryIndex < entries.size(); ++entryIndex)
		{
			const auto &entry = entries[entryIndex];
			if(entry.kind != SceneCommands::Kind::Screen)
				endScreen();
			if(projectedPass != (entry.kind == SceneCommands::Kind::Projected))
			{
				if(projectedPass) projectedPrimitiveRenderer_.EndPass(backend_.Context());
				else projectedPrimitiveRenderer_.BeginPass();
				projectedPass = !projectedPass;
			}
			switch(entry.kind)
			{
			case SceneCommands::Kind::World:
			{
				// A draw through another camera (a portrait) is an overlay.
				const auto &constants = worldFrameResources_.Get(entry.index).constants;
				if(worldReplayed_ && !(frameCameraValid_ &&
					std::equal(frameCameraPosition_, frameCameraPosition_ + 3, constants.cameraPosition) &&
					SameCameraView(frameCamera_, constants.worldViewProjection, frameCameraPosition_)))
				{
					CaptureWorldLayer();
					updateScale();
				}
				ReplayWorldSnapshot(entry.index);
				break;
			}
			case SceneCommands::Kind::Screen:
			{
				const auto &command = sceneCommands_.GetScreen(entry.index);
				const int width = scaled ? scaledSize(command.width, scaleX) : command.width;
				const int height = scaled ? scaledSize(command.height, scaleY) : command.height;
				if(!screenPass || screenWidth != width || screenHeight != height)
				{
					endScreen();
					uiRenderer_.Begin(backend_.Context(), width, height, sceneLinear);
					screenPass = true;
					screenWidth = width;
					screenHeight = height;
				}
				uiRenderer_.SetBlendMode(command.blend);
				uiRenderer_.SetDepthMode(command.depth);
				uiRenderer_.SetSamplingMode(command.sampling);
				uiRenderer_.SetAddressMode(command.addressU, command.addressV);
				uiRenderer_.SetAlphaRef(command.alphaRef);
				const UiSpriteVertex *vertices = sceneCommands_.Vertices(command);
				if(scaled)
				{
					scaledScreenVertices_.assign(vertices, vertices + command.count);
					for(auto &vertex : scaledScreenVertices_)
					{
						vertex.position[0] *= scaleX;
						vertex.position[1] *= scaleY;
					}
					vertices = scaledScreenVertices_.data();
				}
				uiRenderer_.DrawTriangles(vertices, command.count, command.texture);
				break;
			}
			case SceneCommands::Kind::Projected:
			{
				const auto &command = sceneCommands_.GetProjected(entry.index);
				// A run of commands of one adding or multiplying blend that writes no depth composes the same in
				// any order: it draws once per state, each state's triangles in submission order.
				std::size_t runEnd = entryIndex + 1;
				if(command.Commutative())
					for(; runEnd < entries.size() && entries[runEnd].kind == SceneCommands::Kind::Projected; ++runEnd)
					{
						const auto &next = sceneCommands_.GetProjected(entries[runEnd].index);
						if(!next.Commutative() || next.blend != command.blend || next.depth != command.depth ||
							next.width != command.width || next.height != command.height)
							break;
					}
				if(runEnd - entryIndex > 1)
				{
					DrawCommutativeRun(entries, entryIndex, runEnd, scaled ? scaleX : 1.0f, scaled ? scaleY : 1.0f);
					entryIndex = runEnd - 1;
					break;
				}
				const ProjectedPrimitiveVertex *vertices = sceneCommands_.Vertices(command);
				// Effects submit a billboard at a time; consecutive ones of the
				// same state draw together, their triangles in submission order.
				std::size_t count = command.count;
				for(const SceneCommands::Projected *last = &command; entryIndex + 1 < entries.size() &&
					entries[entryIndex + 1].kind == SceneCommands::Kind::Projected;)
				{
					const auto &next = sceneCommands_.GetProjected(entries[entryIndex + 1].index);
					if(!last->SameDraw(next))
						break;
					count += next.count;
					last = &next;
					++entryIndex;
				}
				if(scaled)
				{
					scaledProjectedVertices_.assign(vertices, vertices + count);
					for(auto &vertex : scaledProjectedVertices_)
					{
						vertex.position[0] *= scaleX;
						vertex.position[1] *= scaleY;
					}
					vertices = scaledProjectedVertices_.data();
				}
				projectedPrimitiveRenderer_.Draw(backend_.Context(), vertices, count, command.textures,
					command.state, command.blend, command.depth, command.alphaRef,
					scaled ? scaledSize(command.width, scaleX) : command.width,
					scaled ? scaledSize(command.height, scaleY) : command.height);
				break;
			}
			case SceneCommands::Kind::Rain:
			{
				const auto &command = sceneCommands_.GetRain(entry.index);
				const int width = scaled ? scaledSize(command.width, scaleX) : command.width;
				const int height = scaled ? scaledSize(command.height, scaleY) : command.height;
				RainShaderConstants constants = command.constants;
				constants.screen[0] = static_cast<float>(width);
				constants.screen[1] = static_cast<float>(height);
				constants.screen[2] = std::max(1.0f, kRainStreakPixels * static_cast<float>(height) / 1080.0f);
				constants.cameraPosition[3] = command.focalPerHeight * static_cast<float>(height);
				constants.output[0] = temporalFrameActive_ ? temporalJitter_[0] : 0.0f;
				constants.output[1] = temporalFrameActive_ ? temporalJitter_[1] : 0.0f;
				constants.output[3] = sceneLinear ? 1.0f : 0.0f;
				rain_.Draw(*backend_.Context(), constants, command.drops, sceneCommands_.Vertices(command), command.count,
					static_cast<float>(width), static_cast<float>(height));
				break;
			}
			case SceneCommands::Kind::ClearDepth:
				if(worldReplayed_)
				{
					CaptureWorldLayer();
					updateScale();
				}
				filterEffect_.ClearDepth(backend_.Context());
				break;
			case SceneCommands::Kind::Visibility:
			{
				DepthVisibilityProbe probe = sceneCommands_.GetVisibility(entry.index);
				if(scaled)
				{
					probe.centerX *= scaleX;
					probe.centerY *= scaleY;
					probe.width = scaledSize(probe.width, scaleX);
					probe.height = scaledSize(probe.height, scaleY);
				}
				if(filterEffect_.OverlayTargetActive())
					probe.expectedSamples = 64.0f;
				projectedPrimitiveRenderer_.IssueDepthVisibility(backend_.Context(), probe);
				break;
			}
			case SceneCommands::Kind::Scissor:
			{
				const auto &command = sceneCommands_.GetScissor(entry.index);
				if(scaled)
					backend_.SetScissorRect(command.enabled, static_cast<int>(std::floor(command.left * scaleX)),
						static_cast<int>(std::floor(command.top * scaleY)), static_cast<int>(std::ceil(command.right * scaleX)),
						static_cast<int>(std::ceil(command.bottom * scaleY)));
				else
					backend_.SetScissorRect(command.enabled, command.left, command.top, command.right, command.bottom);
				break;
			}
			}
		}
		endScreen();
		if(projectedPass)
			projectedPrimitiveRenderer_.EndPass(backend_.Context());
		sceneCommands_.Clear();
		worldFrameResources_.Clear();
	}
}
