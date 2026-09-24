#pragma once

#include <cstdint>

namespace smLib3d::detail::imageCodec
{
bool Inspect(const std::uint8_t *bytes, int size, int *width, int *height, int *components);
bool Is16Bit(const std::uint8_t *bytes, int size);
std::uint8_t *Decode(const std::uint8_t *bytes, int size, int *width, int *height, int *components);
void Free(void *pixels);
std::uint8_t *Encode(const std::uint8_t *rgba, int stride, int width, int height, int *size);
bool EncodeJpeg(const std::uint8_t *rgba, int width, int height, int quality,
    void (*write)(void *, void *, int), void *context);
}
