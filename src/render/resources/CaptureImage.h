#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Priston
{
namespace Render
{
namespace Capture
{
    // Pixels are top-to-bottom BGR rows with four-byte row alignment. This is
    // the platform readback layout. Encoding owns RGB conversion and leaves the
    // caller's pixels unchanged.
    bool Save(const std::string& path, int width, int height,
              const std::vector<std::uint8_t>& bgr, bool jpeg);
    void DrawTimestamp(std::vector<std::uint8_t>& bgr, int width, int height,
                       const std::string& timestamp);
    std::string Timestamp(bool forFileName);
}
}
}
