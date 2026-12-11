#define NOMINMAX
#include "WindowPlacement.h"
#include "CacheIdentity.h"
#include <shellscalingapi.h>
#include <algorithm>
#include <cwchar>

#pragma comment(lib, "Shcore.lib")

namespace {
// Adapted from Geonamica's WindowStateMDIFrameWndEx and WindowPlacementGeometry.
// TreePie's top-level window uses workspace coordinates in rcNormalPosition.
RECT Workspace(const MONITORINFO& monitor)
{
    RECT work = monitor.rcWork;
    OffsetRect(&work, monitor.rcMonitor.left - work.left, monitor.rcMonitor.top - work.top);
    return work;
}

struct MonitorSearch {
    RECT saved;
    LONGLONG largest = 0;
    HMONITOR handle = nullptr;
};

BOOL CALLBACK ConsiderMonitor(HMONITOR handle, HDC, LPRECT, LPARAM data)
{
    auto& search = *reinterpret_cast<MonitorSearch*>(data);
    MONITORINFO info{sizeof(info)};
    if (GetMonitorInfoW(handle, &info)) {
        RECT overlap{};
        const RECT work = Workspace(info);
        if (IntersectRect(&overlap, &work, &search.saved)) {
            const auto area = static_cast<LONGLONG>(overlap.right - overlap.left) * (overlap.bottom - overlap.top);
            if (area > search.largest) {
                search.largest = area;
                search.handle = handle;
            }
        }
    }
    return TRUE;
}

bool IsMinimized(UINT cmd)
{
    return cmd == SW_SHOWMINIMIZED || cmd == SW_MINIMIZE || cmd == SW_SHOWMINNOACTIVE;
}

bool Restore(HWND window, int& command)
{
    const auto dir = TreePieDataDirectory();
    if (dir.empty()) return false;
    wchar_t text[192]{};
    GetPrivateProfileStringW(L"Window", L"Placement", L"", text, ARRAYSIZE(text), (dir + L"\\window.ini").c_str());
    WINDOWPLACEMENT wp{sizeof(wp)};
    RECT& r = wp.rcNormalPosition;
    unsigned state, savedDpi;
    wchar_t extra;
    if (swscanf_s(text, L"%ld %ld %ld %ld %u %u %lc", &r.left, &r.top, &r.right, &r.bottom,
                  &state, &savedDpi, &extra, 1u) != 6 || r.right <= r.left || r.bottom <= r.top ||
        (state != SW_SHOWNORMAL && state != SW_SHOWMAXIMIZED)) return false;

    MonitorSearch search{r};
    EnumDisplayMonitors(nullptr, nullptr, ConsiderMonitor, reinterpret_cast<LPARAM>(&search));
    const bool centre = !search.handle;
    if (centre) search.handle = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitor{sizeof(monitor)};
    if (!GetMonitorInfoW(search.handle, &monitor)) return false;
    const RECT work = Workspace(monitor);
    const LONGLONG w = static_cast<LONGLONG>(work.right) - work.left;
    const LONGLONG h = static_cast<LONGLONG>(work.bottom) - work.top;
    if (w <= 0 || h <= 0) return false;
    UINT dpi, yDpi;
    if (FAILED(GetDpiForMonitor(search.handle, MDT_EFFECTIVE_DPI, &dpi, &yDpi))) dpi = GetDpiForWindow(window);
    auto fit = [&](LONGLONG length, LONGLONG available) {
        if (savedDpi >= 96 && savedDpi <= 480 && dpi) length = (length * dpi + savedDpi / 2) / savedDpi;
        return static_cast<LONG>(std::clamp(length, 1LL, available));
    };
    const LONG width = fit(static_cast<LONGLONG>(r.right) - r.left, w);
    const LONG height = fit(static_cast<LONGLONG>(r.bottom) - r.top, h);
    r.left = centre ? static_cast<LONG>(work.left + (w - width) / 2) : std::clamp(r.left, work.left, work.right - width);
    r.top = centre ? static_cast<LONG>(work.top + (h - height) / 2) : std::clamp(r.top, work.top, work.bottom - height);
    r.right = r.left + width;
    r.bottom = r.top + height;
    wp.showCmd = SW_HIDE;
    if (!SetWindowPlacement(window, &wp)) return false;
    if (command == SW_SHOWNORMAL || command == SW_SHOWDEFAULT || command == SW_SHOW) command = state;
    return true;
}
} // namespace

void SaveTreePiePlacement(HWND window)
{
    WINDOWPLACEMENT wp{sizeof(wp)};
    if (!GetWindowPlacement(window, &wp) || wp.showCmd == SW_HIDE) return;
    const auto dir = TreePieDataDirectory();
    if (dir.empty()) return;
    const auto state = wp.showCmd == SW_SHOWMAXIMIZED ||
        (IsMinimized(wp.showCmd) && (wp.flags & WPF_RESTORETOMAXIMIZED)) ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    const RECT& r = wp.rcNormalPosition;
    wchar_t text[192];
    swprintf_s(text, L"%ld %ld %ld %ld %u %u", r.left, r.top, r.right, r.bottom,
               static_cast<UINT>(state), GetDpiForWindow(window));
    WritePrivateProfileStringW(L"Window", L"Placement", text, (dir + L"\\window.ini").c_str());
}

void ShowTreePieWindow(HWND window, int startupCommand)
{
    Restore(window, startupCommand);
    ShowWindow(window, startupCommand);
}
