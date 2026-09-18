#pragma once

#include <cstddef>

struct smMODELINFO;
struct smMOTIONINFO;

namespace Priston::Game
{
// Converts the known imported player catalogs to the engine's skill indices.
// INX has no skill-table version tag; size alone does not identify this dialect.
bool NormalizeImportedAnimationSkills(const char* path, std::size_t fileSize, smMODELINFO& model);
bool MotionSupportsSkill(const smMOTIONINFO& motion, unsigned playSkill);
}
