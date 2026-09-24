#include "ImageCodecBackend.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "stb_image.h"
#include "stb_image_write.h"

namespace smLib3d::detail::imageCodec
{
bool Inspect(const std::uint8_t *bytes, int size, int *width, int *height, int *components)
{
	return stbi_info_from_memory(bytes, size, width, height, components) != 0;
}

bool Is16Bit(const std::uint8_t *bytes, int size)
{
	return stbi_is_16_bit_from_memory(bytes, size) != 0;
}

std::uint8_t *Decode(const std::uint8_t *bytes, int size, int *width, int *height, int *components)
{
	return stbi_load_from_memory(bytes, size, width, height, components, 4);
}

void Free(void *pixels)
{
	stbi_image_free(pixels);
}

std::uint8_t *Encode(const std::uint8_t *rgba, int stride, int width, int height, int *size)
{
	return stbi_write_png_to_mem(rgba, stride, width, height, 4, size);
}

bool EncodeJpeg(const std::uint8_t *rgba, int width, int height, int quality,
    void (*write)(void *, void *, int), void *context)
{
    return stbi_write_jpg_to_func(write, context, width, height, 4, rgba, quality) != 0;
}
}
