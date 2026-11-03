#include "render/shared/Rain.h"

#include <random>

namespace Priston::Render
{
std::vector<RainDropVertex> BuildRainDrops()
{
    constexpr int kDrops = kRainNearDrops + kRainFarDrops;
    static constexpr float kCorners[4][2] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    std::mt19937 random(0x44524F50u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::vector<RainDropVertex> vertices(static_cast<std::size_t>(kDrops) * 4);
    for(int drop = 0; drop < kDrops; ++drop)
    {
        const float seed[4] = {unit(random), unit(random), unit(random), unit(random)};
        const float layer = drop < kRainNearDrops ? 0.0f : 1.0f;
        for(int corner = 0; corner < 4; ++corner)
        {
            RainDropVertex &vertex = vertices[static_cast<std::size_t>(drop) * 4 + corner];
            for(int c = 0; c < 4; ++c)
                vertex.seed[c] = seed[c];
            vertex.corner[0] = kCorners[corner][0];
            vertex.corner[1] = kCorners[corner][1];
            vertex.corner[2] = layer;
            vertex.corner[3] = 0.0f;
        }
    }
    return vertices;
}
} // namespace Priston::Render
