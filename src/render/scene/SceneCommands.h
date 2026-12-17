#pragma once

#include <cstddef>
#include <vector>

#include "render/scene/ProjectedPrimitive.h"
#include "render/scene/DepthVisibility.h"
#include "render/shared/PassConstants.h"
#include "render/shared/Rain.h"

namespace Priston::Render
{
	struct UiTexture;

	// An ordered segment of the scene, ending at a readback, mutable texture,
	// target change or explicit UI flush. Geometry lives in flat reusable arenas;
	// command indices survive vector growth. Commands are never sorted; replay
	// draws adjacent commands of identical state as one draw, in order.
	class SceneCommands
	{
	public:
		enum class Kind { World, Screen, Projected, ClearDepth, Scissor, Visibility, Rain };
		struct Entry
		{
			Kind kind;
			std::size_t index;
		};
		struct Primitive
		{
			std::size_t offset = 0;
			std::size_t count = 0;
			UiBlendMode blend = UiBlendMode::Alpha;
			UiDepthMode depth = UiDepthMode::Off;
			float alphaRef = 0.0f;
			int width = 0;
			int height = 0;
		};
		struct Screen : Primitive
		{
			const UiTexture *texture = nullptr;
			UiSamplingMode sampling = UiSamplingMode::Point;
			UiAddressMode addressU = UiAddressMode::Clamp;
			UiAddressMode addressV = UiAddressMode::Clamp;
		};
		struct Projected : Primitive
		{
			const UiTexture *textures[kMaxMaterialTextureStages] = {};
			ProjectedPrimitiveState state{};
			// Same textures, state and target: the next command's triangles may
			// draw in this command's draw, in order.
			bool SameDraw(const Projected &next) const;
			// Same textures, state, blend, depth mode, alpha reference and target, wherever its vertices lie.
			bool SameState(const Projected &next) const;
			// An adding or multiplying blend that writes no depth: draws of it compose the same in any order.
			bool Commutative() const;
		};
		// The frame's rain: its constants but the target's size, the focal length and the jitter, which replay
		// sets for the target it draws into; the near and far drops, and the splashes' vertices.
		struct Rain
		{
			RainShaderConstants constants{};
			int drops[2] = {};
			// The focal length per pixel of the target's height, and the screen it was submitted for.
			float focalPerHeight = 0.0f;
			int width = 0;
			int height = 0;
			std::size_t offset = 0;
			std::size_t count = 0;
		};
		struct Scissor
		{
			bool enabled;
			int left, top, right, bottom;
		};

		void AddWorld(std::size_t snapshotIndex);
		void AddScreen(Screen command, const UiSpriteVertex *vertices, std::size_t count);
		void AddProjected(Projected command, const ProjectedPrimitiveVertex *vertices, std::size_t count);
		void AddClearDepth();
		void AddScissor(Scissor command);
		void AddVisibility(DepthVisibilityProbe command);
		void AddRain(Rain command, const RainSplashVertex *splashes, std::size_t count);
		void Clear();

		const std::vector<Entry> &Entries() const { return entries_; }
		const Screen &GetScreen(std::size_t index) const { return screens_[index]; }
		const Projected &GetProjected(std::size_t index) const { return projected_[index]; }
		const Scissor &GetScissor(std::size_t index) const { return scissors_[index]; }
		const DepthVisibilityProbe &GetVisibility(std::size_t index) const { return visibility_[index]; }
		const Rain &GetRain(std::size_t index) const { return rain_[index]; }
		const UiSpriteVertex *Vertices(const Screen &command) const { return screenVertices_.data() + command.offset; }
		const ProjectedPrimitiveVertex *Vertices(const Projected &command) const { return projectedVertices_.data() + command.offset; }
		const RainSplashVertex *Vertices(const Rain &command) const { return splashVertices_.data() + command.offset; }
		std::size_t VertexBytes() const;

	private:
		std::vector<Entry> entries_;
		std::vector<Screen> screens_;
		std::vector<Projected> projected_;
		std::vector<Scissor> scissors_;
		std::vector<DepthVisibilityProbe> visibility_;
		std::vector<Rain> rain_;
		std::vector<RainSplashVertex> splashVertices_;
		std::vector<UiSpriteVertex> screenVertices_;
		std::vector<ProjectedPrimitiveVertex> projectedVertices_;
	};
}
