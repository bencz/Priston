#include "client/drawsub.h"
#include "render/scene/RenderMath.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
bool Near(float a, float b) { return std::abs(a - b) < 0.0001f; }

void Layouts()
{
    struct Layout { int w, h, logicalW, logicalH; float scale; };
    const Layout layouts[] = {
        {800, 600, 800, 600, 1}, {1600, 1200, 800, 600, 2},
        {1920, 1080, 1067, 600, 1.8f}, {2560, 1080, 1422, 600, 1.8f},
        {600, 800, 800, 1067, 0.75f}, {640, 480, 800, 600, 0.8f},
        {3840, 2160, 1067, 600, 3.6f}, {800, 600, 800, 600, 1}
    };
    Priston::Client::UiFrame frame;
    for (const auto& layout : layouts)
    {
        frame.width = layout.w;
        frame.height = layout.h;
        dsBeginUiFrame(frame);
        Require(dsUiWidth() == layout.logicalW && dsUiHeight() == layout.logicalH, "resize retained stale logical dimensions");
        dsDrawOffsetArray = dsARRAY_BOTTOM;
        Require(dsDrawColorBox(0xFFFFFFFF, 40, 560, 40, 40), "anchored HUD button rejected");
        const auto rect = frame.drawList.commands.back().dst;
        Require(std::abs(rect.x - 40 * layout.scale) < 0.001f &&
                std::abs(rect.y + rect.h - layout.h) <= layout.scale, "HUD button lost its edge anchors");
        Require(std::abs(rect.w / rect.h - 1) < 0.02f, "HUD aspect ratio distorted");
        POINT cursor{static_cast<decltype(POINT::x)>(rect.x + rect.w / 2),
                     static_cast<decltype(POINT::y)>(rect.y + rect.h / 2)};
        const POINT saved = cursor;
        Require(dsMenuCursorPos(&cursor, 2), "HUD cursor conversion rejected");
        Require(cursor.x >= 40 && cursor.x < 80 && cursor.y >= 560 && cursor.y < 600,
                "bottom button hit region detached from rendering");
        Require(dsMenuCursorPos(&cursor, 0) && cursor.x == saved.x && cursor.y == saved.y,
                "UI input conversion changed world picking coordinates");

        dsDrawOffsetArray = dsARRAY_RIGHT | dsARRAY_BOTTOM;
        Require(dsDrawColorBox(0xFFFFFFFF, 640, 100, 40, 40), "right panel button rejected");
        const auto panel = frame.drawList.commands.back().dst;
        cursor = {static_cast<decltype(POINT::x)>(panel.x + panel.w / 2),
                  static_cast<decltype(POINT::y)>(panel.y + panel.h / 2)};
        dsEndUiFrame();
        Require(dsMenuCursorPos(&cursor, 1) && cursor.x >= 640 && cursor.x < 680 &&
                cursor.y >= 100 && cursor.y < 140, "right panel hit test requires an active draw frame or uses physical offsets");
        Require(dsMenuCursorPos(&cursor, 0), "panel cursor restore rejected");
    }

    frame.width = 1920; frame.height = 1080;
    frame.draggingItem = true;
    dsBeginUiFrame(frame);
    POINT menu{1669, 180};
    Require(dsMenuCursorPos(&menu, 1) && menu.x == 0, "dragged item no longer excludes the original right menu");
    Require(dsMenuCursorPos(&menu, 0) && menu.x == 1669 && menu.y == 180, "dragged item changed restored cursor");
    frame.draggingItem = false;
    frame.warpGateVisible = true;
    Require(dsMenuCursorPos(&menu, 1) && menu.x > 800, "warp gate input was remapped into the right menu");
    Require(dsMenuCursorPos(&menu, 0), "warp gate cursor restore failed");
    dsEndUiFrame();

    // Window input is in points while a Retina-style drawable has twice as
    // many pixels. Convert once, and retain subpixel accuracy until hit testing.
    Require(dsSetUiViewport(3840, 2160, 1920, 1080), "HiDPI viewport rejected");
    POINT point{180, 180};
    Require(dsWindowToUi(&point) && point.x == 100 && point.y == 100, "HiDPI input scaled twice");
    point = {-1, -1};
    Require(dsWindowToUi(&point) && point.x == -1 && point.y == -1, "outside pixel rounded into a control");
    Require(!dsSetUiViewport(0, 0) && dsUiHeight() == 600, "minimize destroyed the last valid input transform");
    Require(!dsSetUiViewport(std::numeric_limits<int>::max(), 1), "unrepresentable logical dimensions accepted");
    frame.width = frame.height = 0;
    dsBeginUiFrame(frame);
    Require(!dsDrawColorBox(0, 0, 0, 1, 1) && frame.drawList.commands.empty(), "minimized frame emitted draw commands");
    dsEndUiFrame();
}

void Projection()
{
    // Original positions remain Q8. A fixed vertical FOV exposes more world at
    // wider aspects without stretching the world or changing its stored units.
    const POINT3D camera{40000 * fONE, 10 * fONE, -40000 * fONE};
    const POINT3D target{camera.x, camera.y, camera.z + 100 * fONE};
    const int widths[] = {800, 1066, 1422};
    for (const int width : widths)
    {
        float m[16];
        Priston::Render::BuildWorldViewProjection(m, camera, target, width, 600,
            2.0f * std::atan(300.0f / 800.0f), 1, 1000);
        auto project = [&](const POINT3D& p, int component) {
            const float x = p.x / float(fONE), y = p.y / float(fONE), z = p.z / float(fONE);
            const float w = x*m[3] + y*m[7] + z*m[11] + m[15];
            return (x*m[component] + y*m[4+component] + z*m[8+component] + m[12+component]) / w;
        };
        POINT3D right = target, up = target;
        right.x += 10 * fONE;
        up.y += 10 * fONE;
        Require(std::abs(project(target, 0)) < 0.001f && std::abs(project(target, 1)) < 0.001f,
                "large fixed-point world position moved the projection center");
        const float dx = (project(right, 0) - project(target, 0)) * width / 2;
        const float dy = (project(up, 1) - project(target, 1)) * 300;
        Require(std::abs(dx - 80) < 0.05f && std::abs(dy - 80) < 0.05f,
                "widescreen projection stretched world coordinates");
        Require(project(target, 2) > 0 && project(target, 2) < 1, "shared OpenGL/D3D projection depth contract changed");
    }
}

void Font(const char* atlas, const char* table)
{
    Priston::Render::UiBitmapFont font;
    Require(font.Load(atlas, table), "original font assets failed to load");
    Priston::Client::UiFrame frame;
    frame.width = 1600;
    frame.height = 1200;
    frame.font = &font;
    frame.fontTexture = 7;
    dsBeginUiFrame(frame);
    dsSetTextColor(0x000000FF); // RGB(255, 0, 0), as used by the original callers.
    Require(dsTextLineOut(10, 20, "A", 1) && !frame.drawList.commands.empty(), "original glyph failed to draw");
    const auto glyph = frame.drawList.commands.front();
    Require(Near(glyph.dst.x, 20) && Near(glyph.dst.y, 40) &&
            Near(glyph.dst.w, font.MeasureWidth("A", 1)) && Near(glyph.dst.h, font.LineHeight(1)),
            "font size or position received a different scale from the HUD");
    Require(glyph.color == 0xFF0000FFu, "text tint swapped red and blue");
    const std::string label(2048, 'A');
    Require(dsTextLineOut(-5, 40, label.c_str(), static_cast<int>(label.size())), "long label failed to draw");
    for (const auto& draw : frame.drawList.commands)
        Require(draw.dst.x >= 0 && draw.dst.x + draw.dst.w <= 1600 && draw.dst.y + draw.dst.h <= 1200,
                "scaled long label escaped viewport clipping");
    dsEndUiFrame();
}
}
int main(int argc, char** argv)
{
    try
    {
        Priston::Client::UiFrame frame;
        frame.width = 800;
        frame.height = 600;
        frame.loadTexture = [](const char*) { return 7; };
        dsBeginUiFrame(frame);
        Require(dsDrawColorBox(0x80402010u, 1, 2, 3, 4), "color box rejected");
        Require(frame.drawList.commands.back().color == 0x80102040u, "original ARGB tint lost its channel order");
        const int texture = dsLoadImage("image.bmp");
        Require(texture == 8, "texture zero/unloaded sentinel changed");
        Require(dsDrawImage(texture, -16, 0, 32, 32, 999), "partially visible image rejected");
        const auto clipped = frame.drawList.commands.back();
        Require(clipped.textureId == 7 && Near(clipped.dst.x, 0) && Near(clipped.dst.w, 16) &&
                Near(clipped.u0, 0.5f) && Near(clipped.u1, 1) && clipped.color == 0xFFFFFFFFu,
                "viewport clipping stretched texture or failed alpha clamp");
        dsDrawOffsetArray = dsARRAY_RIGHT;
        dsDrawOffset_X = 5;
        dsDrawOffset_Y = 9;
        Require(dsDrawColorBox(0xFFFFFFFFu, 0, 0, 1, 1), "offset draw failed");
        Require(Near(frame.drawList.commands.back().dst.x, 5) && Near(frame.drawList.commands.back().dst.y, 0),
                "right alignment also changed vertical alignment");
        dsDrawOffsetArray = dsARRAY_BOTTOM;
        Require(dsDrawColorBox(0xFFFFFFFFu, 0, 0, 1, 1), "bottom draw failed");
        Require(Near(frame.drawList.commands.back().dst.x, 0) && Near(frame.drawList.commands.back().dst.y, 9),
                "bottom alignment also changed horizontal alignment");
        const auto count = frame.drawList.commands.size();
        Require(!dsDrawColorBoxFloat(0, std::numeric_limits<float>::quiet_NaN(), 0, 1, 1), "NaN draw accepted");
        Require(!dsDrawColorBoxFloat(0, 1000, 0, 1, 1), "invisible draw accepted");
        Require(!dsDrawImage(0, 0, 0, 1, 1), "unloaded texture accepted");
        Require(frame.drawList.commands.size() == count, "rejected draw altered command list");
        Priston::Render::UiBitmapFont unloaded;
        frame.font = &unloaded;
        frame.fontTexture = 3;
        Require(!dsTextLineOut(0, 0, "text", 4), "unloaded font used uninitialized glyphs");
        dsEndUiFrame();
        Require(!dsDrawColorBox(0, 0, 0, 1, 1), "draw outside a frame accepted");
        Layouts();
        Projection();
        if (argc == 3) Font(argv[1], argv[2]);
        std::cout << "Original UI drawing, proportional layout, input, projection and font checks passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    return 0;
}
