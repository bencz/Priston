#include "assets/textures/ImageDecode.h"
#include <smLib3d/Library.h>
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

std::vector<unsigned char> CoverageBmp(bool legacy, bool topDown, unsigned char constant, bool mixed)
{
    auto bytes = Bmp(false, false, false);
    bytes.resize(70);
    Put(bytes, 2, static_cast<unsigned>(bytes.size()));
    Put(bytes, 18, 2); Put(bytes, 22, topDown ? unsigned(-2) : 2);
    Put(bytes, 28, 32, 2);
    // Include opaque black details and nonblack transparent background.
    const unsigned char rgba[] = {4,4,4,0, 0,0,0,255, 100,70,40,128, 90,60,30,255};
    for(unsigned y = 0; y < 2; ++y) for(unsigned x = 0; x < 2; ++x)
    {
        const auto* source = rgba + (y * 2 + x) * 4;
        auto* target = bytes.data() + 54 + ((topDown ? y : 1-y)*2+x)*4;
        target[0] = source[2]; target[1] = source[1]; target[2] = source[0];
        target[3] = mixed ? source[3] : constant;
    }
    if(legacy)
    {
        for(unsigned i = 2; i < 14; ++i) bytes[i] = static_cast<unsigned char>(bytes[i] + i*i);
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
        using Priston::Render::BmpAlphaMode;
        for(bool legacy : {false, true}) for(bool topDown : {false, true})
        for(bool mixed : {false, true}) for(unsigned char constant : {0, 128, 255})
        {
            auto bytes = CoverageBmp(legacy, topDown, constant, mixed);
            write(bytes);
            Require(Priston::Render::DecodeImageFile(path.string().c_str(), &image), "World BMP32 rejected");
            Require(!image.hasAlpha, "World BMP32 changed opacity-map policy");
            for(unsigned i = 3; i < image.rgba.size(); i += 4)
                Require(image.rgba[i] == 255, "World BMP32 became transparent");
            const auto rgbReference = image.rgba;
            Require(Priston::Render::DecodeImageFile(path.string().c_str(), &image, BmpAlphaMode::UiCoverage),
                "UI BMP32 rejected");
            Require(image.hasAlpha == (mixed || constant == 128), "UI coverage classification");
            for(unsigned i = 0; i < 4; ++i)
            {
                const unsigned char alpha[] = {0,255,128,255};
                Require(image.rgba[i*4+3] == (mixed ? alpha[i] : (constant ? constant : 255)),
                    "UI alpha or orientation changed");
                for(unsigned c = 0; c < 3; ++c)
                    Require(image.rgba[i*4+c] == rgbReference[i*4+c], "UI coverage altered RGB");
            }
            const auto reference = image.rgba;
            bytes.pop_back(); write(bytes);
            Require(!Priston::Render::DecodeImageFile(path.string().c_str(), &image, BmpAlphaMode::UiCoverage) &&
                image.rgba == reference, "Truncated coverage mutated output");
        }
        smLib3d::Image png;
        png.width = 2;
        png.height = 1;
        png.rgba = {255, 0, 0, 0, 0, 0, 255, 128};
        const auto encoded = smLib3d::EncodePng(png);
        write(encoded);
        Priston::Render::DecodedImage decoded;
        Require(Priston::Render::DecodeImageFile(path.string().c_str(), &decoded) &&
            decoded.width == 2 && decoded.height == 1 && decoded.hasAlpha && decoded.rgba == png.rgba,
            "Converted PNG pixels or coverage changed");
        auto truncated = encoded;
        truncated.resize(24);
        write(truncated);
        Require(!Priston::Render::DecodeImageFile(path.string().c_str(), &decoded) && decoded.rgba == png.rgba,
            "Truncated PNG accepted or changed output");
        write(smLib3d::EncodeJpeg(png));
        Require(Priston::Render::DecodeImageFile(path.string().c_str(), &decoded) &&
            decoded.width == 2 && decoded.height == 1 && !decoded.hasAlpha &&
            decoded.rgba[3] == 255 && decoded.rgba[7] == 255, "JPEG texture coverage changed");
        std::cout << "BMP, PNG/JPEG, world/UI coverage and truncation passed.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
