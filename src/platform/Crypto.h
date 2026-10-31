#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace Priston::Platform
{
void RandomBytes(std::uint8_t* output, std::size_t size);
void DerivePasswordKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
                       unsigned iterations, std::uint8_t* output, std::size_t outputSize);
constexpr std::size_t HmacSha256Size = 32;
void HmacSha256(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* data, std::size_t dataSize,
                std::uint8_t* output);
}
