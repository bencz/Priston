#pragma once

#include "render/resources/CaptureImage.h"
#include <cstdlib>
#include <filesystem>
#include <stdexcept>

// Opt-in readbacks, never enabled by CTest. Reuse the production lossless BMP
// writer; each run must use a fresh directory so earlier evidence is preserved.
inline void SaveRenderEvidence(const std::vector<unsigned char>& rgba, int width, int height,
    const std::string& name)
{
    const char* directory = std::getenv("PRISTON_TEST_RENDER_EVIDENCE");
    if(!directory || !*directory) return;
    const auto path = std::filesystem::path(directory) / (name + ".bmp");
    std::filesystem::create_directories(path.parent_path());
    if(std::filesystem::exists(path)) throw std::runtime_error("Render evidence already exists: " + path.string());
    const std::size_t stride = (std::size_t(width) * 3 + 3) & ~std::size_t(3);
    std::vector<std::uint8_t> bgr(stride * height);
    for(int y = 0; y < height; ++y)
    {
#ifdef PRISTON_RENDER_OPENGL
        const int sourceY = height - 1 - y;
#else
        const int sourceY = y;
#endif
        for(int x = 0; x < width; ++x)
            for(int channel = 0; channel < 3; ++channel)
                bgr[y * stride + x * 3 + channel] = rgba[(sourceY * width + x) * 4 + 2 - channel];
    }
    if(!Priston::Render::Capture::Save(path.string(), width, height, bgr, false))
        throw std::runtime_error("Render evidence write failed: " + path.string());
}
