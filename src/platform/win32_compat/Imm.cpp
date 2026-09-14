#include "imm.h"

#include "platform/Input.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace
{
std::atomic<DWORD> conversionMode{IME_CMODE_ALPHANUMERIC};
std::atomic<DWORD> sentenceMode{IME_CMODE_ALPHANUMERIC};
std::atomic<bool> openStatus{false};
}

HIMC ImmGetContext(HWND window)
{
    return static_cast<HIMC>(window);
}

BOOL ImmReleaseContext(HWND, HIMC context)
{
    return context ? TRUE : FALSE;
}

LONG ImmGetCompositionString(HIMC context, DWORD index, void* buffer, DWORD capacity)
{
    if (!context)
        return -1;
    if (index == GCS_COMPSTR)
        return Priston::Platform::CopyTextComposition(false, buffer, capacity);
    if (index == GCS_RESULTSTR)
        return Priston::Platform::CopyTextComposition(true, buffer, capacity);
    return 0;
}

DWORD ImmGetCandidateList(HIMC, DWORD, CANDIDATELIST*, DWORD)
{
    // SDL delegates candidate presentation to the operating system input
    // method and does not expose that native list to applications.
    return 0;
}

DWORD ImmGetCandidateListCount(HIMC, DWORD* count)
{
    if (count)
        *count = 0;
    return 0;
}

BOOL ImmGetConversionStatus(HIMC context, DWORD* conversion, DWORD* sentence)
{
    if (!context)
        return FALSE;
    if (conversion)
        *conversion = conversionMode.load(std::memory_order_acquire);
    if (sentence)
        *sentence = sentenceMode.load(std::memory_order_acquire);
    return TRUE;
}

BOOL ImmSetConversionStatus(HIMC context, DWORD conversion, DWORD sentence)
{
    if (!context)
        return FALSE;
    conversionMode.store(conversion, std::memory_order_release);
    sentenceMode.store(sentence, std::memory_order_release);
    return TRUE;
}

BOOL ImmGetOpenStatus(HIMC context)
{
    return context && openStatus.load(std::memory_order_acquire) ? TRUE : FALSE;
}

BOOL ImmSetOpenStatus(HIMC context, BOOL open)
{
    if (!context)
        return FALSE;
    openStatus.store(open != FALSE, std::memory_order_release);
    Priston::Platform::SetTextInputEnabled(open != FALSE);
    return TRUE;
}

UINT ImmGetDescription(HKL, char* description, UINT capacity)
{
    constexpr char name[] = "System input method";
    if (!description || capacity == 0)
        return static_cast<UINT>(sizeof(name) - 1);
    const std::size_t count = std::min<std::size_t>(sizeof(name) - 1, capacity - 1);
    std::memcpy(description, name, count);
    description[count] = '\0';
    return static_cast<UINT>(count);
}

DWORD ImmGetProperty(HKL, DWORD index)
{
    return index == IGP_PROPERTY ? IME_PROP_CANDLIST_START_FROM_1 : 0;
}

BOOL ImmSetCandidateWindow(HIMC context, const CANDIDATEFORM* form)
{
    if (!context || !form)
        return FALSE;
    Priston::Platform::SetTextInputRectangle(form->ptCurrentPos.x,
                                             form->ptCurrentPos.y, 1, 1);
    return TRUE;
}

BOOL ImmSetCompositionWindow(HIMC context, const COMPOSITIONFORM* form)
{
    if (!context || !form)
        return FALSE;
    const int width = form->rcArea.right - form->rcArea.left;
    const int height = form->rcArea.bottom - form->rcArea.top;
    Priston::Platform::SetTextInputRectangle(form->ptCurrentPos.x,
                                             form->ptCurrentPos.y,
                                             width, height);
    return TRUE;
}

BOOL ImmSetCompositionFont(HIMC context, const LOGFONT*)
{
    // The native input method owns its candidate font under SDL.
    return context ? TRUE : FALSE;
}

BOOL ImmSimulateHotKey(HWND, DWORD)
{
    const bool next = !openStatus.load(std::memory_order_acquire);
    openStatus.store(next, std::memory_order_release);
    Priston::Platform::SetTextInputEnabled(next);
    return TRUE;
}

BOOL GetKeyboardLayoutName(char* name)
{
    if (!name)
        return FALSE;
    std::memcpy(name, "00000409", 9);
    return TRUE;
}

HKL LoadKeyboardLayout(const char*, UINT)
{
    return 0x0409u;
}
