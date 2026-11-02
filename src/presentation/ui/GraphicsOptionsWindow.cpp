#include "presentation/ui/GraphicsOptionsWindow.h"

#include "app/sinLinkHeader.h"
#include "platform/settings/smreg.h"
#include "render/settings/GraphicsSettings.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace Priston::Render;

enum Row
{
    PresetRow,
    VSyncRow,
    FrameRateLimitRow,
    AntiAliasingRow,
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
    "Quality preset", "VSync", "Frame rate limit", "Anti-aliasing", "Render resolution", "Ambient occlusion",
    "Contact shadows", "Screen reflections", "Indirect light", "Reflection probes", "Volumetric light", "Sun shadows",
    "Depth of field", "Motion blur", "Lamp shadows", "Ray-traced shadows", "Lamp lighting", "Tone mapper",
    "Night vision", "Lens effects", "Colour grading", "Physical sky", "Clouds"};

constexpr QualityPreset kPresets[] = {QualityPreset::Low, QualityPreset::Medium, QualityPreset::High,
    QualityPreset::Ultra};
constexpr unsigned int kFrameRateLimits[] = {0, 30, 60, 75, 120, 144, 165, 240};
constexpr unsigned int kRenderScales[] = {50, 67, 77, 87, 100};

// The anti-aliasing modes in the order the row cycles, MSAA once per sample count.
struct AntiAliasingChoice
{
    AntiAliasing mode;
    unsigned int samples;
    const char* name;
};
constexpr AntiAliasingChoice kAntiAliasingChoices[] = {{AntiAliasing::Off, 0, "Off"}, {AntiAliasing::Fxaa, 0, "FXAA"},
    {AntiAliasing::Smaa, 0, "SMAA"}, {AntiAliasing::Msaa, 2, "MSAA 2x"}, {AntiAliasing::Msaa, 4, "MSAA 4x"},
    {AntiAliasing::Msaa, 8, "MSAA 8x"}, {AntiAliasing::Taa, 0, "TAA"}};
constexpr int kAntiAliasingChoiceCount = static_cast<int>(sizeof(kAntiAliasingChoices) / sizeof(kAntiAliasingChoices[0]));

// The window is the game's help box (cSINHELP): a frame of 32-pixel tiles,
// kBoxColumns by kBoxRows, its title plate, the separator line and the OK
// button plate.
constexpr int kBoxColumns = 9;
constexpr int kBoxRows = 16;
constexpr int kBoxWidth = kBoxColumns * 32 + 64;
constexpr int kBoxHeight = kBoxRows * 32 + 32;
constexpr int kRowTop = 64;
constexpr int kRowHeight = 17;
constexpr int kTitleWidth = 152, kTitleHeight = 28;
constexpr int kPlateWidth = 48, kPlateHeight = 23;
constexpr int kOkWidth = 32, kOkHeight = 16;
// The System menu is drawn bottom-anchored at (698, 504) of the 800x600 layout;
// the entry sits directly above it.
constexpr int kEntryX = 698;
constexpr int kEntryY = 480;
constexpr int kEntryWidth = 96;
constexpr int kEntryHeight = 20;

bool windowOpen = false;
int hoveredRow = -1;
bool okHovered = false;
bool entryHovered = false;

struct Area
{
    int x, y, width, height;
    bool Contains(const POINT& point) const
    {
        return point.x >= x && point.x < x + width && point.y >= y && point.y < y + height;
    }
};

Area Box()
{
    return {(WinSizeX - kBoxWidth) / 2, (WinSizeY - kBoxHeight) / 2, kBoxWidth, kBoxHeight};
}

Area RowArea(int row)
{
    const Area box = Box();
    return {box.x + 24, box.y + kRowTop + row * kRowHeight, box.width - 48, kRowHeight - 1};
}

Area TitleArea()
{
    const Area box = Box();
    return {box.x + box.width / 2 - kTitleWidth / 2, box.y + 14, kTitleWidth, kTitleHeight};
}

Area PlateArea()
{
    const Area box = Box();
    return {box.x + box.width / 2 - kPlateWidth / 2, box.y + kBoxRows * 32 - 2, kPlateWidth, kPlateHeight};
}

Area OkArea()
{
    const Area plate = PlateArea();
    return {plate.x + 9, plate.y + 4, kOkWidth, kOkHeight};
}

// dsDrawOffset_Y is only set while sinDraw runs, so the bottom anchor is derived
// from the window size for both drawing and hit tests.
Area EntryArea()
{
    return {kEntryX, kEntryY + WinSizeY - 600, kEntryWidth, kEntryHeight};
}

int AntiAliasingChoiceIndex(const GraphicsSettings& settings)
{
    for(int index = 0; index < kAntiAliasingChoiceCount; ++index)
        if(kAntiAliasingChoices[index].mode == settings.antiAliasing &&
            (settings.antiAliasing != AntiAliasing::Msaa || kAntiAliasingChoices[index].samples == settings.msaaSamples))
            return index;
    return 0;
}

bool* BooleanField(GraphicsSettings& settings, int row)
{
    switch(row)
    {
    case VSyncRow: return &settings.vsync;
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
    case AntiAliasingRow: return kAntiAliasingChoices[AntiAliasingChoiceIndex(settings)].name;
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
    case CloudsRow:
    {
        constexpr const char* names[] = {"Off", "Low", "Medium", "High"};
        return names[static_cast<int>(settings.clouds)];
    }
    default:
    {
        GraphicsSettings copy = settings;
        const bool* field = BooleanField(copy, row);
        return field && *field ? "On" : "Off";
    }
    }
}

// The frame-rate limit only paces unsynchronized presentation; the render
// resolution needs the temporal resolve that reconstructs it.
bool Inactive(const GraphicsSettings& settings, int row)
{
    return (row == FrameRateLimitRow && settings.vsync) ||
        (row == RenderScaleRow && !settings.TemporalAntialiasing()) ||
        (row == PointShadowsRow && !settings.pixelPointLighting) ||
        (row == RayTracingRow && !RayTracingSupported());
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
    else if(row == AntiAliasingRow)
    {
        const auto& choice = kAntiAliasingChoices[(AntiAliasingChoiceIndex(settings) + step + kAntiAliasingChoiceCount) %
            kAntiAliasingChoiceCount];
        settings.antiAliasing = choice.mode;
        if(choice.samples)
            settings.msaaSamples = choice.samples;
    }
    else if(row == RenderScaleRow)
        settings.renderScale = Step(kRenderScales, settings.renderScale, step);
    else if(row == VolumetricLightRow)
    {
        constexpr VolumetricQuality order[] = {VolumetricQuality::Off, VolumetricQuality::Low, VolumetricQuality::High};
        const int index = static_cast<int>(settings.volumetric);
        settings.volumetric = order[(index + step + 3) % 3];
    }
    else if(row == CloudsRow)
    {
        constexpr int count = static_cast<int>(CloudQuality::High) + 1;
        settings.clouds = static_cast<CloudQuality>((static_cast<int>(settings.clouds) + step + count) % count);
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

void DrawTile(int material, int x, int y, int width, int height)
{
    sinDrawTexImage(material, static_cast<float>(x), static_cast<float>(y), static_cast<float>(width),
        static_cast<float>(height));
}

// The help box frame of cSINHELP: corners and edges of HelpBoxCorner,
// HelpBoxLine and box3-box9, the box5 interior and the Box_Line separator.
void DrawHelpBox(const Area& box)
{
    const int right = box.x + (kBoxColumns - 1) * 32 + 32;
    const int bottom = box.y + (kBoxRows - 1) * 32;
    DrawTile(MatHelpBoxImage[0], box.x, box.y, 64, 32);
    DrawTile(MatHelpBoxImage[2], right, box.y, 64, 32);
    DrawTile(MatHelpBoxImage[6], box.x, bottom, 64, 64);
    DrawTile(MatHelpBoxImage[8], right, bottom, 64, 64);
    for(int column = 1; column < kBoxColumns - 1; ++column)
    {
        DrawTile(MatHelpBoxImage[1], box.x + column * 32 + 32, box.y, 32, 32);
        DrawTile(MatHelpBoxImage[7], box.x + column * 32 + 32, bottom, 32, 64);
    }
    for(int row = 1; row < kBoxRows - 1; ++row)
    {
        DrawTile(MatHelpBoxImage[3], box.x, box.y + row * 32, 64, 32);
        DrawTile(MatHelpBoxImage[5], right, box.y + row * 32, 64, 32);
    }
    for(int column = 0; column < kBoxColumns - 2; ++column)
        for(int row = 0; row < kBoxRows - 2; ++row)
            DrawTile(MatHelpBoxImage[4], box.x + 64 + column * 32, box.y + 32 + row * 32, 32, 32);
    DrawTile(MatHelpBoxImage[9], box.x + 8, box.y + 48, kBoxColumns * 32 + 50, 10);
}

int TextWidth(HDC hdc, const std::string& text)
{
    SIZE extent = {};
    return GetTextExtentPoint32(hdc, text.c_str(), static_cast<int>(text.size()), &extent) ?
        extent.cx : static_cast<int>(text.size()) * 7;
}

void DrawLabel(HDC hdc, int x, int y, const std::string& text, COLORREF color)
{
    SetTextColor(hdc, color);
    TextOut(hdc, x, y, text.c_str(), static_cast<int>(text.size()));
}

bool ShiftHeld()
{
    return (GetKeyState(VK_SHIFT) & 0x8000) != 0;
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
    okHovered = entryHovered = false;
}

void Close()
{
    windowOpen = false;
    hoveredRow = -1;
    okHovered = false;
}

void Main()
{
    hoveredRow = -1;
    okHovered = entryHovered = false;
    if(windowOpen)
    {
        for(int row = 0; row < RowCount; ++row)
            if(RowArea(row).Contains(pRealCursorPos))
                hoveredRow = row;
        okHovered = OkArea().Contains(pRealCursorPos);
    }
    else if(ExitButtonClick)
        entryHovered = EntryArea().Contains(pRealCursorPos);
}

void Draw()
{
    if(windowOpen)
    {
        DrawHelpBox(Box());
        const Area title = TitleArea();
        DrawSprite(title.x, title.y, cSinHelp.lpHelpTitle, 0, 0, kTitleWidth, kTitleHeight, 777);
        if(hoveredRow >= 0)
            DrawBox(RGBA_MAKE(255, 200, 0, 64), RowArea(hoveredRow));
        const Area plate = PlateArea(), ok = OkArea();
        DrawSprite(plate.x, plate.y, cSinHelp.lpHelpOk, 0, 0, kPlateWidth, kPlateHeight, 777);
        DrawSprite(ok.x, ok.y, cMessageBox.lpButtonOk[okHovered ? 1 : 0], 0, 0, kOkWidth, kOkHeight, 777);
    }
    else if(ExitButtonClick)
        DrawBox(entryHovered ? RGBA_MAKE(120, 90, 30, 230) : RGBA_MAKE(20, 16, 10, 215), EntryArea());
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
        const GraphicsSettings& settings = CurrentGraphicsSettings();
        const Area title = TitleArea();
        const std::string caption = "Graphics";
        DrawLabel(hdc, title.x + (title.width - TextWidth(hdc, caption)) / 2, title.y + 7, caption,
            RGB(255, 255, 180));
        for(int row = 0; row < RowCount; ++row)
        {
            const Area area = RowArea(row);
            const bool inactive = Inactive(settings, row);
            DrawLabel(hdc, area.x + 6, area.y + 1, kLabels[row], inactive ? RGB(140, 140, 140) : RGB(255, 255, 255));
            const std::string value = Value(settings, row);
            DrawLabel(hdc, area.x + area.width - 6 - TextWidth(hdc, value), area.y + 1, value,
                inactive ? RGB(140, 140, 140) : row == hoveredRow ? RGB(255, 255, 180) : RGB(255, 220, 0));
        }
        const Area hint = RowArea(RowCount);
        DrawLabel(hdc, hint.x + 6, hint.y + 6, "Click: next   Shift+click: previous", RGB(200, 200, 200));
    }
    else
    {
        const Area entry = EntryArea();
        const std::string text = "Graphics";
        DrawLabel(hdc, entry.x + (entry.width - TextWidth(hdc, text)) / 2, entry.y + 3, text,
            entryHovered ? RGB(255, 255, 180) : RGB(255, 220, 0));
    }
    renderDevice.ReleaseUiTextDC(hdc);
}

bool LButtonDown()
{
    if(windowOpen)
    {
        if(OkArea().Contains(pRealCursorPos))
            Close();
        else
            for(int row = 0; row < RowCount; ++row)
                if(RowArea(row).Contains(pRealCursorPos))
                    Change(row, ShiftHeld() ? -1 : 1);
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
