#include <windows.h>

#include <SDL.h>

#include <cstdio>

int MessageBox(HWND window, const char* text, const char* caption, UINT type)
{
    Uint32 flags = SDL_MESSAGEBOX_INFORMATION;
    if (type & (MB_ICONSTOP | MB_ICONERROR))
        flags = SDL_MESSAGEBOX_ERROR;
    else if (type & MB_ICONWARNING)
        flags = SDL_MESSAGEBOX_WARNING;

    const char* safeText = text ? text : "";
    const char* safeCaption = caption ? caption : "Priston Tale";
    if (SDL_ShowSimpleMessageBox(flags, safeCaption, safeText,
                                 static_cast<SDL_Window*>(window)) != 0)
    {
        std::fprintf(stderr, "%s: %s\n", safeCaption, safeText);
        return 0;
    }
    return IDOK;
}
