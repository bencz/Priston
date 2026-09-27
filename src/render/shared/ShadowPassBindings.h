#pragma once

#include <optional>

namespace Priston::Render
{
// Last shadow state issued on one context. A pass keeps it across submissions;
// a standalone draw starts from unknown state and releases what it bound.
template<class Program, class Geometry, class Buffer, class Texture>
class ShadowPassBindings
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
        if(!pass_) Forget();
    }
    // Another pipeline user replaced the recorded context state.
    void Forget() noexcept
    {
        const bool pass = pass_;
        *this = {};
        pass_ = pass;
    }

    bool BindShared() noexcept
    {
        const bool bind = !shared_;
        shared_ = true;
        return bind;
    }
    bool BindProgram(Program value) noexcept { return Update(program_, value); }
    bool BindGeometry(Geometry value) noexcept { return Update(geometry_, value); }
    bool BindPalette(Buffer value) noexcept { return Update(palette_, value); }
    bool BindAlphaTest(bool value) noexcept { return Update(alphaTest_, value); }
    bool BindAlpha(Texture value) noexcept { return Update(alpha_, value); }
    bool BindCutoutSampler() noexcept { return Update(cutoutSampler_, true); }
    void ForgetSamplers() noexcept { cutoutSampler_.reset(); }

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
    std::optional<Program> program_;
    std::optional<Geometry> geometry_;
    std::optional<Buffer> palette_;
    std::optional<bool> alphaTest_;
    std::optional<Texture> alpha_;
    std::optional<bool> cutoutSampler_;
};
}
