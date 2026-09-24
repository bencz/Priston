#pragma once

#include <smLib3d/Library.h>

namespace smLib3d::detail
{
std::vector<std::uint8_t> ReadFile(const std::filesystem::path &path, const Limits &limits);
void AtomicWrite(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes, bool replace);
}
