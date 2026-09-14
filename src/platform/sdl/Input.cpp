#include "platform/Input.h"

#include <SDL.h>

#include <atomic>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>

namespace
{
std::atomic<bool> textInputEnabled{false};
std::mutex compositionMutex;
std::string compositionText;
std::string committedText;
int compositionCursor = 0;
int compositionSelectionLength = 0;
}

namespace Priston
{
namespace Platform
{
void SetTextInputWindow(Priston::Platform::NativeWindowHandle)
{
	// SDL does not synthesize printable WM_CHAR messages from SDL_KEYDOWN. Keep
	// its text event stream active for the lifetime of the game window; the
	// original hFocusWnd routing still decides whether an edit control receives
	// those characters. SetIME_Mode only controls composition state in game code.
	SDL_StartTextInput();
}

void SetTextInputEnabled(bool enabled)
{
	SDL_StartTextInput();
	textInputEnabled.store(enabled, std::memory_order_release);
}

bool IsTextInputEnabled()
{
	return textInputEnabled.load(std::memory_order_acquire);
}

void UpdateTextComposition(const char* text, int cursor, int selectionLength)
{
    std::lock_guard<std::mutex> lock(compositionMutex);
    compositionText = text ? text : "";
    compositionCursor = std::max(cursor, 0);
    compositionSelectionLength = std::max(selectionLength, 0);
}

void CommitTextComposition(const char* text)
{
    std::lock_guard<std::mutex> lock(compositionMutex);
    committedText = text ? text : "";
    compositionText.clear();
    compositionCursor = 0;
    compositionSelectionLength = 0;
}

long CopyTextComposition(bool committed, void* destination, std::size_t capacity)
{
    std::lock_guard<std::mutex> lock(compositionMutex);
    const std::string& source = committed ? committedText : compositionText;
    if (!destination || capacity == 0)
        return static_cast<long>(source.size());
    const std::size_t count = std::min(capacity, source.size());
    std::memcpy(destination, source.data(), count);
    return static_cast<long>(count);
}

void SetTextInputRectangle(int x, int y, int width, int height)
{
    SDL_Rect rectangle{x, y, std::max(width, 1), std::max(height, 1)};
    SDL_SetTextInputRect(&rectangle);
}
}
}
