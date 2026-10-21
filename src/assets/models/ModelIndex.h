#pragma once

#include <cstddef>
#include "ModelMetadata.h"

namespace Priston::ModelIndex
{
constexpr std::size_t LegacyFileSize52 = 67084;
constexpr std::size_t LegacyFileSize104 = 95268;

bool IsSupportedFileSize(std::size_t fileSize);
bool Read(const char* path, std::size_t fileSize, smMODELINFO& modelInfo);
// A talk (face) index such as TN-003f.inx owns an NPC's talk motions and loads
// only as the talk link of its body index (szTalkLinkFile); on its own it is no
// character model (its body motions carry no keywords).
bool IsTalkModelFile(const char* path, std::size_t fileSize);
// Bounded lookup of one frozen 16-byte slot, including the final name's
// historical spill into unused slots. candidate must be null-terminated.
bool MatchesGroupName(const _MODELGROUP& group, int index, const char* candidate);
}
