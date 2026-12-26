#include <array>
#include <utility>

#include <Windows.h>

#include <nori/platform/mouse.hpp>
#include <nori/platform/win32.hpp>

#include "icon.hpp"
#include "window_state.hpp"

namespace
{
void refresh_cursor(const nori::platform::window_state& state)
{
    POINT point{};
    if (!GetCursorPos(&point) || WindowFromPoint(point) != state.hwnd)
    {
        return;
    }

    RECT rect{};
    if (!ScreenToClient(state.hwnd, &point) ||
        !GetClientRect(state.hwnd, &rect) ||
        !PtInRect(&rect, point))
    {
        return;
    }

    SetCursor(state.cursor_visible ? state.shape : nullptr);
}
} // namespace

namespace nori::platform
{
bool update_cursor(window_state& state, bool release)
{
    RECT rect{};
    const bool active{!release && state.modal_depth == 0 && GetFocus() == state.hwnd && IsWindowVisible(state.hwnd) && !IsIconic(state.hwnd)};
    const bool capture{active && state.cursor != cursor_mode::free && GetClientRect(state.hwnd, &rect) && rect.right > 0 && rect.bottom > 0};
    const bool lock{capture && state.cursor == cursor_mode::locked};
    if (capture)
    {
        MapWindowPoints(state.hwnd, nullptr, reinterpret_cast<POINT*>(&rect), 2);
        if (lock)
        {
            const LONG x{rect.left + (rect.right - rect.left) / 2};
            const LONG y{rect.top + (rect.bottom - rect.top) / 2};
            rect = {x, y, x + 1, y + 1};
        }
        if (!ClipCursor(&rect))
        {
            return false;
        }
        state.clipped = true;
    }
    else if (state.clipped)
    {
        if (!ClipCursor(nullptr))
        {
            return false;
        }
        state.clipped = false;
    }
    if (state.hidden_by_lock != lock)
    {
        ShowCursor(!lock);
        state.hidden_by_lock = lock;
    }
    return true;
}

cursor_mode current_cursor_mode(window_handle window)
{
    return lookup_window(window).cursor;
}

result<void> set_cursor_mode(window_handle window, cursor_mode mode)
{
    window_state& state{lookup_window(window)};
    const cursor_mode previous{state.cursor};
    state.cursor = mode;
    if (!update_cursor(state))
    {
        state.cursor = previous;
        return std::unexpected{error_code::cursor_update_failed};
    }
    return {};
}

bool is_cursor_visible(window_handle window)
{
    const window_state& state{lookup_window(window)};
    return state.cursor_visible && !state.hidden_by_lock;
}

void set_cursor_visible(window_handle window, bool visible)
{
    window_state& state{lookup_window(window)};
    state.cursor_visible = visible;
    refresh_cursor(state);
}

result<void> set_cursor(window_handle window, system_cursor cursor)
{
    static const std::array ids{
        IDC_ARROW, IDC_IBEAM, IDC_HAND, IDC_CROSS, IDC_WAIT, IDC_APPSTARTING,
        IDC_NO, IDC_SIZEALL, IDC_SIZEWE, IDC_SIZENS, IDC_SIZENWSE, IDC_SIZENESW
    };
    static_assert(ids.size() == std::to_underlying(system_cursor::resize_ne_sw) + 1);

    const HCURSOR shape{LoadCursorW(nullptr, ids[std::to_underlying(cursor)])};
    if (!shape)
    {
        return std::unexpected{error_code::cursor_update_failed};
    }
    window_state& state{lookup_window(window)};
    state.shape = shape;
    refresh_cursor(state);
    state.custom_cursor.reset();
    return {};
}

result<void> set_cursor(window_handle window, resource::image_view image, math::uvec2 hotspot)
{
    auto icon{create_icon(image, hotspot)};
    if (!icon)
    {
        return std::unexpected{icon.error()};
    }
    window_state& state{lookup_window(window)};
    state.shape = icon->get();
    refresh_cursor(state);
    state.custom_cursor = std::move(*icon);
    return {};
}

result<void> set_mouse_position(window_handle window, math::ivec2 position)
{
    POINT point{position.x, position.y};
    if (!ClientToScreen(native_window_handle(window), &point) || !SetCursorPos(point.x, point.y))
    {
        return std::unexpected{error_code::cursor_update_failed};
    }
    return {};
}
} // namespace nori::platform
