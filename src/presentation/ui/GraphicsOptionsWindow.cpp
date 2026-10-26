#include "presentation/ui/GraphicsOptionsWindow.h"

#include "app/sinLinkHeader.h"
#include "platform/settings/smreg.h"
#include "presentation/PresentationSettings.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace Priston::Presentation;

enum Row
{
    PresetRow,
    VSyncRow,
    FrameRateLimitRow,
    MultisampleRow,
    TemporalAntialiasingRow,
    RenderScaleRow,
    AmbientOcclusionRow,
    ContactShadowsRow,
    ScreenReflectionsRow,
    IndirectLightRow,
    LocalProbesRow,
    VolumetricLightRow,
    ShadowQualityRow,
    DepthOfFieldRow,
    CameraMotionBlurRow,
    PointShadowsRow,
    RayTracingRow,
    PointLightingRow,
    ToneMapperRow,
    MesopicVisionRow,
    LensEffectsRow,
    ColorGradingRow,
    PhysicalSkyRow,
    CloudsRow,
    RowCount
};

constexpr const char* kLabels[RowCount] = {
    "Quality preset", "VSync", "Frame rate limit", "MSAA", "Temporal anti-aliasing", "Render resolution",
    "Ambient occlusion",
    "Contact shadows", "Screen reflections", "Indirect light", "Reflection probes", "Volumetric light", "Sun shadows",
    "Depth of field",
    "Motion blur", "Lamp shadows", "Ray-traced shadows", "Lamp lighting", "Tone mapper", "Night vision",
    "Lens effects", "Colour grading", "Physical sky", "Clouds"};

constexpr QualityPreset kPresets[] = {QualityPreset::Low, QualityPreset::Medium, QualityPreset::High,
    QualityPreset::Ultra};
constexpr unsigned int kFrameRateLimits[] = {0, 30, 60, 75, 120, 144, 165, 240};
constexpr unsigned int kSampleLimits[] = {1, 2, 4, 8};
constexpr unsigned int kRenderScales[] = {50, 67, 77, 87, 100};

constexpr int kWidth = 360;
constexpr int kTitleHeight = 30;
constexpr int kRowHeight = 18;
constexpr int kFooterHeight = 36;
// The System menu is drawn bottom-anchored at (698, 504) of the 800x600 layout;
// the entry sits directly above it.
constexpr int kEntryX = 698;
constexpr int kEntryY = 480;
constexpr int kEntryWidth = 96;
constexpr int kEntryHeight = 20;

bool windowOpen = false;
int hoveredRow = -1;
bool closeHovered = false;
bool entryHovered = false;

struct Area
{
    int x, y, width, height;
    bool Contains(const POINT& point) const
    {
        return point.x >= x && point.x < x + width && point.y >= y && point.y < y + height;
    }
};

Area Panel()
{
    const int height = kTitleHeight + RowCount * kRowHeight + kFooterHeight;
    return {(WinSizeX - kWidth) / 2, (WinSizeY - height) / 2, kWidth, height};
}

Area RowArea(int row)
{
    const Area panel = Panel();
    return {panel.x + 8, panel.y + kTitleHeight + row * kRowHeight, panel.width - 16, kRowHeight};
}

Area CloseArea()
{
    const Area panel = Panel();
    return {panel.x + (panel.width - 100) / 2, panel.y + panel.height - kFooterHeight + 7, 100, 22};
}

// dsDrawOffset_Y is only set while sinDraw runs, so the bottom anchor is derived
// from the window size for both drawing and hit tests.
Area EntryArea()
{
    return {kEntryX, kEntryY + WinSizeY - 600, kEntryWidth, kEntryHeight};
}

bool* BooleanField(GraphicsSettings& settings, int row)
{
    switch(row)
    {
    case VSyncRow: return &settings.vsync;
    case TemporalAntialiasingRow: return &settings.temporalAntialiasing;
    case AmbientOcclusionRow: return &settings.ambientOcclusion;
    case ContactShadowsRow: return &settings.contactShadows;
    case ScreenReflectionsRow: return &settings.screenReflections;
    case IndirectLightRow: return &settings.indirectLight;
    case LocalProbesRow: return &settings.localProbes;
    case DepthOfFieldRow: return &settings.depthOfField;
    case CameraMotionBlurRow: return &settings.cameraMotionBlur;
    case PointShadowsRow: return &settings.pointShadows;
    case RayTracingRow: return &settings.rayTracing;
    case PointLightingRow: return &settings.pixelPointLighting;
    case MesopicVisionRow: return &settings.mesopicVision;
    case LensEffectsRow: return &settings.lensEffects;
    case ColorGradingRow: return &settings.colorGrading;
    case PhysicalSkyRow: return &settings.physicalSky;
    case CloudsRow: return &settings.clouds;
    default: return nullptr;
    }
}

std::string Value(const GraphicsSettings& settings, int row)
{
    switch(row)
    {
    case PresetRow: return QualityPresetName(settings.preset);
    case FrameRateLimitRow:
        return settings.frameRateLimit ? std::to_string(settings.frameRateLimit) + " FPS" : "Unlimited";
    case MultisampleRow:
        return settings.multisampleLimit > 1 ? std::to_string(settings.multisampleLimit) + "x" : "Off";
    case RenderScaleRow: return std::to_string(settings.renderScale) + "%";
    case RayTracingRow:
        return !RayTracingSupported() ? "Unsupported" : settings.rayTracing ? "On" : "Off";
    case PointLightingRow: return settings.pixelPointLighting ? "Per pixel" : "Per vertex";
    case ToneMapperRow: return settings.toneMapping == ToneMapping::AgX ? "AgX" : "Neutral";
    case VolumetricLightRow:
        return settings.volumetric == VolumetricQuality::Off ? "Off" :
            settings.volumetric == VolumetricQuality::Low ? "Low" : "High";
    case ShadowQualityRow:
        return settings.shadowQuality == ShadowQuality::Low ? "Low" :
            settings.shadowQuality == ShadowQuality::High ? "High" : "Ultra";
    default:
    {
        GraphicsSettings copy = settings;
        const bool* field = BooleanField(copy, row);
        return field && *field ? "On" : "Off";
    }
    }
}

// The value after (step 1) or before (step -1) the current one, wrapping; a
// current value outside the list steps to its nearest neighbour.
template<std::size_t N>
unsigned int Step(const unsigned int (&values)[N], unsigned int current, int step)
{
    std::size_t index = 0;
    while(index < N && values[index] < current)
        ++index;
    const bool exact = index < N && values[index] == current;
    if(step > 0)
        return values[exact ? (index + 1) % N : index % N];
    return values[index == 0 ? N - 1 : index - 1];
}

void Save(const GraphicsSettings& settings)
{
    SetGraphicsSettings(settings);
    std::vector<std::pair<std::string, std::string>> values;
    WriteGraphicsSettings(settings, [&values](const char* key, const char* value) {
        values.emplace_back(key, value);
    });
    SetRegStrings(values);
}

void Change(int row, int step)
{
    GraphicsSettings settings = CurrentGraphicsSettings();
    if(row == PresetRow)
    {
        constexpr int count = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
        int index = -1;
        for(int i = 0; i < count; ++i)
            if(kPresets[i] == settings.preset)
                index = i;
        index = index < 0 ? (step > 0 ? 0 : count - 1) : (index + step + count) % count;
        Save(ApplyQualityPreset(settings, kPresets[index]));
        return;
    }
    if(row == FrameRateLimitRow)
        settings.frameRateLimit = Step(kFrameRateLimits, settings.frameRateLimit, step);
    else if(row == MultisampleRow)
        settings.multisampleLimit = Step(kSampleLimits, settings.multisampleLimit, step);
    else if(row == RenderScaleRow)
        settings.renderScale = Step(kRenderScales, settings.renderScale, step);
    else if(row == VolumetricLightRow)
    {
        constexpr VolumetricQuality order[] = {VolumetricQuality::Off, VolumetricQuality::Low, VolumetricQuality::High};
        const int index = static_cast<int>(settings.volumetric);
        settings.volumetric = order[(index + step + 3) % 3];
    }
    else if(row == ShadowQualityRow)
    {
        constexpr ShadowQuality order[] = {ShadowQuality::Low, ShadowQuality::High, ShadowQuality::Ultra};
        const int index = static_cast<int>(settings.shadowQuality);
        settings.shadowQuality = order[(index + step + 3) % 3];
    }
    else if(row == ToneMapperRow)
        settings.toneMapping = settings.toneMapping == ToneMapping::AgX ? ToneMapping::PbrNeutral : ToneMapping::AgX;
    else if(bool* field = BooleanField(settings, row))
        *field = !*field;
    settings.preset = MatchingPreset(settings);
    Save(settings);
}

void DrawBox(DWORD color, const Area& area)
{
    dsDrawColorBoxFloat(color, static_cast<float>(area.x), static_cast<float>(area.y),
        static_cast<float>(area.width), static_cast<float>(area.height));
}

int TextWidth(HDC hdc, const std::string& text)
{
    SIZE extent = {};
    return GetTextExtentPoint32(hdc, text.c_str(), static_cast<int>(text.size()), &extent) ?
        extent.cx : static_cast<int>(text.size()) * 7;
}

void DrawLabel(HDC hdc, int x, int y, const std::string& text, COLORREF color)
{
    SetTextColor(hdc, RGB(0, 0, 0));
    TextOut(hdc, x + 1, y + 1, text.c_str(), static_cast<int>(text.size()));
    SetTextColor(hdc, color);
    TextOut(hdc, x, y, text.c_str(), static_cast<int>(text.size()));
}
}

namespace Priston::Ui::GraphicsOptions
{
bool IsOpen()
{
    return windowOpen;
}

void Open()
{
    windowOpen = true;
    ExitButtonClick = 0;
    hoveredRow = -1;
    closeHovered = entryHovered = false;
}

void Close()
{
    windowOpen = false;
    hoveredRow = -1;
    closeHovered = false;
}

void Main()
{
    hoveredRow = -1;
    closeHovered = entryHovered = false;
    if(windowOpen)
    {
        for(int row = 0; row < RowCount; ++row)
            if(RowArea(row).Contains(pRealCursorPos))
                hoveredRow = row;
        closeHovered = CloseArea().Contains(pRealCursorPos);
    }
    else if(ExitButtonClick)
        entryHovered = EntryArea().Contains(pRealCursorPos);
}

void Draw()
{
    if(windowOpen)
    {
        const Area panel = Panel();
        DrawBox(RGBA_MAKE(10, 14, 22, 225), panel);
        DrawBox(RGBA_MAKE(46, 66, 98, 235), {panel.x, panel.y, panel.width, kTitleHeight - 6});
        for(int row = 0; row < RowCount; ++row)
            if(row == hoveredRow)
                DrawBox(RGBA_MAKE(80, 112, 160, 130), RowArea(row));
            else if(row % 2)
                DrawBox(RGBA_MAKE(255, 255, 255, 12), RowArea(row));
        DrawBox(closeHovered ? RGBA_MAKE(90, 126, 180, 235) : RGBA_MAKE(46, 66, 98, 235), CloseArea());
    }
    else if(ExitButtonClick)
        DrawBox(entryHovered ? RGBA_MAKE(70, 100, 150, 230) : RGBA_MAKE(16, 22, 34, 215), EntryArea());
}

void DrawLabels()
{
    if(!windowOpen && !ExitButtonClick)
        return;
    HDC hdc = nullptr;
    if(FAILED(renderDevice.GetUiTextDC(&hdc)) || !hdc)
        return;
    SelectObject(hdc, sinFont);
    SetBkMode(hdc, TRANSPARENT);
    if(windowOpen)
    {
        const Area panel = Panel();
        const GraphicsSettings& settings = CurrentGraphicsSettings();
        const std::string title = "Graphics";
        DrawLabel(hdc, panel.x + (panel.width - TextWidth(hdc, title)) / 2, panel.y + 5, title, RGB(255, 236, 190));
        for(int row = 0; row < RowCount; ++row)
        {
            const Area area = RowArea(row);
            // The frame-rate limit only paces unsynchronized presentation; the
            // render resolution needs the temporal resolve that reconstructs it.
            const bool inactive = (row == FrameRateLimitRow && settings.vsync) ||
                (row == RenderScaleRow && !settings.temporalAntialiasing) ||
                (row == PointShadowsRow && !settings.pixelPointLighting) ||
                (row == RayTracingRow && !RayTracingSupported());
            const COLORREF labelColor = inactive ? RGB(130, 130, 130) : RGB(220, 220, 220);
            const COLORREF valueColor = inactive ? RGB(130, 130, 130) :
                (row == hoveredRow ? RGB(255, 255, 255) : RGB(250, 214, 120));
            DrawLabel(hdc, area.x + 6, area.y + 2, kLabels[row], labelColor);
            const std::string value = Value(settings, row);
            DrawLabel(hdc, area.x + area.width - 6 - TextWidth(hdc, value), area.y + 2, value, valueColor);
        }
        const Area close = CloseArea();
        const std::string closeText = "Close";
        DrawLabel(hdc, close.x + (close.width - TextWidth(hdc, closeText)) / 2, close.y + 4, closeText,
            RGB(255, 255, 255));
    }
    else
    {
        const Area entry = EntryArea();
        const std::string text = "Graphics";
        DrawLabel(hdc, entry.x + (entry.width - TextWidth(hdc, text)) / 2, entry.y + 3, text,
            entryHovered ? RGB(255, 255, 255) : RGB(220, 220, 220));
    }
    renderDevice.ReleaseUiTextDC(hdc);
}

bool LButtonDown()
{
    if(windowOpen)
    {
        if(CloseArea().Contains(pRealCursorPos))
            Close();
        else
            for(int row = 0; row < RowCount; ++row)
                if(RowArea(row).Contains(pRealCursorPos))
                    Change(row, 1);
        return true;
    }
    if(ExitButtonClick && EntryArea().Contains(pRealCursorPos))
    {
        Open();
        return true;
    }
    return false;
}

bool RButtonDown()
{
    if(!windowOpen)
        return false;
    for(int row = 0; row < RowCount; ++row)
        if(RowArea(row).Contains(pRealCursorPos))
            Change(row, -1);
    return true;
}

bool BlocksWorldInput()
{
    return windowOpen || (ExitButtonClick && EntryArea().Contains(pRealCursorPos));
}
}
