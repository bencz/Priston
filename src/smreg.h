#pragma once

char* GetRegString(HKEY root, const char* path, const char* name);
int SetRegString(HKEY root, const char* path, const char* name, const char* data);
int DeleteRegValue(HKEY root, const char* path, const char* name);
