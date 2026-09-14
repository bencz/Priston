#pragma once

namespace Priston::Platform
{
// Installs the native process crash reporter once. The supplied name is used
// as the base name of the dump or stack-trace file.
void InstallCrashHandler(const char* applicationName);
}
