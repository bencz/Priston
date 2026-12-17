#pragma once

#include <filesystem>

namespace Priston::Assets
{
// The character models each field showed, learned as its actors load and kept in <directory>/<field>.txt, so a later
// visit preloads its monsters and NPCs on background jobs before they spawn. Game thread only.
// Default directory: <working directory>/cache/field-models.
void SetFieldModelDirectory(const std::filesystem::path &directory);

// Records a character model an actor loaded while the player stood in field.
void NoteFieldModel(const char *field, const char *model);

// Starts preloading the models field showed before (PreloadCharacterModel). The two most recently preloaded fields
// (the current one and its neighbour) keep their models; an older field's are retired to the model cache.
void PreloadFieldModels(const char *field);

// Waits for outstanding preloads and releases every field's models.
void ClearFieldModels();
}
