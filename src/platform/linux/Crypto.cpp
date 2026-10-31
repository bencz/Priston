#include "platform/Crypto.h"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <climits>
#include <stdexcept>

namespace Priston::Platform
{
void RandomBytes(std::uint8_t* output, std::size_t size)
{
    if (size > INT_MAX || RAND_bytes(output, static_cast<int>(size)) != 1)
        throw std::runtime_error("Cannot generate random bytes");
}
void DerivePasswordKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
                       unsigned iterations, std::uint8_t* output, std::size_t outputSize)
{
    if (password.size() > INT_MAX || saltSize > INT_MAX || outputSize > INT_MAX || iterations > INT_MAX ||
        PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()), salt, static_cast<int>(saltSize),
            static_cast<int>(iterations), EVP_sha256(), static_cast<int>(outputSize), output) != 1)
        throw std::runtime_error("Cannot derive password key");
}
void HmacSha256(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* data, std::size_t dataSize,
                std::uint8_t* output)
{
    unsigned length = 0;
    if (keySize > INT_MAX || !HMAC(EVP_sha256(), key, static_cast<int>(keySize), data, dataSize, output, &length) ||
        length != HmacSha256Size)
        throw std::runtime_error("Cannot compute an HMAC");
}
}
