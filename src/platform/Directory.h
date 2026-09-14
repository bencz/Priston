#pragma once

#include <string>
#include <vector>

namespace Priston::Platform
{
// Returns directory entry names without imposing an ordering policy.
// Content loaders remain responsible for filtering and sorting the result.
bool ListDirectoryNames(const std::string& path, std::vector<std::string>& names);
}
