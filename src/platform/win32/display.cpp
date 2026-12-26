#include <algorithm>
#include <utility>

#include <Windows.h>

#include <nori/core/win32.hpp>
#include <nori/platform/display.hpp>
#include <nori/platform/win32.hpp>

#include "window_state.hpp"

namespace
{
namespace platform = nori::platform;

nori::math::uvec2 rect_size(const RECT& rect)
{
    return nori::math::uvec2{static_cast<std::uint32_t>(rect.right - rect.left), static_cast<std::uint32_t>(rect.bottom - rect.top)};
}

std::uint32_t refresh_rate(const DEVMODEW& mode)
{
    return mode.dmDisplayFrequency > 1 ? mode.dmDisplayFrequency : 0;
}

platform::result<platform::display_info> describe_display(HMONITOR monitor)
{
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info))
    {
        return std::unexpected{platform::error_code::display_query_failed};
    }
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode);
    return platform::display_info{
        .name = nori::core::utf16_to_utf8(info.szDevice),
        .position = {info.rcMonitor.left, info.rcMonitor.top},
        .size = rect_size(info.rcMonitor),
        .work_position = {info.rcWork.left, info.rcWork.top},
        .work_size = rect_size(info.rcWork),
        .refresh_rate_hz = refresh_rate(mode),
        .primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0,
    };
}

BOOL CALLBACK collect_display(HMONITOR monitor, HDC, LPRECT, LPARAM context)
{
    auto info{describe_display(monitor)};
    if (!info)
    {
        return FALSE;
    }
    reinterpret_cast<std::vector<platform::display_info>*>(context)->push_back(std::move(*info));
    return TRUE;
}
} // namespace

namespace nori::platform
{
result<std::vector<display_info>> displays()
{
    std::vector<display_info> list;
    if (!EnumDisplayMonitors(nullptr, nullptr, collect_display, reinterpret_cast<LPARAM>(&list)))
    {
        return std::unexpected{error_code::display_query_failed};
    }
    return list;
}

result<display_info> primary_display()
{
    return describe_display(MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY));
}

result<display_info> window_display(window_handle window)
{
    return describe_display(MonitorFromWindow(native_window_handle(window), MONITOR_DEFAULTTONEAREST));
}

result<std::vector<display_resolution>> display_resolutions(std::string_view name)
{
    const std::wstring device{core::utf8_to_utf16(name)};
    std::vector<display_resolution> modes;
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD i{}; EnumDisplaySettingsW(device.c_str(), i, &mode); ++i)
    {
        const display_resolution resolution{{mode.dmPelsWidth, mode.dmPelsHeight}, refresh_rate(mode)};
        if (!std::ranges::contains(modes, resolution))
        {
            modes.push_back(resolution);
        }
    }
    if (modes.empty())
    {
        return std::unexpected{error_code::display_query_failed};
    }
    return modes;
}

display_settings current_display_settings(window_handle window)
{
    return display_settings{lookup_window(window).mode, window_size(window)};
}

result<void> set_display_settings(window_handle window, display_settings settings)
{
    window_state& state{lookup_window(window)};
    const HWND hwnd{state.hwnd};
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &info))
    {
        return std::unexpected{error_code::window_update_failed};
    }

    RECT rect{info.rcMonitor};
    DWORD style{WS_POPUP};
    if (settings.mode == display_mode::windowed)
    {
        style = state.windowed_style;
        settings.size = limit_size(settings.size, state.limits);
        if (!client_to_outer(settings.size, style, GetDpiForWindow(hwnd), rect))
        {
            return std::unexpected{error_code::window_update_failed};
        }
        const RECT& work{info.rcWork};
        const LONG x{work.left + std::max(LONG{0}, (work.right - work.left - (rect.right - rect.left)) / 2)};
        const LONG y{work.top + std::max(LONG{0}, (work.bottom - work.top - (rect.bottom - rect.top)) / 2)};
        OffsetRect(&rect, x - rect.left, y - rect.top);
    }

    const DWORD previous{static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE))};
    style |= previous & (WS_VISIBLE | WS_MINIMIZE | WS_MAXIMIZE);
    SetLastError(ERROR_SUCCESS);
    if (SetWindowLongPtrW(hwnd, GWL_STYLE, style) == 0 && GetLastError() != ERROR_SUCCESS)
    {
        return std::unexpected{error_code::window_update_failed};
    }

    const display_mode previous_mode{state.mode};
    state.mode = settings.mode;
    constexpr UINT flags{SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED};
    if (!SetWindowPos(hwnd, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, flags))
    {
        state.mode = previous_mode;
        SetWindowLongPtrW(hwnd, GWL_STYLE, previous);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, flags | SWP_NOMOVE | SWP_NOSIZE);
        return std::unexpected{error_code::window_update_failed};
    }
    return {};
}
} // namespace nori::platform
