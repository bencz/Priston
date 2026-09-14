#pragma once

#include "platform/Window.h"

#include <cstddef>

namespace Priston::Platform
{
void SetTextInputWindow(NativeWindowHandle window);
void SetTextInputEnabled(bool enabled);
bool IsTextInputEnabled();
void UpdateTextComposition(const char* text, int cursor, int selectionLength);
void CommitTextComposition(const char* text);
long CopyTextComposition(bool committed, void* destination, std::size_t capacity);
void SetTextInputRectangle(int x, int y, int width, int height);
}
