#include "platform/Window.h"

namespace Priston::Platform
{
unsigned int DisplayRefreshRate(NativeWindowHandle window)
{
    MONITORINFOEXA monitor{};
    monitor.cbSize = sizeof(monitor);
    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    const HMONITOR handle = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
    if(!GetMonitorInfoA(handle, &monitor) || !EnumDisplaySettingsA(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode))
        return 60;
    // Zero and one denote the adapter's default rate rather than a frequency.
    return mode.dmDisplayFrequency > 1 ? mode.dmDisplayFrequency : 60;
}
}
