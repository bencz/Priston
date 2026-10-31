#include "platform/Crypto.h"
#include <CommonCrypto/CommonHMAC.h>
#include <CommonCrypto/CommonKeyDerivation.h>
#include <Security/SecRandom.h>
#include <stdexcept>

namespace Priston::Platform
{
void RandomBytes(std::uint8_t* output, std::size_t size)
{
    if (SecRandomCopyBytes(kSecRandomDefault, size, output) != errSecSuccess)
        throw std::runtime_error("Cannot generate random bytes");
}
void DerivePasswordKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
                       unsigned iterations, std::uint8_t* output, std::size_t outputSize)
{
    if (CCKeyDerivationPBKDF(kCCPBKDF2, password.data(), password.size(), salt, saltSize,
        kCCPRFHmacAlgSHA256, iterations, output, outputSize) != kCCSuccess)
        throw std::runtime_error("Cannot derive password key");
}
void HmacSha256(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* data, std::size_t dataSize,
                std::uint8_t* output)
{
    CCHmac(kCCHmacAlgSHA256, key, keySize, data, dataSize, output);
}
}
