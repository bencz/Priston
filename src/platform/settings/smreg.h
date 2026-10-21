#pragma once

#include <string>
#include <utility>
#include <vector>

char* GetRegString(HKEY root, const char* path, const char* name);
int SetRegString(HKEY root, const char* path, const char* name, const char* data);
// Sets several values and rewrites ptReg.rgx once.
int SetRegStrings(const std::vector<std::pair<std::string, std::string>>& values);
int DeleteRegValue(HKEY root, const char* path, const char* name);
