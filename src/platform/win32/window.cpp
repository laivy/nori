#include <algorithm>
#include <cassert>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <Windows.h>
#include <shellapi.h>
#include <windowsx.h>

#include <nori/core/slot_map.hpp>
#include <nori/core/win32.hpp>
#include <nori/platform/win32.hpp>
#include <nori/platform/window.hpp>

#include "event_queue.hpp"
#include "icon.hpp"
#include "input.hpp"
#include "raw_input.hpp"
#include "window_state.hpp"

namespace
{
namespace platform = nori::platform;

nori::core::slot_map<platform::window_handle, platform::window_state> windows;

void apply_size_limits(const platform::window_state& state, MINMAXINFO& info)
{
    const UINT dpi{GetDpiForWindow(state.hwnd)};
    RECT rect{};
    if (state.limits.minimum && platform::client_to_outer(*state.limits.minimum, state.windowed_style, dpi, rect))
    {
        info.ptMinTrackSize = {rect.right - rect.left, rect.bottom - rect.top};
    }
    if (state.limits.maximum && platform::client_to_outer(*state.limits.maximum, state.windowed_style, dpi, rect))
    {
        info.ptMaxTrackSize = {rect.right - rect.left, rect.bottom - rect.top};
        info.ptMaxSize.x = std::min(info.ptMaxSize.x, info.ptMaxTrackSize.x);
        info.ptMaxSize.y = std::min(info.ptMaxSize.y, info.ptMaxTrackSize.y);
    }
}

nori::math::uvec2 client_size(HWND hwnd)
{
    RECT rect{};
    GetClientRect(hwnd, &rect);
    return nori::math::uvec2{static_cast<std::uint32_t>(rect.right), static_cast<std::uint32_t>(rect.bottom)};
}

void reset_input(platform::window_state& state, bool release_focus)
{
    state.text.reset();
    platform::reset_window_input(state.id, release_focus);
    platform::enqueue_event(platform::input_reset_event{state.id});
}

void handle_focus_change(platform::window_state& state, bool focused)
{
    platform::update_cursor(state, !focused);
    if (focused)
    {
        platform::set_keyboard_focus(state.id);
    }
    else
    {
        reset_input(state, true);
    }
    platform::enqueue_event(platform::focus_event{state.id, focused});
}

void handle_modal_change(platform::window_state& state, bool entering)
{
    if (entering)
    {
        if (++state.modal_depth == 1)
        {
            reset_input(state, false);
            platform::update_cursor(state);
        }
    }
    else if (state.modal_depth && --state.modal_depth == 0)
    {
        platform::update_cursor(state);
    }
}

void handle_size_or_visibility(platform::window_state& state, UINT message, WPARAM w_param)
{
    if (message == WM_SIZE)
    {
        if (w_param != SIZE_MINIMIZED)
        {
            state.size = client_size(state.hwnd);
        }
        platform::enqueue_event(platform::resize_event{state.id, state.size, platform::window_drawable_size(state.id)});
    }
    const bool hiding{message == WM_SHOWWINDOW && !w_param};
    if (hiding)
    {
        platform::clear_mouse_focus(state.id);
    }
    platform::update_cursor(state, hiding);
}

void handle_raw_input_message(const platform::window_state& state, WPARAM w_param, LPARAM l_param)
{
    if (!state.modal_depth && GET_RAWINPUT_CODE_WPARAM(w_param) == RIM_INPUT && GetFocus() == state.hwnd)
    {
        RAWINPUT data{};
        UINT size{sizeof(data)};
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l_param), RID_INPUT, &data, &size, sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1))
        {
            platform::handle_raw_input(data, state.id);
        }
    }
}

void handle_file_drop(const platform::window_state& state, HDROP drop)
{
    POINT point{};
    if (!(GetWindowLongPtrW(state.hwnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES) || !DragQueryPoint(drop, &point))
    {
        return;
    }
    const UINT count{DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0)};
    if (count == 0)
    {
        return;
    }
    platform::file_drop_event event{
        .window = state.id,
        .position = {static_cast<float>(point.x), static_cast<float>(point.y)},
    };
    event.paths.reserve(count);
    for (UINT i{}; i < count; ++i)
    {
        const UINT length{DragQueryFileW(drop, i, nullptr, 0)};
        std::wstring path(length, L'\0');
        if (!length || DragQueryFileW(drop, i, path.data(), length + 1) != length)
        {
            return;
        }
        event.paths.emplace_back(std::move(path));
    }
    platform::enqueue_event(std::move(event));
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param)
{
    if (message == WM_NCCREATE)
    {
        const CREATESTRUCTW& creation{*reinterpret_cast<const CREATESTRUCTW*>(l_param)};
        SetLastError(ERROR_SUCCESS);
        if (SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation.lpCreateParams)) == 0 && GetLastError() != ERROR_SUCCESS)
        {
            return FALSE;
        }
        static_cast<platform::window_state*>(creation.lpCreateParams)->hwnd = hwnd;
    }
    platform::window_state* const state{reinterpret_cast<platform::window_state*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))};
    if (!state)
    {
        return DefWindowProcW(hwnd, message, w_param, l_param);
    }

    const platform::window_handle id{state->id};
    switch (message)
    {
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    {
        handle_focus_change(*state, message == WM_SETFOCUS);
        break;
    }
    case WM_ENTERSIZEMOVE:
    case WM_ENTERMENULOOP:
    {
        handle_modal_change(*state, true);
        break;
    }
    case WM_EXITSIZEMOVE:
    case WM_EXITMENULOOP:
    {
        handle_modal_change(*state, false);
        break;
    }
    case WM_GETMINMAXINFO:
    {
        if (state->mode == platform::display_mode::windowed)
        {
            apply_size_limits(*state, *reinterpret_cast<MINMAXINFO*>(l_param));
            return 0;
        }
        break;
    }
    case WM_SIZE:
    case WM_MOVE:
    case WM_SHOWWINDOW:
    {
        handle_size_or_visibility(*state, message, w_param);
        break;
    }
    case WM_DPICHANGED:
    {
        if (state->mode == platform::display_mode::windowed)
        {
            const RECT& rect{*reinterpret_cast<const RECT*>(l_param)};
            SetWindowPos(hwnd, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_SETCURSOR:
    {
        if (LOWORD(l_param) == HTCLIENT)
        {
            SetCursor(state->cursor_visible ? state->shape : nullptr);
            return TRUE;
        }
        break;
    }
    case WM_DROPFILES:
    {
        const std::unique_ptr<std::remove_pointer_t<HDROP>, decltype(&DragFinish)> drop{reinterpret_cast<HDROP>(w_param), &DragFinish};
        handle_file_drop(*state, drop.get());
        return 0;
    }
    case WM_INPUT:
    {
        handle_raw_input_message(*state, w_param, l_param);
        break;
    }
    case WM_MOUSEMOVE:
    {
        if (!state->modal_depth)
        {
            const nori::math::vec2 position{static_cast<float>(GET_X_LPARAM(l_param)), static_cast<float>(GET_Y_LPARAM(l_param))};
            platform::handle_mouse_position(id, position);
        }
        break;
    }
    case WM_MOUSELEAVE:
    {
        platform::clear_mouse_focus(id);
        break;
    }
    case WM_MOUSEWHEEL:
    {
        if (!state->modal_depth)
        {
            platform::enqueue_event(platform::mouse_wheel_event{id, static_cast<float>(GET_WHEEL_DELTA_WPARAM(w_param)) / WHEEL_DELTA});
        }
        break;
    }
    case WM_IME_SETCONTEXT:
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_CHAR:
    {
        if (!state->modal_depth && state->text.handle_ime(message, l_param))
        {
            return 0;
        }
        break;
    }
    case WM_CHAR:
    {
        if (!state->modal_depth)
        {
            state->text.handle_character(static_cast<char16_t>(w_param));
        }
        break;
    }
    case WM_CLOSE:
    {
        platform::enqueue_event(platform::close_event{id});
        return 0;
    }
    case WM_NCDESTROY:
    {
        platform::reset_window_input(id, true);
        platform::update_cursor(*state, true);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        state->hwnd = nullptr;
        break;
    }
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, w_param, l_param);
}
} // namespace

namespace nori::platform::detail
{
void window_deleter::operator()(window_handle handle) const
{
    if (const HWND hwnd{windows[handle].hwnd})
    {
        assert(GetWindowThreadProcessId(hwnd, nullptr) == GetCurrentThreadId());
        DestroyWindow(hwnd);
    }
    discard_window_events(handle);
    windows.erase(handle);
    if (windows.empty())
    {
        unregister_raw_input();
    }
}
} // namespace nori::platform::detail

namespace nori::platform
{
window_state& lookup_window(window_handle window)
{
    return windows[window];
}

bool client_to_outer(math::uvec2 size, DWORD style, UINT dpi, RECT& rect)
{
    rect = {0, 0, static_cast<LONG>(size.x), static_cast<LONG>(size.y)};
    return AdjustWindowRectExForDpi(&rect, style, FALSE, 0, dpi) != FALSE;
}

math::uvec2 limit_size(math::uvec2 size, const window_size_limits& limits)
{
    if (limits.minimum)
    {
        size = math::max(size, *limits.minimum);
    }
    if (limits.maximum)
    {
        size = math::min(size, *limits.maximum);
    }
    return size;
}

HWND native_window_handle(window_handle window)
{
    return windows[window].hwnd;
}

result<unique_window_handle> create_window(window_desc desc)
{
    const WNDCLASSW window_class{
        .lpfnWndProc = window_proc,
        .hInstance = GetModuleHandleW(nullptr),
        .hCursor = LoadCursorW(nullptr, IDC_ARROW),
        .lpszClassName = L"NoriPlatformWindow",
    };
    if (!RegisterClassW(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return std::unexpected{error_code::window_creation_failed};
    }
    if (windows.empty() && !register_raw_input())
    {
        return std::unexpected{error_code::raw_input_unavailable};
    }

    unique_window_handle owner{windows.emplace(), {}};
    window_state& state{windows[owner.get()]};
    state.id = owner.get();
    state.text = text_input{state.id};
    state.shape = window_class.hCursor;
    state.cursor_visible = true;
    state.windowed_style = desc.resizable ? WS_OVERLAPPEDWINDOW : WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    const std::wstring title{core::utf8_to_utf16(desc.title)};
    if (!CreateWindowExW(0, window_class.lpszClassName, title.c_str(), state.windowed_style, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, nullptr, nullptr, window_class.hInstance, &state))
    {
        return std::unexpected{error_code::window_creation_failed};
    }
    if (const result<void> res{set_display_settings(state.id, {desc.mode, desc.size})}; !res)
    {
        return std::unexpected{res.error()};
    }
    state.size = client_size(state.hwnd);
    discard_window_events(state.id);
    if (desc.visible)
    {
        show_window(state.id);
    }
    return owner;
}

void show_window(window_handle window)
{
    ShowWindow(native_window_handle(window), SW_SHOW);
}

void hide_window(window_handle window)
{
    ShowWindow(native_window_handle(window), SW_HIDE);
}

void minimize_window(window_handle window)
{
    ShowWindow(native_window_handle(window), SW_MINIMIZE);
}

void maximize_window(window_handle window)
{
    ShowWindow(native_window_handle(window), SW_MAXIMIZE);
}

void restore_window(window_handle window)
{
    ShowWindow(native_window_handle(window), SW_RESTORE);
}

void set_file_drop_enabled(window_handle window, bool enabled)
{
    DragAcceptFiles(native_window_handle(window), enabled);
}

result<void> set_window_title(window_handle window, std::string_view title)
{
    if (!SetWindowTextW(native_window_handle(window), core::utf8_to_utf16(title).c_str()))
    {
        return std::unexpected{error_code::window_update_failed};
    }
    return {};
}

result<void> set_window_icon(window_handle window, resource::image_view image)
{
    auto icon{create_icon(image, std::nullopt)};
    if (!icon)
    {
        return std::unexpected{icon.error()};
    }
    window_state& state{windows[window]};
    SendMessageW(state.hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon->get()));
    SendMessageW(state.hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon->get()));
    state.icon = std::move(*icon);
    return {};
}

void reset_window_icon(window_handle window)
{
    window_state& state{windows[window]};
    SendMessageW(state.hwnd, WM_SETICON, ICON_BIG, 0);
    SendMessageW(state.hwnd, WM_SETICON, ICON_SMALL, 0);
    state.icon.reset();
}

math::ivec2 window_position(window_handle window)
{
    RECT rect{};
    GetWindowRect(native_window_handle(window), &rect);
    return math::ivec2{rect.left, rect.top};
}

result<void> set_window_position(window_handle window, math::ivec2 position)
{
    const window_state& state{windows[window]};
    if (state.mode != display_mode::windowed || !SetWindowPos(state.hwnd, nullptr, position.x, position.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
    {
        return std::unexpected{error_code::window_update_failed};
    }
    return {};
}

math::uvec2 window_size(window_handle window)
{
    return windows[window].size;
}

result<void> set_window_size(window_handle window, math::uvec2 size)
{
    const window_state& state{windows[window]};
    size = limit_size(size, state.limits);
    RECT rect{};
    if (state.mode != display_mode::windowed ||
        !client_to_outer(size, state.windowed_style, GetDpiForWindow(state.hwnd), rect))
    {
        return std::unexpected{error_code::window_update_failed};
    }

    if (!SetWindowPos(state.hwnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
    {
        return std::unexpected{error_code::window_update_failed};
    }
    return {};
}

result<void> set_window_size_limits(window_handle window, window_size_limits limits)
{
    if (limits.minimum && limits.maximum && (limits.minimum->x > limits.maximum->x || limits.minimum->y > limits.maximum->y))
    {
        return std::unexpected{error_code::invalid_window_size_limits};
    }
    window_state& state{windows[window]};
    const window_size_limits previous{state.limits};
    state.limits = limits;
    if (state.mode == display_mode::windowed && state.size != limit_size(state.size, limits))
    {
        if (const auto res{set_window_size(window, state.size)}; !res)
        {
            state.limits = previous;
            return res;
        }
    }
    return {};
}

math::uvec2 window_drawable_size(window_handle window)
{
    return is_window_minimized(window) ? math::uvec2{} : window_size(window);
}

float window_display_scale(window_handle window)
{
    return static_cast<float>(GetDpiForWindow(native_window_handle(window))) / USER_DEFAULT_SCREEN_DPI;
}

bool is_window_always_on_top(window_handle window)
{
    return (GetWindowLongPtrW(native_window_handle(window), GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

result<void> set_window_always_on_top(window_handle window, bool enabled)
{
    constexpr UINT flags{SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER};
    if (!SetWindowPos(native_window_handle(window), enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, flags) || is_window_always_on_top(window) != enabled)
    {
        return std::unexpected{error_code::window_update_failed};
    }
    return {};
}

bool is_window_visible(window_handle window)
{
    return IsWindowVisible(native_window_handle(window)) != FALSE;
}

bool is_window_minimized(window_handle window)
{
    return IsIconic(native_window_handle(window)) != FALSE;
}

bool is_window_maximized(window_handle window)
{
    return IsZoomed(native_window_handle(window)) != FALSE;
}

bool is_window_focused(window_handle window)
{
    return GetFocus() == native_window_handle(window);
}
} // namespace nori::platform
