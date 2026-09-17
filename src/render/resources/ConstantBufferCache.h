#pragma once

#include <array>
#include <cstring>
#include <type_traits>

namespace Priston::Render
{
// Mirrors the last successful upload to one privately owned GPU buffer. This
// tracks contents, not binding state: callers still bind the buffer for each
// pass. Invalidate whenever its storage is destroyed or replaced. Do not share
// the cache between buffers, contexts, or external writers.
template<class Constants>
class ConstantBufferCache
{
    static_assert(std::is_trivially_copyable_v<Constants>);
public:
    bool Matches(const Constants& data) const
    {
        return valid_ && std::memcmp(bytes_.data(), &data, sizeof(data)) == 0;
    }

    // Call only after a successful upload; a failed map must remain retryable.
    void Commit(const Constants& data)
    {
        std::memcpy(bytes_.data(), &data, sizeof(data));
        valid_ = true;
    }

    void Invalidate() { valid_ = false; }

private:
    std::array<unsigned char, sizeof(Constants)> bytes_{};
    bool valid_ = false;
};
}
