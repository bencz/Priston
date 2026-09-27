#include <windows.h>
#include <imm.h>

#include "platform/Input.h"
#include "platform/System.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <cstdio>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;

struct WindowState
{
    SDL_Window* native = nullptr;
    HWND handle = nullptr;
    HWND parent = nullptr;
    std::string className;
    WNDPROC procedure = nullptr;
    DWORD style = 0;
    bool edit = false;
    bool visible = false;
    RECT childRectangle{};
    std::string text;
    std::size_t textLimit = 32767;
    std::size_t selectionStart = 0;
    std::size_t selectionEnd = 0;
    std::thread::id ownerThread;
};

constexpr UINT SynchronousDispatchMessage = std::numeric_limits<UINT>::max();

struct SynchronousDispatch
{
    HWND window = nullptr;
    UINT message = WM_NULL;
    WPARAM wParam = 0;
    LPARAM lParam = 0;
    std::mutex mutex;
    std::condition_variable completedCondition;
    bool completed = false;
    LRESULT result = 0;
};

struct TimerState
{
    HWND window = nullptr;
    std::uintptr_t identifier = 0;
    std::chrono::milliseconds interval{1};
    Clock::time_point next;
    void* callback = nullptr;
    bool queued = false;
};

struct IconResource
{
    std::uintptr_t identifier = 0;
};

struct RegisteredClass
{
    WNDPROC procedure = nullptr;
    HICON icon = nullptr;
    HCURSOR cursor = nullptr;
};

struct HostState
{
    std::mutex mutex;
    std::unordered_map<std::string, RegisteredClass> classes;
    std::unordered_map<HWND, std::unique_ptr<WindowState>> windows;
    std::deque<MSG> messages;
    std::vector<TimerState> timers;
    std::vector<SDL_Cursor*> cursors;
    std::vector<std::unique_ptr<IconResource>> icons;
    std::array<bool, 256> keys{};
    HWND mainWindow = nullptr;
    HWND logicalFocus = nullptr;
    SDL_GLContext context = nullptr;
    std::uintptr_t nextTimerId = 1;
    int cursorDisplayCount = 0;
    bool initialized = false;
};

HostState& Host()
{
    static HostState host;
    return host;
}

char desktopToken;
std::array<unsigned char, 8> stockObjects{};

bool IsDesktop(HWND window)
{
    return window == reinterpret_cast<HWND>(&desktopToken);
}

WindowState* FindWindowUnlocked(HWND handle)
{
    auto& windows = Host().windows;
    const auto found = windows.find(handle);
    return found == windows.end() ? nullptr : found->second.get();
}

WindowState* FindWindow(HWND handle)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    return FindWindowUnlocked(handle);
}

void QueueMessageUnlocked(HWND window, UINT message, WPARAM wParam = 0, LPARAM lParam = 0)
{
    MSG queued{};
    queued.hwnd = window;
    queued.message = message;
    queued.wParam = wParam;
    queued.lParam = lParam;
    queued.time = SDL_GetTicks();
    int x = 0;
    int y = 0;
    SDL_GetGlobalMouseState(&x, &y);
    queued.pt = {x, y};
    Host().messages.push_back(queued);
}

void CompleteSynchronousDispatch(const std::shared_ptr<SynchronousDispatch>& dispatch,
                                 LRESULT result)
{
    {
        std::lock_guard<std::mutex> lock(dispatch->mutex);
        dispatch->result = result;
        dispatch->completed = true;
    }
    dispatch->completedCondition.notify_one();
}

void CancelSynchronousDispatchesUnlocked(HWND window)
{
    auto& messages = Host().messages;
    for (auto message = messages.begin(); message != messages.end();)
    {
        if (message->message != SynchronousDispatchMessage ||
            (window && message->hwnd != window))
        {
            ++message;
            continue;
        }

        std::unique_ptr<std::shared_ptr<SynchronousDispatch>> queuedDispatch(
            reinterpret_cast<std::shared_ptr<SynchronousDispatch>*>(message->lParam));
        CompleteSynchronousDispatch(*queuedDispatch, 0);
        message = messages.erase(message);
    }
}

WPARAM MouseButtonState()
{
    const Uint32 buttons = SDL_GetMouseState(nullptr, nullptr);
    WPARAM result = 0;
    if (buttons & SDL_BUTTON_LMASK) result |= MK_LBUTTON;
    if (buttons & SDL_BUTTON_RMASK) result |= MK_RBUTTON;
    if (buttons & SDL_BUTTON_MMASK) result |= MK_MBUTTON;
    return result;
}

int VirtualKey(SDL_Keycode key)
{
    if (key >= SDLK_a && key <= SDLK_z)
        return 'A' + static_cast<int>(key - SDLK_a);
    if (key >= SDLK_0 && key <= SDLK_9)
        return '0' + static_cast<int>(key - SDLK_0);
    if (key >= SDLK_F1 && key <= SDLK_F12)
        return VK_F1 + static_cast<int>(key - SDLK_F1);
    if (key >= SDLK_KP_0 && key <= SDLK_KP_9)
        return VK_NUMPAD0 + static_cast<int>(key - SDLK_KP_0);

    switch (key)
    {
    case SDLK_BACKSPACE: return VK_BACK;
    case SDLK_TAB: return VK_TAB;
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return VK_RETURN;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT: return VK_SHIFT;
    case SDLK_LCTRL:
    case SDLK_RCTRL: return VK_CONTROL;
    case SDLK_LALT:
    case SDLK_RALT: return VK_MENU;
    case SDLK_PAUSE: return VK_PAUSE;
    case SDLK_CAPSLOCK: return VK_CAPITAL;
    case SDLK_ESCAPE: return VK_ESCAPE;
    case SDLK_SPACE: return VK_SPACE;
    case SDLK_PAGEUP: return VK_PRIOR;
    case SDLK_PAGEDOWN: return VK_NEXT;
    case SDLK_END: return VK_END;
    case SDLK_HOME: return VK_HOME;
    case SDLK_LEFT: return VK_LEFT;
    case SDLK_UP: return VK_UP;
    case SDLK_RIGHT: return VK_RIGHT;
    case SDLK_DOWN: return VK_DOWN;
    case SDLK_INSERT: return VK_INSERT;
    case SDLK_DELETE: return VK_DELETE;
    case SDLK_KP_PLUS: return VK_ADD;
    case SDLK_KP_MINUS: return VK_SUBTRACT;
    case SDLK_SEMICOLON: return 0xba;
    case SDLK_EQUALS: return 0xbb;
    case SDLK_COMMA: return 0xbc;
    case SDLK_MINUS: return 0xbd;
    case SDLK_PERIOD: return 0xbe;
    case SDLK_SLASH: return 0xbf;
    case SDLK_BACKQUOTE: return 0xc0;
    case SDLK_LEFTBRACKET: return 0xdb;
    case SDLK_BACKSLASH: return 0xdc;
    case SDLK_RIGHTBRACKET: return 0xdd;
    case SDLK_QUOTE: return 0xde;
    default: return 0;
    }
}

LPARAM KeyParameter(const SDL_KeyboardEvent& event)
{
    std::uint32_t parameter = event.repeat ? 2u : 1u;
    parameter |= (static_cast<std::uint32_t>(event.keysym.scancode) & 0xffu) << 16u;
    if (event.keysym.mod & KMOD_ALT)
        parameter |= 1u << 29u;
    if (event.type == SDL_KEYUP)
        parameter |= (1u << 30u) | (1u << 31u);
    else if (event.repeat)
        parameter |= 1u << 30u;
    return static_cast<LPARAM>(parameter);
}

void ClearPressedKeysUnlocked()
{
    Host().keys.fill(false);
}

void QueueSdlEventUnlocked(const SDL_Event& event)
{
    auto& host = Host();
    HWND window = host.mainWindow;
    if (!window)
        return;

    switch (event.type)
    {
    case SDL_QUIT:
        QueueMessageUnlocked(window, WM_CLOSE);
        break;
    case SDL_WINDOWEVENT:
        if (event.window.windowID != SDL_GetWindowID(window))
            break;
        switch (event.window.event)
        {
        case SDL_WINDOWEVENT_CLOSE:
            QueueMessageUnlocked(window, WM_CLOSE);
            break;
        case SDL_WINDOWEVENT_EXPOSED:
            QueueMessageUnlocked(window, WM_PAINT);
            break;
        case SDL_WINDOWEVENT_MOVED:
            QueueMessageUnlocked(window, WM_MOVE, 0,
                                 MAKELPARAM(event.window.data1, event.window.data2));
            break;
        case SDL_WINDOWEVENT_SIZE_CHANGED:
            QueueMessageUnlocked(window, WM_SIZE,
                                 (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)
                                     ? SIZE_MAXIMIZED : SIZE_RESTORED,
                                 MAKELPARAM(event.window.data1, event.window.data2));
            break;
        case SDL_WINDOWEVENT_MINIMIZED:
            QueueMessageUnlocked(window, WM_SIZE, SIZE_MINIMIZED, 0);
            break;
        case SDL_WINDOWEVENT_MAXIMIZED:
        case SDL_WINDOWEVENT_RESTORED:
        {
            int width = 0;
            int height = 0;
            SDL_GetWindowSize(window, &width, &height);
            QueueMessageUnlocked(window, WM_SIZE,
                                 event.window.event == SDL_WINDOWEVENT_MAXIMIZED
                                     ? SIZE_MAXIMIZED : SIZE_RESTORED,
                                 MAKELPARAM(width, height));
            break;
        }
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            host.logicalFocus = window;
            QueueMessageUnlocked(window, WM_SETFOCUS);
            QueueMessageUnlocked(window, WM_ACTIVATE, 1);
            QueueMessageUnlocked(window, WM_NCACTIVATE, TRUE);
            break;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            ClearPressedKeysUnlocked();
            QueueMessageUnlocked(window, WM_KILLFOCUS);
            QueueMessageUnlocked(window, WM_ACTIVATE, WA_INACTIVE);
            QueueMessageUnlocked(window, WM_NCACTIVATE, FALSE);
            break;
        default:
            break;
        }
        break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
    {
        const int key = VirtualKey(event.key.keysym.sym);
        if (!key || key > 255)
            break;
        host.keys[static_cast<std::size_t>(key)] = event.type == SDL_KEYDOWN;
        const bool system = (event.key.keysym.mod & KMOD_ALT) != 0;
        const UINT message = event.type == SDL_KEYDOWN
            ? (system ? WM_SYSKEYDOWN : WM_KEYDOWN)
            : (system ? WM_SYSKEYUP : WM_KEYUP);
        QueueMessageUnlocked(window, message, static_cast<WPARAM>(key), KeyParameter(event.key));
        break;
    }
    case SDL_TEXTINPUT:
        Priston::Platform::CommitTextComposition(event.text.text);
        QueueMessageUnlocked(window, WM_IME_COMPOSITION, 0, GCS_RESULTSTR);
        for (const unsigned char* character =
                 reinterpret_cast<const unsigned char*>(event.text.text);
             *character; ++character)
        {
            QueueMessageUnlocked(window, WM_CHAR, static_cast<WPARAM>(*character), 1);
        }
        break;
    case SDL_TEXTEDITING:
        Priston::Platform::UpdateTextComposition(event.edit.text,
                                                 event.edit.start,
                                                 event.edit.length);
        QueueMessageUnlocked(window, WM_IME_COMPOSITION, 0, GCS_COMPSTR);
        break;
    case SDL_MOUSEMOTION:
        QueueMessageUnlocked(window, WM_MOUSEMOVE, MouseButtonState(),
                             MAKELPARAM(event.motion.x, event.motion.y));
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    {
        UINT message = WM_NULL;
        if (event.button.button == SDL_BUTTON_LEFT)
        {
            if (event.type == SDL_MOUSEBUTTONDOWN)
                message = event.button.clicks >= 2 ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN;
            else
                message = WM_LBUTTONUP;
        }
        else if (event.button.button == SDL_BUTTON_RIGHT)
            message = event.type == SDL_MOUSEBUTTONDOWN ? WM_RBUTTONDOWN : WM_RBUTTONUP;
        else if (event.button.button == SDL_BUTTON_MIDDLE)
            message = event.type == SDL_MOUSEBUTTONDOWN ? WM_MBUTTONDOWN : WM_MBUTTONUP;
        if (message != WM_NULL)
            QueueMessageUnlocked(window, message, MouseButtonState(),
                                 MAKELPARAM(event.button.x, event.button.y));
        break;
    }
    case SDL_MOUSEWHEEL:
    {
        int mouseX = 0;
        int mouseY = 0;
        SDL_GetMouseState(&mouseX, &mouseY);
        const int direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
        const auto delta = static_cast<std::int16_t>(event.wheel.y * direction * 120);
        const WPARAM parameter = MouseButtonState() |
            (static_cast<WPARAM>(static_cast<std::uint16_t>(delta)) << 16u);
        QueueMessageUnlocked(window, WM_MOUSEWHEEL, parameter, MAKELPARAM(mouseX, mouseY));
        break;
    }
    default:
        break;
    }
}

void PumpSdlEvents()
{
    SDL_Event event{};
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    while (SDL_PollEvent(&event))
        QueueSdlEventUnlocked(event);

    const auto now = Clock::now();
    for (TimerState& timer : host.timers)
    {
        if (timer.queued || now < timer.next)
            continue;
        timer.queued = true;
        do
        {
            timer.next += timer.interval;
        } while (timer.next <= now);
        QueueMessageUnlocked(timer.window, WM_TIMER, timer.identifier, 0);
    }
}

std::size_t PreviousUtf8Boundary(const std::string& text, std::size_t position)
{
    position = std::min(position, text.size());
    if (position == 0)
        return 0;
    --position;
    while (position > 0 && (static_cast<unsigned char>(text[position]) & 0xc0u) == 0x80u)
        --position;
    return position;
}

std::size_t NextUtf8Boundary(const std::string& text, std::size_t position)
{
    position = std::min(position, text.size());
    if (position == text.size())
        return position;
    ++position;
    while (position < text.size() && (static_cast<unsigned char>(text[position]) & 0xc0u) == 0x80u)
        ++position;
    return position;
}

void NormalizeSelection(WindowState& window)
{
    window.selectionStart = std::min(window.selectionStart, window.text.size());
    window.selectionEnd = std::min(window.selectionEnd, window.text.size());
}

std::pair<std::size_t, std::size_t> OrderedSelection(const WindowState& window)
{
    return std::minmax(window.selectionStart, window.selectionEnd);
}

void DeleteSelection(WindowState& window)
{
    const auto selection = OrderedSelection(window);
    if (selection.first == selection.second)
        return;
    window.text.erase(selection.first, selection.second - selection.first);
    window.selectionStart = window.selectionEnd = selection.first;
}

void MoveCaret(WindowState& window, std::size_t destination, bool extend)
{
    destination = std::min(destination, window.text.size());
    if (extend)
        window.selectionEnd = destination;
    else
        window.selectionStart = window.selectionEnd = destination;
}

void InsertText(WindowState& window, const char* text, std::size_t count)
{
    DeleteSelection(window);
    const std::size_t available = window.textLimit > window.text.size()
        ? window.textLimit - window.text.size() : 0;
    const std::size_t requested = count;
    count = std::min(count, available);
    while (count > 0 && count < requested &&
           (static_cast<unsigned char>(text[count]) & 0xc0u) == 0x80u)
        --count;
    window.text.insert(window.selectionEnd, text, count);
    window.selectionEnd += count;
    window.selectionStart = window.selectionEnd;
}

LRESULT EditControlProcedure(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* window = FindWindowUnlocked(handle);
    if (!window || !window->edit)
        return 0;

    NormalizeSelection(*window);
    switch (message)
    {
    case EM_GETSEL:
    {
        const auto selection = OrderedSelection(*window);
        if (wParam)
            *reinterpret_cast<DWORD*>(wParam) = static_cast<DWORD>(selection.first);
        if (lParam)
            *reinterpret_cast<DWORD*>(lParam) = static_cast<DWORD>(selection.second);
        return MAKELPARAM(std::min<std::size_t>(selection.first, 0xffffu),
                         std::min<std::size_t>(selection.second, 0xffffu));
    }
    case EM_SETSEL:
    {
        const auto rawStart = static_cast<std::intptr_t>(wParam);
        const auto rawEnd = static_cast<std::intptr_t>(lParam);
        if (rawStart < 0)
        {
            window->selectionStart = window->selectionEnd = window->text.size();
        }
        else
        {
            window->selectionStart = std::min<std::size_t>(rawStart, window->text.size());
            window->selectionEnd = rawEnd < 0
                ? window->text.size()
                : std::min<std::size_t>(rawEnd, window->text.size());
        }
        return 0;
    }
    case EM_SETLIMITTEXT:
        window->textLimit = wParam == 0 ? 32767u : static_cast<std::size_t>(wParam);
        if (window->text.size() > window->textLimit)
        {
            std::size_t count = window->textLimit;
            while (count > 0 && count < window->text.size() &&
                   (static_cast<unsigned char>(window->text[count]) & 0xc0u) == 0x80u)
                --count;
            window->text.resize(count);
            NormalizeSelection(*window);
        }
        return 0;
    case EM_GETLIMITTEXT:
        return static_cast<LRESULT>(window->textLimit);
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        const bool shift = host.keys[VK_SHIFT];
        const auto selection = OrderedSelection(*window);
        switch (static_cast<int>(wParam))
        {
        case VK_LEFT:
            MoveCaret(*window, PreviousUtf8Boundary(window->text,
                      shift ? window->selectionEnd : selection.first), shift);
            return 0;
        case VK_RIGHT:
            MoveCaret(*window, NextUtf8Boundary(window->text,
                      shift ? window->selectionEnd : selection.second), shift);
            return 0;
        case VK_HOME:
            MoveCaret(*window, 0, shift);
            return 0;
        case VK_END:
            MoveCaret(*window, window->text.size(), shift);
            return 0;
        case VK_DELETE:
            if (selection.first != selection.second)
                DeleteSelection(*window);
            else if (window->selectionEnd < window->text.size())
                window->text.erase(window->selectionEnd,
                    NextUtf8Boundary(window->text, window->selectionEnd) - window->selectionEnd);
            return 0;
        default:
            break;
        }
        return 0;
    }
    case WM_CHAR:
    case WM_SYSCHAR:
        if (wParam == VK_BACK)
        {
            const auto selection = OrderedSelection(*window);
            if (selection.first != selection.second)
                DeleteSelection(*window);
            else if (window->selectionEnd > 0)
            {
                const std::size_t previous = PreviousUtf8Boundary(window->text, window->selectionEnd);
                window->text.erase(previous, window->selectionEnd - previous);
                window->selectionStart = window->selectionEnd = previous;
            }
        }
        else if (wParam == 1)
        {
            window->selectionStart = 0;
            window->selectionEnd = window->text.size();
        }
        else if (wParam == 3)
        {
            const auto selection = OrderedSelection(*window);
            if (selection.first != selection.second)
                SDL_SetClipboardText(window->text.substr(selection.first,
                    selection.second - selection.first).c_str());
        }
        else if (wParam == 24)
        {
            const auto selection = OrderedSelection(*window);
            if (selection.first != selection.second)
            {
                SDL_SetClipboardText(window->text.substr(selection.first,
                    selection.second - selection.first).c_str());
                DeleteSelection(*window);
            }
        }
        else if (wParam == 22)
        {
            if (char* clipboard = SDL_GetClipboardText())
            {
                InsertText(*window, clipboard, std::strlen(clipboard));
                SDL_free(clipboard);
            }
        }
        else if (wParam == VK_TAB)
        {
            // The original login uses one hidden Win32 edit control for both
            // fields. HoOpening::KeyFilter observes the tab in that control,
            // saves the active value, then swaps account/password buffers.
            // Win32 multiline edits retain this character; mirror that contract
            // so the existing login state machine remains authoritative.
            const char tab = '\t';
            InsertText(*window, &tab, 1);
        }
        else if (wParam >= 0x20u && wParam <= 0xffu)
        {
            const char character = static_cast<char>(wParam);
            InsertText(*window, &character, 1);
        }
        return 0;
    default:
        return 0;
    }
}

bool InitializeSdl()
{
    auto& host = Host();
    if (host.initialized)
        return true;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0)
        return false;
    host.initialized = true;
    return true;
}

bool ConfigureOpenGL()
{
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE) != 0)
        return false;
#if defined(__APPLE__)
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG) != 0)
        return false;
#else
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0) != 0)
        return false;
#endif
    return SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) == 0 &&
           SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24) == 0 &&
           SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8) == 0 &&
           SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0) == 0 &&
           SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0) == 0;
}

std::pair<SDL_Window*, SDL_GLContext> CreateNativeWindow(const char* title, DWORD style,
                                                          int x, int y, int width, int height)
{
    Uint32 flags = SDL_WINDOW_OPENGL;
    const bool decorated = (style & WS_OVERLAPPEDWINDOW) != 0;
    if (decorated)
        flags |= SDL_WINDOW_RESIZABLE;
    else if ((style & WS_POPUP) != 0)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    if ((style & WS_VISIBLE) != 0)
        flags |= SDL_WINDOW_SHOWN;
    else
        flags |= SDL_WINDOW_HIDDEN;

    const int positionX = x == CW_USEDEFAULT ? SDL_WINDOWPOS_CENTERED : x;
    const int positionY = y == CW_USEDEFAULT ? SDL_WINDOWPOS_CENTERED : y;
    // Scene MSAA is owned by the renderer's offscreen framebuffer.
    if (!ConfigureOpenGL())
        return {nullptr, nullptr};
    SDL_Window* window = SDL_CreateWindow(title ? title : "Priston Tale",
                                           positionX, positionY, width, height, flags);
    if (!window)
        return {nullptr, nullptr};
    if(decorated)
        SDL_SetWindowMinimumSize(window, 640, 480);
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context)
    {
        SDL_GL_MakeCurrent(window, context);
        return {window, context};
    }
    SDL_DestroyWindow(window);
    return {nullptr, nullptr};
}
}

namespace Priston::Platform
{
unsigned int DisplayRefreshRate(NativeWindowHandle window)
{
    const int display = window ? SDL_GetWindowDisplayIndex(window) : 0;
    SDL_DisplayMode mode{};
    if(SDL_GetCurrentDisplayMode(display < 0 ? 0 : display, &mode) != 0 || mode.refresh_rate <= 0)
        return 60;
    return static_cast<unsigned int>(mode.refresh_rate);
}

void PumpNativeWindowEvents()
{
    SDL_PumpEvents();
}
}

HGDIOBJ GetStockObject(int object)
{
    if(object < 0 || object >= static_cast<int>(stockObjects.size()))
        return nullptr;
    return reinterpret_cast<HGDIOBJ>(&stockObjects[static_cast<std::size_t>(object)]);
}

BOOL DeleteFile(const char* path)
{
    return path && Priston::Platform::RemoveFile(path) ? TRUE : FALSE;
}

void* ShellExecute(HWND, const char*, const char* file, const char*, const char*, std::intptr_t)
{
    if(!file || !file[0])
        return reinterpret_cast<void*>(static_cast<std::intptr_t>(2));
    return SDL_OpenURL(file) == 0
        ? reinterpret_cast<void*>(static_cast<std::intptr_t>(33))
        : reinterpret_cast<void*>(static_cast<std::intptr_t>(31));
}

void OutputDebugString(const char* text)
{
    if(!text)
        return;
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    std::fputs(text, stderr);
}

ATOM RegisterClass(const WNDCLASS* windowClass)
{
    if (!windowClass || !windowClass->lpszClassName || !windowClass->lpfnWndProc)
        return 0;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    host.classes[windowClass->lpszClassName] = {
        windowClass->lpfnWndProc, windowClass->hIcon, windowClass->hCursor};
    return 1;
}

HWND FindWindow(const char* className, const char* title)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    for (const auto& entry : host.windows)
    {
        const WindowState& state = *entry.second;
        if (state.parent)
            continue;
        if (className && state.className != className)
            continue;
        if (title && state.text != title)
            continue;
        return state.handle;
    }
    return nullptr;
}

HWND CreateWindow(const char* className, const char* title, DWORD style,
                  int x, int y, int width, int height, HWND parent, HMENU,
                  HINSTANCE, LPVOID)
{
    if (!className || width <= 0 || height <= 0 || !InitializeSdl())
        return nullptr;

    auto state = std::make_unique<WindowState>();
    state->parent = parent;
    state->className = className;
    state->style = style;
    state->visible = (style & WS_VISIBLE) != 0;
    state->childRectangle = {x, y, x + width, y + height};
    state->text = title ? title : "";
    state->ownerThread = std::this_thread::get_id();

    RegisteredClass registeredClass{};
    const bool edit = std::strcmp(className, "EDIT") == 0;
    if (edit)
    {
        state->edit = true;
        state->procedure = EditControlProcedure;
        state->handle = reinterpret_cast<HWND>(state.get());
    }
    else
    {
        auto& host = Host();
        {
            std::lock_guard<std::mutex> lock(host.mutex);
            const auto registered = host.classes.find(className);
            if (registered == host.classes.end())
                return nullptr;
            registeredClass = registered->second;
            state->procedure = registeredClass.procedure;
        }
        const auto created = CreateNativeWindow(title, style, x, y, width, height);
        if (!created.first)
            return nullptr;
        state->native = created.first;
        state->handle = created.first;
        host.context = created.second;
        if (registeredClass.cursor)
            SDL_SetCursor(static_cast<SDL_Cursor*>(registeredClass.cursor));
        if (registeredClass.icon)
        {
            // Win32 embedded resources are not present in the portable binary.
            // The distribution's own logo is the corresponding portable icon.
            if (SDL_Surface* icon = SDL_LoadBMP("image/logo.bmp"))
            {
                SDL_SetWindowIcon(state->native, icon);
                SDL_FreeSurface(icon);
            }
        }
    }

    HWND handle = state->handle;
    WNDPROC procedure = state->procedure;
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        host.windows.emplace(handle, std::move(state));
        if (!edit)
        {
            host.mainWindow = handle;
            host.logicalFocus = handle;
        }
    }
    if (procedure)
        procedure(handle, WM_CREATE, 0, 0);
    return handle;
}

BOOL DestroyWindow(HWND window)
{
    auto& host = Host();
    std::unique_ptr<WindowState> removed;
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        auto found = host.windows.find(window);
        if (found == host.windows.end())
            return FALSE;
        removed = std::move(found->second);
        host.windows.erase(found);
        host.timers.erase(std::remove_if(host.timers.begin(), host.timers.end(),
            [window](const TimerState& timer) { return timer.window == window; }), host.timers.end());
        CancelSynchronousDispatchesUnlocked(window);
        if (host.logicalFocus == window)
            host.logicalFocus = nullptr;
        if (host.mainWindow == window)
            host.mainWindow = nullptr;
    }
    if (removed->procedure)
        removed->procedure(window, WM_DESTROY, 0, 0);
    if (removed->native)
    {
        if (host.context)
        {
            SDL_GL_DeleteContext(host.context);
            host.context = nullptr;
        }
        SDL_DestroyWindow(removed->native);
    }
    return TRUE;
}

BOOL ShowWindow(HWND window, int command)
{
    WindowState* state = FindWindow(window);
    if (!state)
        return FALSE;
    const BOOL wasVisible = state->visible ? TRUE : FALSE;
    state->visible = command != 0;
    if (state->native)
    {
        if (state->visible) SDL_ShowWindow(state->native);
        else SDL_HideWindow(state->native);
    }
    return wasVisible;
}

BOOL UpdateWindow(HWND window)
{
    WindowState* state = FindWindow(window);
    if (!state)
        return FALSE;
    if (state->procedure)
        state->procedure(window, WM_PAINT, 0, 0);
    return TRUE;
}

HWND SetFocus(HWND window)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    HWND previous = host.logicalFocus;
    if (window && !FindWindowUnlocked(window))
        return previous;
    host.logicalFocus = window;
    WindowState* state = FindWindowUnlocked(window);
    if (state && state->native)
        SDL_RaiseWindow(state->native);
    if (state && state->edit)
        Priston::Platform::SetTextInputEnabled(true);
    return previous;
}

BOOL SetForegroundWindow(HWND window)
{
    WindowState* state = FindWindow(window);
    if (!state || !state->native)
        return FALSE;
    SDL_RaiseWindow(state->native);
    return TRUE;
}

BOOL SetWindowText(HWND window, const char* title)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* state = FindWindowUnlocked(window);
    if (!state)
        return FALSE;
    state->text.assign(title ? title : "");
    if (state->edit && state->text.size() > state->textLimit)
        state->text.resize(state->textLimit);
    state->selectionStart = state->selectionEnd = state->text.size();
    if (state->native)
        SDL_SetWindowTitle(state->native, state->text.c_str());
    return TRUE;
}

int GetWindowText(HWND window, char* text, int capacity)
{
    if (!text || capacity <= 0)
        return 0;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* state = FindWindowUnlocked(window);
    if (!state)
    {
        text[0] = '\0';
        return 0;
    }
    const std::size_t count = std::min<std::size_t>(state->text.size(),
                                                    static_cast<std::size_t>(capacity - 1));
    std::memcpy(text, state->text.data(), count);
    text[count] = '\0';
    return static_cast<int>(count);
}

BOOL GetClientRect(HWND window, RECT* rectangle)
{
    if (!rectangle)
        return FALSE;
    WindowState* state = FindWindow(window);
    if (!state)
        return FALSE;
    if (state->native)
    {
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(state->native, &width, &height);
        *rectangle = {0, 0, width, height};
    }
    else
    {
        *rectangle = {0, 0, state->childRectangle.right - state->childRectangle.left,
                      state->childRectangle.bottom - state->childRectangle.top};
    }
    return TRUE;
}

BOOL GetWindowRect(HWND window, RECT* rectangle)
{
    if (!rectangle)
        return FALSE;
    if (IsDesktop(window))
    {
        SDL_DisplayMode mode{};
        if (SDL_GetDesktopDisplayMode(0, &mode) != 0)
            return FALSE;
        *rectangle = {0, 0, mode.w, mode.h};
        return TRUE;
    }
    WindowState* state = FindWindow(window);
    if (!state)
        return FALSE;
    if (!state->native)
    {
        *rectangle = state->childRectangle;
        return TRUE;
    }
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    SDL_GetWindowPosition(state->native, &x, &y);
    SDL_GetWindowSize(state->native, &width, &height);
    *rectangle = {x, y, x + width, y + height};
    return TRUE;
}

HWND GetDesktopWindow()
{
    return reinterpret_cast<HWND>(&desktopToken);
}

BOOL ClientToScreen(HWND window, POINT* point)
{
    if (!point)
        return FALSE;
    WindowState* state = FindWindow(window);
    if (!state || !state->native)
        return FALSE;
    int x = 0;
    int y = 0;
    SDL_GetWindowPosition(state->native, &x, &y);
    point->x += x;
    point->y += y;
    return TRUE;
}

BOOL ScreenToClient(HWND window, POINT* point)
{
    if (!point)
        return FALSE;
    WindowState* state = FindWindow(window);
    if (!state || !state->native)
        return FALSE;
    int x = 0;
    int y = 0;
    SDL_GetWindowPosition(state->native, &x, &y);
    point->x -= x;
    point->y -= y;
    return TRUE;
}

BOOL GetCursorPos(POINT* point)
{
    if (!point)
        return FALSE;
    SDL_GetGlobalMouseState(&point->x, &point->y);
    return TRUE;
}

BOOL SetCursorPos(int x, int y)
{
#if SDL_VERSION_ATLEAST(2, 0, 4)
    if (SDL_WarpMouseGlobal(x, y) == 0)
        return TRUE;
#endif
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* state = FindWindowUnlocked(host.mainWindow);
    if (!state || !state->native)
        return FALSE;
    int windowX = 0;
    int windowY = 0;
    SDL_GetWindowPosition(state->native, &windowX, &windowY);
    SDL_WarpMouseInWindow(state->native, x - windowX, y - windowY);
    return TRUE;
}

HCURSOR SetCursor(HCURSOR cursor)
{
    SDL_Cursor* previous = SDL_GetCursor();
    if (cursor)
        SDL_SetCursor(static_cast<SDL_Cursor*>(cursor));
    return static_cast<HCURSOR>(previous);
}

int ShowCursor(BOOL show)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    host.cursorDisplayCount += show ? 1 : -1;
    SDL_ShowCursor(host.cursorDisplayCount >= 0 ? SDL_ENABLE : SDL_DISABLE);
    return host.cursorDisplayCount;
}

HCURSOR LoadCursor(HINSTANCE, const char*)
{
    if (!InitializeSdl())
        return nullptr;
    SDL_Cursor* cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    if (!cursor)
        return nullptr;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    host.cursors.push_back(cursor);
    return static_cast<HCURSOR>(cursor);
}

HICON LoadIcon(HINSTANCE, const char* name)
{
    auto icon = std::make_unique<IconResource>();
    icon->identifier = reinterpret_cast<std::uintptr_t>(name);
    HICON handle = static_cast<HICON>(icon.get());
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    host.icons.push_back(std::move(icon));
    return handle;
}

BOOL PeekMessage(MSG* message, HWND window, UINT minimum, UINT maximum, UINT remove)
{
    if (!message)
        return FALSE;
    PumpSdlEvents();
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    const auto matches = [=](const MSG& candidate)
    {
        const bool correctWindow = !window || candidate.hwnd == window || candidate.message == WM_QUIT;
        const bool correctRange = (minimum == 0 && maximum == 0) ||
                                  (candidate.message >= minimum && candidate.message <= maximum);
        return correctWindow && correctRange;
    };
    const auto found = std::find_if(host.messages.begin(), host.messages.end(), matches);
    if (found == host.messages.end())
        return FALSE;
    *message = *found;
    if ((remove & PM_REMOVE) != 0)
        host.messages.erase(found);
    return TRUE;
}

BOOL WaitMessage()
{
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        if (!host.messages.empty())
            return TRUE;
    }

    SDL_Event event{};
    if (SDL_WaitEventTimeout(&event, 10) == 1)
    {
        // PeekMessage owns the conversion from SDL events to Win32-compatible
        // messages. Put the event back so the normal pump processes it once.
        SDL_PushEvent(&event);
    }
    return TRUE;
}

BOOL TranslateMessage(const MSG* message)
{
    if (!message || (message->message != WM_KEYDOWN && message->message != WM_SYSKEYDOWN))
        return FALSE;
    WPARAM character = 0;
    if (message->wParam == VK_BACK || message->wParam == VK_TAB || message->wParam == VK_RETURN)
        character = message->wParam;
    else
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        if (host.keys[VK_CONTROL] && message->wParam >= 'A' && message->wParam <= 'Z')
            character = message->wParam - 'A' + 1;
    }
    if (!character)
        return FALSE;
    return PostMessage(message->hwnd,
                       message->message == WM_SYSKEYDOWN ? WM_SYSCHAR : WM_CHAR,
                       character, message->lParam);
}

LRESULT DispatchMessage(const MSG* message)
{
    if (!message || message->message == WM_QUIT)
        return 0;
    if (message->message == SynchronousDispatchMessage)
    {
        std::unique_ptr<std::shared_ptr<SynchronousDispatch>> queuedDispatch(
            reinterpret_cast<std::shared_ptr<SynchronousDispatch>*>(message->lParam));
        const std::shared_ptr<SynchronousDispatch> dispatch = *queuedDispatch;
        WNDPROC procedure = nullptr;
        {
            auto& host = Host();
            std::lock_guard<std::mutex> lock(host.mutex);
            WindowState* state = FindWindowUnlocked(dispatch->window);
            if (state)
                procedure = state->procedure;
        }
        const LRESULT result = procedure
            ? procedure(dispatch->window, dispatch->message, dispatch->wParam, dispatch->lParam)
            : 0;
        CompleteSynchronousDispatch(dispatch, result);
        return result;
    }
    if (message->message == WM_TIMER)
    {
        void* callback = nullptr;
        {
            auto& host = Host();
            std::lock_guard<std::mutex> lock(host.mutex);
            const auto timer = std::find_if(host.timers.begin(), host.timers.end(),
                [message](const TimerState& candidate)
                {
                    return candidate.window == message->hwnd &&
                           candidate.identifier == message->wParam;
                });
            if (timer != host.timers.end())
            {
                timer->queued = false;
                callback = timer->callback;
            }
        }
        if (callback)
        {
            using TimerProcedure = void (CALLBACK*)(HWND, UINT, std::uintptr_t, DWORD);
            reinterpret_cast<TimerProcedure>(callback)(message->hwnd, WM_TIMER,
                message->wParam, message->time);
            return 0;
        }
    }
    WNDPROC procedure = nullptr;
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        WindowState* state = FindWindowUnlocked(message->hwnd);
        if (state)
            procedure = state->procedure;
    }
    return procedure
        ? procedure(message->hwnd, message->message, message->wParam, message->lParam)
        : DefWindowProc(message->hwnd, message->message, message->wParam, message->lParam);
}

LRESULT DefWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    WindowState* state = FindWindow(window);
    if (state && state->edit)
        return EditControlProcedure(window, message, wParam, lParam);
    if (message == WM_CLOSE)
        return DestroyWindow(window) ? 0 : -1;
    return 0;
}

LRESULT CallWindowProc(WNDPROC procedure, HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    return procedure ? procedure(window, message, wParam, lParam)
                     : DefWindowProc(window, message, wParam, lParam);
}

std::intptr_t SetWindowLongPtr(HWND window, int index, std::intptr_t value)
{
    if (index != GWL_WNDPROC)
        return 0;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* state = FindWindowUnlocked(window);
    if (!state)
        return 0;
    WNDPROC previous = state->procedure;
    state->procedure = reinterpret_cast<WNDPROC>(value);
    return reinterpret_cast<std::intptr_t>(previous);
}

BOOL PostMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    if (window && !FindWindowUnlocked(window))
        return FALSE;
    QueueMessageUnlocked(window, message, wParam, lParam);
    return TRUE;
}

void PostQuitMessage(int result)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    QueueMessageUnlocked(nullptr, WM_QUIT, static_cast<WPARAM>(result), 0);
}

short GetKeyState(int key)
{
    if (key < 0 || key > 255)
        return 0;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    short result = host.keys[static_cast<std::size_t>(key)] ? static_cast<short>(0x8000) : 0;
    if (key == VK_CAPITAL && (SDL_GetModState() & KMOD_CAPS))
        result |= 1;
    return result;
}

HWND GetFocus()
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    return host.logicalFocus;
}

HWND GetForegroundWindow()
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    WindowState* state = FindWindowUnlocked(host.mainWindow);
    if (state && state->native && (SDL_GetWindowFlags(state->native) & SDL_WINDOW_INPUT_FOCUS))
        return state->handle;
    return nullptr;
}

BOOL InvalidateRect(HWND window, const RECT*, BOOL)
{
    return PostMessage(window, WM_PAINT, 0, 0);
}

BOOL AdjustWindowRect(RECT* rectangle, DWORD, BOOL)
{
    // SDL_CreateWindow accepts a client-area size. Leaving this rectangle in
    // client coordinates preserves the render dimensions selected by WinMain.
    return rectangle ? TRUE : FALSE;
}

LRESULT SendMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    WNDPROC procedure = nullptr;
    std::thread::id ownerThread;
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        WindowState* state = FindWindowUnlocked(window);
        if (!state)
            return 0;
        procedure = state->procedure;
        ownerThread = state->ownerThread;
    }
    if (ownerThread == std::this_thread::get_id())
        return procedure ? procedure(window, message, wParam, lParam)
                         : DefWindowProc(window, message, wParam, lParam);

    auto dispatch = std::make_shared<SynchronousDispatch>();
    dispatch->window = window;
    dispatch->message = message;
    dispatch->wParam = wParam;
    dispatch->lParam = lParam;

    auto* queuedDispatch = new std::shared_ptr<SynchronousDispatch>(dispatch);
    {
        auto& host = Host();
        std::lock_guard<std::mutex> lock(host.mutex);
        WindowState* state = FindWindowUnlocked(window);
        if (!state || state->ownerThread != ownerThread)
        {
            delete queuedDispatch;
            return 0;
        }
        QueueMessageUnlocked(window, SynchronousDispatchMessage, 0,
                             reinterpret_cast<LPARAM>(queuedDispatch));
    }

    SDL_Event wakeEvent{};
    wakeEvent.type = SDL_USEREVENT;
    SDL_PushEvent(&wakeEvent);

    std::unique_lock<std::mutex> lock(dispatch->mutex);
    dispatch->completedCondition.wait(lock, [&dispatch] { return dispatch->completed; });
    return dispatch->result;
}

std::uintptr_t SetTimer(HWND window, std::uintptr_t timerId, UINT intervalMilliseconds,
                        void* callback)
{
    if (!window)
        return 0;
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    if (!FindWindowUnlocked(window))
        return 0;
    if (timerId == 0)
    {
        do
        {
            timerId = host.nextTimerId++;
        } while (timerId == 0);
    }
    const auto interval = std::chrono::milliseconds(std::max<UINT>(intervalMilliseconds, 10));
    const auto found = std::find_if(host.timers.begin(), host.timers.end(),
        [window, timerId](const TimerState& timer)
        {
            return timer.window == window && timer.identifier == timerId;
        });
    if (found != host.timers.end())
    {
        found->interval = interval;
        found->next = Clock::now() + interval;
        found->callback = callback;
        found->queued = false;
    }
    else
    {
        host.timers.push_back({window, timerId, interval, Clock::now() + interval,
                               callback, false});
    }
    return timerId;
}

BOOL KillTimer(HWND window, std::uintptr_t timerId)
{
    auto& host = Host();
    std::lock_guard<std::mutex> lock(host.mutex);
    const auto found = std::find_if(host.timers.begin(), host.timers.end(),
        [window, timerId](const TimerState& timer)
        {
            return timer.window == window && timer.identifier == timerId;
        });
    if (found == host.timers.end())
        return FALSE;
    host.timers.erase(found);
    return TRUE;
}

BOOL SetWindowPos(HWND window, HWND insertAfter, int x, int y, int width, int height, UINT flags)
{
    WindowState* state = FindWindow(window);
    if (!state)
        return FALSE;
    if (state->native)
    {
        if ((flags & SWP_NOMOVE) == 0)
            SDL_SetWindowPosition(state->native, x, y);
        if ((flags & SWP_NOSIZE) == 0 && width > 0 && height > 0)
            SDL_SetWindowSize(state->native, width, height);
#if SDL_VERSION_ATLEAST(2, 0, 16)
        if ((flags & SWP_NOZORDER) == 0)
            SDL_SetWindowAlwaysOnTop(state->native, insertAfter == HWND_TOP ? SDL_TRUE : SDL_FALSE);
#else
        if ((flags & SWP_NOZORDER) == 0 && insertAfter == HWND_TOP)
            SDL_RaiseWindow(state->native);
#endif
        if ((flags & SWP_SHOWWINDOW) != 0)
            SDL_ShowWindow(state->native);
    }
    else
    {
        if ((flags & SWP_NOMOVE) == 0)
        {
            const int oldWidth = state->childRectangle.right - state->childRectangle.left;
            const int oldHeight = state->childRectangle.bottom - state->childRectangle.top;
            state->childRectangle = {x, y, x + oldWidth, y + oldHeight};
        }
        if ((flags & SWP_NOSIZE) == 0)
        {
            state->childRectangle.right = state->childRectangle.left + width;
            state->childRectangle.bottom = state->childRectangle.top + height;
        }
        if ((flags & SWP_SHOWWINDOW) != 0)
            state->visible = true;
    }
    return TRUE;
}

BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint)
{
    if (!SetWindowPos(window, nullptr, x, y, width, height, SWP_NOZORDER))
        return FALSE;
    if (repaint)
        UpdateWindow(window);
    return TRUE;
}

int GetSystemMetrics(int index)
{
    SDL_DisplayMode mode{};
    if (SDL_GetDesktopDisplayMode(0, &mode) != 0)
        return 0;
    if (index == SM_CXSCREEN)
        return mode.w;
    if (index == SM_CYSCREEN)
        return mode.h;
    return 0;
}

void PristonShutdownPortableWindowHost()
{
    auto& host = Host();
    std::vector<SDL_Window*> windows;
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        if (!host.initialized)
            return;
        if (host.context)
        {
            SDL_GL_DeleteContext(host.context);
            host.context = nullptr;
        }
        for (const auto& entry : host.windows)
            if (entry.second->native)
                windows.push_back(entry.second->native);
        host.windows.clear();
        CancelSynchronousDispatchesUnlocked(nullptr);
        host.messages.clear();
        host.timers.clear();
        host.mainWindow = nullptr;
        host.logicalFocus = nullptr;
        for (SDL_Cursor* cursor : host.cursors)
            SDL_FreeCursor(cursor);
        host.cursors.clear();
        host.icons.clear();
        host.initialized = false;
    }
    for (SDL_Window* window : windows)
        SDL_DestroyWindow(window);
    SDL_Quit();
}
