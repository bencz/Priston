#include "platform/Crypto.h"
#include <windows.h>
#include <bcrypt.h>
#include <limits>
#include <stdexcept>

namespace Priston::Platform
{
void RandomBytes(std::uint8_t* output, std::size_t size)
{
    if (size > std::numeric_limits<ULONG>::max() ||
        BCryptGenRandom(nullptr, output, static_cast<ULONG>(size), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        throw std::runtime_error("Cannot generate random bytes");
}
void DerivePasswordKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
                       unsigned iterations, std::uint8_t* output, std::size_t outputSize)
{
    if (password.size() > std::numeric_limits<ULONG>::max() || saltSize > std::numeric_limits<ULONG>::max() ||
        outputSize > std::numeric_limits<ULONG>::max()) throw std::runtime_error("Password key input is too large");
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
        throw std::runtime_error("Cannot open password key provider");
    const auto status = BCryptDeriveKeyPBKDF2(algorithm,
        reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())), static_cast<ULONG>(password.size()),
        const_cast<PUCHAR>(salt), static_cast<ULONG>(saltSize), iterations, output, static_cast<ULONG>(outputSize), 0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0) throw std::runtime_error("Cannot derive password key");
}
void HmacSha256(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* data, std::size_t dataSize,
                std::uint8_t* output)
{
    static const BCRYPT_ALG_HANDLE algorithm = [] {
        BCRYPT_ALG_HANDLE handle = nullptr;
        if (BCryptOpenAlgorithmProvider(&handle, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
            throw std::runtime_error("Cannot open the HMAC provider");
        return handle;
    }();
    if (keySize > std::numeric_limits<ULONG>::max() || dataSize > std::numeric_limits<ULONG>::max() ||
        BCryptHash(algorithm, const_cast<PUCHAR>(key), static_cast<ULONG>(keySize), const_cast<PUCHAR>(data),
            static_cast<ULONG>(dataSize), output, static_cast<ULONG>(HmacSha256Size)) < 0)
        throw std::runtime_error("Cannot compute an HMAC");
}
}
