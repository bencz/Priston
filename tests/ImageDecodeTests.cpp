#include "assets/textures/ImageDecode.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void Put(std::vector<unsigned char>& bytes, unsigned offset, unsigned value, unsigned size = 4)
{
    for (unsigned i = 0; i < size; ++i) bytes[offset + i] = static_cast<unsigned char>(value >> (i * 8));
}
std::vector<unsigned char> Bmp(bool palette, bool legacy, bool zeroOffset)
{
    const unsigned offset = palette ? 62 : 54;
    std::vector<unsigned char> bytes(offset + 4);
    bytes[0] = 'B'; bytes[1] = 'M';
    Put(bytes, 2, static_cast<unsigned>(bytes.size()));
    Put(bytes, 10, zeroOffset ? 0 : offset);
    Put(bytes, 14, 40); Put(bytes, 18, 1); Put(bytes, 22, 1);
    Put(bytes, 26, 1, 2); Put(bytes, 28, palette ? 8 : 24, 2);
    if (palette)
    {
        Put(bytes, 46, 2); // Two BGRA palette entries.
        bytes[58] = 30; bytes[59] = 20; bytes[60] = 10;
        bytes[offset] = 1;
    }
    else { bytes[offset] = 30; bytes[offset + 1] = 20; bytes[offset + 2] = 10; }
    if (legacy)
    {
        for (unsigned i = 2; i < 14; ++i) bytes[i] = static_cast<unsigned char>(bytes[i] + i * i);
        bytes[0] = 'A'; bytes[1] = '8';
    }
    return bytes;
}
}
int main()
{
    try
    {
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-bmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".bmp");
        struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code e; std::filesystem::remove(path, e); } } cleanup{path};
        const auto write = [&](const std::vector<unsigned char>& bytes) {
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            f.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        };
        for (bool palette : {false, true}) for (bool legacy : {false, true})
        {
            for (bool zero : {false, true})
            {
                if (zero && !legacy) continue;
                auto bytes = Bmp(palette, legacy, zero);
                write(bytes);
                Priston::Render::DecodedImage image;
                Require(Priston::Render::DecodeImageFile(path.string().c_str(), &image), "Supported BMP rejected");
                Require(image.width == 1 && image.height == 1 && image.rgba == std::vector<unsigned char>({10,20,30,255}),
                    "BMP pixels or opacity changed");
                bytes.pop_back(); write(bytes);
                Require(!Priston::Render::DecodeImageFile(path.string().c_str(), &image), "Truncated pixels accepted");
                Require(image.rgba == std::vector<unsigned char>({10,20,30,255}), "Failed decode modified previous image");
            }
        }
        auto invalid = Bmp(false, true, false);
        invalid[10] = static_cast<unsigned char>(53 + 100); // Explicit offset overlaps DIB.
        write(invalid);
        Priston::Render::DecodedImage image;
        Require(!Priston::Render::DecodeImageFile(path.string().c_str(), &image), "Invalid nonzero offset inferred away");
        std::cout << "Plain/A8 BMP pixels, inferred offset, palette and truncation passed.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
