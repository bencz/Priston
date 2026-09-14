#pragma once

#include <cstddef>

struct smTRNAS_PLAYERINFO;

namespace Priston::Server::FixedNpcFile
{
bool Load(const char* path, smTRNAS_PLAYERINFO* records, std::size_t recordCount);
bool Save(const char* path, const smTRNAS_PLAYERINFO* records, std::size_t recordCount);
}
