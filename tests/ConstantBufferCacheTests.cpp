#include "render/resources/ConstantBufferCache.h"

#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

void Run()
{
    struct Constants { std::uint32_t words[196]; };
    Priston::Render::ConstantBufferCache<Constants> cache;
    Constants first{};
    Require(!cache.Matches(first), "new storage incorrectly considered uploaded");
    cache.Commit(first);
    Require(cache.Matches(first), "committed data did not match");
    // Mutations anywhere in the block, including its final byte, must be seen.
    for(unsigned int i = 0; i < 196; ++i)
    {
        Constants changed = first;
        changed.words[i] = 0x80000000u;
        Require(!cache.Matches(changed), "changed constant not detected");
        Require(cache.Matches(first), "comparison mutated the cache");
    }
    Constants second = first;
    second.words[195] = 0x7fc00001u; // NaN bits are compared without float equality.
    Require(!cache.Matches(second), "changed tail not detected");
    // Simulate an upload failure: no Commit means subsequent attempts retry.
    Require(!cache.Matches(second), "failed upload suppressed its retry");
    cache.Commit(second);
    Require(cache.Matches(second), "identical NaN payload did not match");
    Require(!cache.Matches(first), "A/B/A transition reused overwritten contents");
    second.words[195] = 0;
    Require(!cache.Matches(second), "cache retained a pointer to caller data");
    cache.Invalidate();
    second.words[195] = 0x7fc00001u;
    Require(!cache.Matches(second), "storage recreation retained stale contents");
}
}

int main()
{
    try { Run(); }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
