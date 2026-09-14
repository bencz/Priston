#pragma once

#include <string>

namespace Priston
{
namespace Platform
{
	// The caller resolves the path and creates its parent directory. Write a unique
	// sibling temporary file, flush and close it, then replace the destination.
	// Failure before replacement preserves the destination and removes the temporary.
	// POSIX also fsyncs the parent after replacement; failure there reports a
	// committed write whose durability could not be confirmed. No multi-file transaction.
	bool WriteFileAtomically(const std::string &path, const std::string &contents, std::string &error);

	// Missing files succeed; directories and other removal failures report an error.
	bool RemoveFileIfExists(const std::string &path, std::string &error);
}
}
