#include "render/resources/CaptureImage.h"

#include "platform/Platform.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
constexpr int CaptureBmp = 100;
constexpr int CaptureJpg = 200;

std::size_t BgrStride(int width)
{
    return (static_cast<std::size_t>(width) * 3u + 3u) & ~std::size_t(3u);
}
}

void Capture(HWND handle, int fileFormatFlag)
{
    if (!handle || (fileFormatFlag != CaptureBmp && fileFormatFlag != CaptureJpg))
        return;

    RECT client = {};
    if (!GetClientRect(handle, &client))
        return;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0)
        return;

    HDC windowDc = GetDC(handle);
    HDC memoryDc = windowDc ? CreateCompatibleDC(windowDc) : nullptr;
    HBITMAP bitmap = windowDc ? CreateCompatibleBitmap(windowDc, width, height) : nullptr;
    if (!windowDc || !memoryDc || !bitmap)
    {
        if (bitmap) DeleteObject(bitmap);
        if (memoryDc) DeleteDC(memoryDc);
        if (windowDc) ReleaseDC(handle, windowDc);
        return;
    }

    HGDIOBJ oldBitmap = SelectObject(memoryDc, bitmap);
    const BOOL copied = BitBlt(memoryDc, 0, 0, width, height, windowDc, 0, 0, SRCCOPY);

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    const std::size_t stride = BgrStride(width);
    std::vector<std::uint8_t> bgr(stride * static_cast<std::size_t>(height), 0u);
    const int scanLines = copied ? GetDIBits(memoryDc, bitmap, 0, static_cast<UINT>(height),
                                             bgr.data(), &info, DIB_RGB_COLORS) : 0;

    SelectObject(memoryDc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memoryDc);
    ReleaseDC(handle, windowDc);
    if (scanLines != height)
        return;

    const bool jpeg = fileFormatFlag == CaptureJpg;
    const std::string timestamp = Priston::Render::Capture::Timestamp(true);
    if (jpeg)
        Priston::Render::Capture::DrawTimestamp(bgr, width, height, timestamp);
    if (!Priston::Platform::EnsureDirectory("Capture"))
        return;
    Priston::Render::Capture::Save("Capture/" + timestamp + (jpeg ? ".jpg" : ".Bmp"),
                                   width, height, bgr, jpeg);
}
