#pragma once

#include "render/materials/MaterialDescriptor.h"
#include "presentation/ui/UiDrawList.h"
#include <array>
#include <optional>
#include <utility>

namespace Priston::Render
{
// Last projected-primitive state issued on one context. Inside a pass, draws
// change only what differs; a standalone draw binds everything and releases.
template<class Texture, class Sampler>
class ProjectedPassBindings
{
public:
    void BeginPass() noexcept
    {
        *this = {};
        pass_ = true;
    }
    // True when the pass bound state that its owner must release.
    bool EndPass() noexcept
    {
        const bool release = pass_ && shared_;
        *this = {};
        return release;
    }
    bool InPass() const noexcept { return pass_; }
    void BeginDraw() noexcept
    {
        if(!pass_) *this = {};
    }

    bool BindShared() noexcept
    {
        const bool bind = !shared_;
        shared_ = true;
        return bind;
    }
    bool BindViewport(int width, int height) noexcept { return Update(viewport_, std::pair{width, height}); }
    bool BindBlend(UiBlendMode mode, bool colorWrite) noexcept { return Update(blend_, std::pair{mode, colorWrite}); }
    bool BindDepth(UiDepthMode mode) noexcept { return Update(depth_, mode); }
    bool BindCull(CullMode mode) noexcept { return Update(cull_, mode); }
    bool BindTexture(unsigned stage, Texture value) noexcept { return Update(textures_[stage], value); }
    bool BindSampler(unsigned stage, Sampler value) noexcept { return Update(samplers_[stage], value); }

private:
    template<class T>
    static bool Update(std::optional<T>& slot, const T& value) noexcept
    {
        if(slot && *slot == value) return false;
        slot = value;
        return true;
    }

    bool pass_ = false;
    bool shared_ = false;
    std::optional<std::pair<int, int>> viewport_;
    std::optional<std::pair<UiBlendMode, bool>> blend_;
    std::optional<UiDepthMode> depth_;
    std::optional<CullMode> cull_;
    std::array<std::optional<Texture>, kMaxMaterialTextureStages> textures_;
    std::array<std::optional<Sampler>, kMaxMaterialTextureStages> samplers_;
};
}
