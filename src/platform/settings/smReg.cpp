#include <windows.h>

#include "platform/settings/smreg.h"

#include "platform/AtomicFile.h"
#include "platform/FileSystem.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <utility>
#include <vector>

namespace
{
constexpr const char* RegistryFileName = "ptReg.rgx";
constexpr std::size_t RegistryValueCapacity = 128;

struct RegistryEntry
{
	std::string name;
	std::string value;
};

std::mutex registryMutex;
std::vector<RegistryEntry> registryEntries;
bool registryLoaded = false;
std::array<char, RegistryValueCapacity> registryValueBuffer{};

bool EqualName(const std::string& left, const char* right)
{
	if(right == nullptr || left.size() != std::char_traits<char>::length(right))
	{
		return false;
	}

	for(std::size_t index = 0; index < left.size(); ++index)
	{
		const unsigned char leftCharacter = static_cast<unsigned char>(left[index]);
		const unsigned char rightCharacter = static_cast<unsigned char>(right[index]);
		if(std::tolower(leftCharacter) != std::tolower(rightCharacter))
		{
			return false;
		}
	}

	return true;
}

bool ReadQuotedString(const std::string& line, std::size_t& position, std::string& value)
{
	while(position < line.size() && std::isspace(static_cast<unsigned char>(line[position])))
	{
		++position;
	}

	if(position >= line.size() || line[position] != '"')
	{
		return false;
	}

	++position;
	value.clear();
	while(position < line.size())
	{
		const char character = line[position++];
		if(character == '"')
		{
			return true;
		}

		if(character == '\\' && position < line.size() &&
			(line[position] == '\\' || line[position] == '"'))
		{
			value.push_back(line[position++]);
			continue;
		}

		value.push_back(character);
	}

	return false;
}

void LoadRegistryFile()
{
	if(registryLoaded)
	{
		return;
	}

	registryLoaded = true;
	registryEntries.clear();

	FILE* file = Priston::Platform::OpenFile(RegistryFileName, "rb");
	if(file == nullptr)
	{
		return;
	}

	std::array<char, 512> lineBuffer{};
	while(std::fgets(lineBuffer.data(), static_cast<int>(lineBuffer.size()), file) != nullptr)
	{
		const std::string line(lineBuffer.data());
		std::size_t position = 0;
		RegistryEntry entry;
		if(!ReadQuotedString(line, position, entry.name) ||
			!ReadQuotedString(line, position, entry.value) ||
			entry.name.empty() || entry.name.size() >= RegistryValueCapacity ||
			entry.value.size() >= RegistryValueCapacity)
		{
			continue;
		}

		const auto existing = std::find_if(registryEntries.begin(), registryEntries.end(),
			[&entry](const RegistryEntry& candidate)
			{
				return EqualName(candidate.name, entry.name.c_str());
			});
		if(existing == registryEntries.end())
		{
			registryEntries.push_back(std::move(entry));
		}
		else
		{
			existing->value = std::move(entry.value);
		}
	}

	std::fclose(file);
}

std::string EscapeQuotedString(const std::string& value)
{
	std::string escaped;
	escaped.reserve(value.size());
	for(const char character : value)
	{
		if(character == '\\' || character == '"')
		{
			escaped.push_back('\\');
		}
		escaped.push_back(character);
	}
	return escaped;
}

bool SaveRegistryFile()
{
	std::string contents;
	for(const RegistryEntry& entry : registryEntries)
	{
		contents += '"';
		contents += EscapeQuotedString(entry.name);
		contents += "\" \"";
		contents += EscapeQuotedString(entry.value);
		contents += "\"\r\n";
	}

	std::string error;
	const std::string path = Priston::Platform::NormalizeAssetPath(RegistryFileName);
	return Priston::Platform::WriteFileAtomically(path, contents, error);
}

auto FindEntry(const char* name)
{
	return std::find_if(registryEntries.begin(), registryEntries.end(),
		[name](const RegistryEntry& entry)
		{
			return EqualName(entry.name, name);
		});
}
}

char* GetRegString(HKEY, const char*, const char* registryName)
{
	if(registryName == nullptr)
	{
		return nullptr;
	}

	const std::lock_guard<std::mutex> lock(registryMutex);
	LoadRegistryFile();
	const auto entry = FindEntry(registryName);
	if(entry == registryEntries.end())
	{
		return nullptr;
	}

	std::copy(entry->value.begin(), entry->value.end(), registryValueBuffer.begin());
	registryValueBuffer[entry->value.size()] = '\0';
	return registryValueBuffer.data();
}

int SetRegString(HKEY, const char*, const char* registryName, const char* data)
{
	if(registryName == nullptr || data == nullptr || registryName[0] == '\0' ||
		std::char_traits<char>::length(registryName) >= RegistryValueCapacity ||
		std::char_traits<char>::length(data) >= RegistryValueCapacity)
	{
		return FALSE;
	}

	const std::lock_guard<std::mutex> lock(registryMutex);
	LoadRegistryFile();
	const auto entry = FindEntry(registryName);
	if(entry == registryEntries.end())
	{
		registryEntries.push_back({registryName, data});
	}
	else
	{
		entry->value = data;
	}

	return SaveRegistryFile() ? TRUE : FALSE;
}

int SetRegStrings(const std::vector<std::pair<std::string, std::string>>& values)
{
	for(const auto& value : values)
		if(value.first.empty() || value.first.size() >= RegistryValueCapacity ||
			value.second.size() >= RegistryValueCapacity)
			return FALSE;

	const std::lock_guard<std::mutex> lock(registryMutex);
	LoadRegistryFile();
	for(const auto& value : values)
	{
		const auto entry = FindEntry(value.first.c_str());
		if(entry == registryEntries.end())
			registryEntries.push_back({value.first, value.second});
		else
			entry->value = value.second;
	}
	return SaveRegistryFile() ? TRUE : FALSE;
}

int DeleteRegValue(HKEY, const char*, const char* registryName)
{
	if(registryName == nullptr)
	{
		return FALSE;
	}

	const std::lock_guard<std::mutex> lock(registryMutex);
	LoadRegistryFile();
	const auto entry = FindEntry(registryName);
	if(entry == registryEntries.end())
	{
		return FALSE;
	}

	registryEntries.erase(entry);
	return SaveRegistryFile() ? TRUE : FALSE;
}
