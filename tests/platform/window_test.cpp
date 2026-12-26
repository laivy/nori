#include <algorithm>
#include <chrono>

#include <gtest/gtest.h>

#include <nori/platform.hpp>
#include <nori/platform/win32.hpp>
#include <nori/resource/image.hpp>

#include "../../src/platform/win32/raw_input.hpp"

namespace
{
namespace platform = nori::platform;

TEST(window_test, manages_client_size_and_native_window_lifetime)
{
    auto owner{platform::create_window({.title = "Nori", .size = {640, 480}, .resizable = true})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const HWND hwnd{platform::native_window_handle(id)};
    ASSERT_TRUE(IsWindow(hwnd));
    EXPECT_FALSE(platform::is_window_visible(id));
    EXPECT_FALSE(platform::is_window_minimized(id));
    EXPECT_FLOAT_EQ(platform::window_display_scale(id), static_cast<float>(GetDpiForWindow(hwnd)) / USER_DEFAULT_SCREEN_DPI);
    EXPECT_EQ(platform::window_size(id), (nori::math::uvec2{640, 480}));
    EXPECT_EQ(platform::window_drawable_size(id), (nori::math::uvec2{640, 480}));
    ASSERT_TRUE(platform::set_window_title(id, "테스트"));
    wchar_t title[32]{};
    GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    EXPECT_STREQ(title, L"테스트");

    ASSERT_TRUE(platform::set_window_size(id, {512, 384}));
    EXPECT_EQ(platform::window_size(id), (nori::math::uvec2{512, 384}));
    EXPECT_EQ(platform::window_drawable_size(id), (nori::math::uvec2{512, 384}));
    std::vector<platform::event> events;
    platform::poll_events(events);
    EXPECT_TRUE(std::ranges::any_of(events, [&](const auto& value)
    {
        const platform::resize_event* const resize{std::get_if<platform::resize_event>(&value)};
        return resize && resize->window == id && resize->size == nori::math::uvec2{512, 384} && resize->drawable_size == resize->size;
    }));

    ASSERT_TRUE(platform::set_cursor_mode(id, platform::cursor_mode::locked));
    EXPECT_EQ(platform::current_cursor_mode(id), platform::cursor_mode::locked);
    owner->reset();
    EXPECT_FALSE(IsWindow(hwnd));
}

TEST(window_test, preserves_client_size_while_minimized)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {640, 480}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    constexpr nori::math::uvec2 size{480, 320};
    ASSERT_TRUE(platform::set_window_size(id, size));
    platform::minimize_window(id);
    ASSERT_TRUE(platform::is_window_minimized(id));
    EXPECT_EQ(platform::window_size(id), size);
    EXPECT_EQ(platform::current_display_settings(id).size, size);
    EXPECT_EQ(platform::window_drawable_size(id), nori::math::uvec2{});

    std::vector<platform::event> events;
    platform::poll_events(events);
    EXPECT_TRUE(std::ranges::any_of(events, [&](const auto& value)
    {
        const platform::resize_event* const resize{std::get_if<platform::resize_event>(&value)};
        return resize && resize->window == id && resize->size == size && resize->drawable_size == nori::math::uvec2{};
    }));
}

TEST(window_test, maximizes_and_restores_window)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {480, 320}, .resizable = true})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const nori::math::uvec2 size{platform::window_size(id)};
    EXPECT_FALSE(platform::is_window_maximized(id));

    platform::maximize_window(id);
    EXPECT_TRUE(platform::is_window_maximized(id));
    EXPECT_FALSE(platform::is_window_minimized(id));

    platform::restore_window(id);
    EXPECT_FALSE(platform::is_window_maximized(id));
    EXPECT_FALSE(platform::is_window_minimized(id));
    EXPECT_EQ(platform::window_size(id), size);
}

TEST(window_test, switches_between_borderless_and_windowed)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {480, 320}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const platform::display_settings initial{platform::current_display_settings(id)};
    ASSERT_TRUE(platform::set_display_settings(id, {.mode = platform::display_mode::borderless}));
    EXPECT_EQ(platform::current_display_settings(id).mode, platform::display_mode::borderless);
    EXPECT_EQ(platform::window_drawable_size(id), platform::window_size(id));
    EXPECT_FALSE(platform::set_window_size(id, {300, 200}));
    ASSERT_TRUE(platform::set_display_settings(id, initial));
    EXPECT_EQ(platform::current_display_settings(id).mode, platform::display_mode::windowed);
    EXPECT_EQ(platform::window_size(id), initial.size);
    EXPECT_EQ(platform::window_drawable_size(id), initial.size);
    EXPECT_FALSE(platform::is_window_visible(id));
}

TEST(window_test, routes_close_requests_without_destroying_windows_or_quitting)
{
    auto first{platform::create_window({.title = "First", .size = {320, 240}})};
    const auto second{platform::create_window({.title = "Second", .size = {320, 240}})};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    const HWND hwnd{platform::native_window_handle(second->get())};
    SendMessageW(platform::native_window_handle(first->get()), WM_CLOSE, 0, 0);
    SendMessageW(hwnd, WM_CLOSE, 0, 0);
    first->reset();

    ASSERT_TRUE(platform::wait_events());
    ASSERT_TRUE(platform::wait_events_until(std::chrono::steady_clock::now() + std::chrono::seconds{1}));
    std::vector<platform::event> events;
    platform::poll_events(events);
    ASSERT_EQ(events.size(), 1u);
    ASSERT_TRUE(std::holds_alternative<platform::close_event>(events.front()));
    EXPECT_EQ(std::get<platform::close_event>(events.front()).window, second->get());
    EXPECT_TRUE(IsWindow(hwnd));
    platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}

TEST(window_test, decodes_text_and_resets_partial_input_on_focus_loss)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const HWND hwnd{platform::native_window_handle(owner->get())};
    SendMessageW(hwnd, WM_CHAR, 0xD83D, 0);
    SendMessageW(hwnd, WM_KILLFOCUS, 0, 0);
    SendMessageW(hwnd, WM_CHAR, 0xDE00, 0);
    SendMessageW(hwnd, WM_CHAR, L'한', 0);
    SendMessageW(hwnd, WM_CHAR, 0xD83D, 0);
    SendMessageW(hwnd, WM_CHAR, 0xDE00, 0);

    std::vector<platform::event> events;
    platform::poll_events(events);
    ASSERT_EQ(events.size(), 4u);
    EXPECT_TRUE(std::holds_alternative<platform::input_reset_event>(events[0]));
    EXPECT_TRUE(std::holds_alternative<platform::focus_event>(events[1]));
    EXPECT_EQ(std::get<platform::text_input_event>(events[2]).codepoint, U'한');
    EXPECT_EQ(std::get<platform::text_input_event>(events[3]).codepoint, U'\U0001F600');
    EXPECT_FALSE(platform::key_name(platform::scan_code::a).empty());
}

TEST(window_test, tracks_held_keys_and_buttons_until_release_or_input_reset)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const HWND hwnd{platform::native_window_handle(id)};
    SendMessageW(hwnd, WM_SETFOCUS, 0, 0);
    EXPECT_EQ(platform::keyboard_focus(), id);
    EXPECT_FALSE(platform::is_key_down(platform::scan_code::w));
    EXPECT_FALSE(platform::is_mouse_button_down(platform::mouse_button::left));

    RAWINPUT key{};
    key.header.dwType = RIM_TYPEKEYBOARD;
    key.data.keyboard.MakeCode = static_cast<USHORT>(platform::scan_code::w);
    key.data.keyboard.VKey = 'W';
    RAWINPUT mouse{};
    mouse.header.dwType = RIM_TYPEMOUSE;
    mouse.data.mouse.usButtonFlags = RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_BUTTON_5_DOWN;
    platform::handle_raw_input(key, id);
    platform::handle_raw_input(key, id);
    platform::handle_raw_input(mouse, id);
    std::vector<platform::event> events;
    platform::poll_events(events);
    ASSERT_EQ(events.size(), 5u);
    ASSERT_TRUE(std::holds_alternative<platform::key_event>(events[1]));
    ASSERT_TRUE(std::holds_alternative<platform::key_event>(events[2]));
    EXPECT_FALSE(std::get<platform::key_event>(events[1]).repeat);
    EXPECT_TRUE(std::get<platform::key_event>(events[2]).repeat);
    platform::poll_events(events);
    EXPECT_TRUE(platform::is_key_down(platform::scan_code::w));
    EXPECT_TRUE(platform::is_mouse_button_down(platform::mouse_button::left));
    EXPECT_TRUE(platform::is_mouse_button_down(platform::mouse_button::x2));

    key.data.keyboard.Flags = RI_KEY_BREAK;
    mouse.data.mouse.usButtonFlags = RI_MOUSE_LEFT_BUTTON_UP;
    platform::handle_raw_input(key, id);
    platform::handle_raw_input(mouse, id);
    EXPECT_FALSE(platform::is_key_down(platform::scan_code::w));
    EXPECT_FALSE(platform::is_mouse_button_down(platform::mouse_button::left));
    EXPECT_TRUE(platform::is_mouse_button_down(platform::mouse_button::x2));

    key.data.keyboard.Flags = 0;
    platform::handle_raw_input(key, id);
    SendMessageW(hwnd, WM_KILLFOCUS, 0, 0);
    EXPECT_FALSE(platform::keyboard_focus());
    EXPECT_FALSE(platform::is_key_down(platform::scan_code::w));
    EXPECT_FALSE(platform::is_mouse_button_down(platform::mouse_button::x2));
}

TEST(window_test, clears_held_input_on_modal_entry_and_destruction)
{
    auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const HWND hwnd{platform::native_window_handle(id)};
    SendMessageW(hwnd, WM_SETFOCUS, 0, 0);
    RAWINPUT mouse{};
    mouse.header.dwType = RIM_TYPEMOUSE;
    mouse.data.mouse.usButtonFlags = RI_MOUSE_RIGHT_BUTTON_DOWN;
    platform::handle_raw_input(mouse, id);
    EXPECT_TRUE(platform::is_mouse_button_down(platform::mouse_button::right));
    SendMessageW(hwnd, WM_ENTERSIZEMOVE, 0, 0);
    EXPECT_FALSE(platform::is_mouse_button_down(platform::mouse_button::right));
    EXPECT_EQ(platform::keyboard_focus(), id);
    SendMessageW(hwnd, WM_EXITSIZEMOVE, 0, 0);
    platform::handle_raw_input(mouse, id);
    EXPECT_TRUE(platform::is_mouse_button_down(platform::mouse_button::right));
    owner->reset();
    EXPECT_FALSE(platform::is_mouse_button_down(platform::mouse_button::right));
}

TEST(window_test, tracks_mouse_focus_independently_of_keyboard_focus)
{
    auto first{platform::create_window({.title = "First", .size = {320, 240}})};
    const auto second{platform::create_window({.title = "Second", .size = {320, 240}})};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    const HWND a{platform::native_window_handle(first->get())};
    const HWND b{platform::native_window_handle(second->get())};
    SendMessageW(a, WM_SETFOCUS, 0, 0);
    SendMessageW(a, WM_MOUSEMOVE, 0, MAKELPARAM(1, 2));
    SendMessageW(b, WM_MOUSEMOVE, 0, MAKELPARAM(-3, 17));
    SendMessageW(a, WM_MOUSELEAVE, 0, 0);
    EXPECT_EQ(platform::keyboard_focus(), first->get());
    EXPECT_EQ(platform::mouse_focus(), second->get());
    EXPECT_EQ(platform::mouse_position(), (nori::math::vec2{-3.0f, 17.0f}));
    SendMessageW(b, WM_MOUSELEAVE, 0, 0);
    EXPECT_FALSE(platform::mouse_focus());
    EXPECT_EQ(platform::mouse_position(), nori::math::vec2{});
    SendMessageW(a, WM_MOUSEMOVE, 0, MAKELPARAM(4, 5));
    first->reset();
    EXPECT_FALSE(platform::keyboard_focus());
    EXPECT_FALSE(platform::mouse_focus());
    EXPECT_EQ(platform::mouse_position(), nori::math::vec2{});
}

TEST(window_test, reports_signed_mouse_coordinates_and_fractional_wheel_motion)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const HWND hwnd{platform::native_window_handle(owner->get())};
    SendMessageW(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(-3, 17));
    SendMessageW(hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA / 2), 0);
    std::vector<platform::event> events;
    platform::poll_events(events);
    ASSERT_EQ(events.size(), 2u);
    ASSERT_TRUE(std::holds_alternative<platform::mouse_position_event>(events[0]));
    ASSERT_TRUE(std::holds_alternative<platform::mouse_wheel_event>(events[1]));
    EXPECT_EQ(std::get<platform::mouse_position_event>(events[0]).position, (nori::math::vec2{-3.0f, 17.0f}));
    EXPECT_EQ(std::get<platform::mouse_wheel_event>(events[1]).delta, -0.5f);
}

TEST(window_test, positions_window_and_changes_topmost_without_showing_it)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {400, 300}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const nori::math::ivec2 position{platform::window_position(id) + nori::math::ivec2{7, 11}};
    ASSERT_TRUE(platform::set_window_position(id, position));
    EXPECT_EQ(platform::window_position(id), position);
    EXPECT_FALSE(platform::is_window_always_on_top(id));
    ASSERT_TRUE(platform::set_window_always_on_top(id, true));
    EXPECT_TRUE(platform::is_window_always_on_top(id));
    ASSERT_TRUE(platform::set_window_always_on_top(id, false));
    EXPECT_FALSE(platform::is_window_always_on_top(id));
    EXPECT_FALSE(platform::is_window_visible(id));
    ASSERT_TRUE(platform::set_display_settings(id, {.mode = platform::display_mode::borderless}));
    EXPECT_FALSE(platform::set_window_position(id, position));
}

TEST(window_test, constrains_client_size_only_in_windowed_mode)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {400, 300}, .resizable = true})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    constexpr nori::math::uvec2 minimum{480, 320};
    constexpr nori::math::uvec2 maximum{640, 480};
    ASSERT_TRUE(platform::set_window_size_limits(id, {minimum, maximum}));
    EXPECT_EQ(platform::window_size(id), minimum);
    EXPECT_EQ(platform::set_window_size_limits(id, {maximum, minimum}), std::unexpected{platform::error_code::invalid_window_size_limits});
    ASSERT_TRUE(platform::set_window_size(id, {800, 200}));
    EXPECT_EQ(platform::window_size(id), (nori::math::uvec2{640, 320}));
    MINMAXINFO info{};
    SendMessageW(platform::native_window_handle(id), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&info));
    EXPECT_EQ(info.ptMaxTrackSize.x - info.ptMinTrackSize.x, 160);
    EXPECT_EQ(info.ptMaxTrackSize.y - info.ptMinTrackSize.y, 160);
    ASSERT_TRUE(platform::set_display_settings(id, {.mode = platform::display_mode::borderless}));
    const auto display{platform::window_display(id)};
    ASSERT_TRUE(display);
    EXPECT_EQ(platform::window_size(id), display->size);
    ASSERT_TRUE(platform::set_display_settings(id, {platform::display_mode::windowed, {800, 600}}));
    EXPECT_EQ(platform::window_size(id), maximum);
    ASSERT_TRUE(platform::set_window_size_limits(id, {}));
    ASSERT_TRUE(platform::set_window_size(id, {400, 300}));
    EXPECT_EQ(platform::window_size(id), (nori::math::uvec2{400, 300}));
}

TEST(window_test, copies_and_resets_window_icon)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const HWND hwnd{platform::native_window_handle(id)};
    const LRESULT original{SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0)};
    {
        const std::vector<std::byte> pixels(32 * 32 * 4, std::byte{255});
        ASSERT_TRUE(platform::set_window_icon(id, {nori::resource::image_format::rgba8_unorm, 32, 32, 1, pixels}));
    }
    const LRESULT icon{SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0)};
    EXPECT_NE(icon, 0);
    EXPECT_NE(SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0), 0);
    EXPECT_EQ(platform::set_window_icon(id, {}), std::unexpected{platform::error_code::invalid_image});
    EXPECT_EQ(SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0), icon);
    platform::reset_window_icon(id);
    EXPECT_EQ(SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0), original);
}
} // namespace
