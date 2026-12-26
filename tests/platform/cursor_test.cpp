#include <gtest/gtest.h>

#include <nori/platform.hpp>
#include <nori/platform/win32.hpp>
#include <nori/resource/image.hpp>

namespace
{
namespace platform = nori::platform;

TEST(cursor_test, selects_system_and_custom_cursors_per_window)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const platform::window_handle id{owner->get()};
    const HWND hwnd{platform::native_window_handle(id)};
    const auto select_cursor = [&]()
    {
        SendMessageW(hwnd, WM_SETCURSOR, reinterpret_cast<WPARAM>(hwnd), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        return GetCursor();
    };
    const std::vector<std::byte> pixels(16 * 16 * 4, std::byte{255});
    const nori::resource::image_view image{nori::resource::image_format::rgba8_unorm, 16, 16, 1, pixels};
    EXPECT_EQ(platform::set_cursor(id, image, {16, 0}), std::unexpected{platform::error_code::invalid_cursor_hotspot});
    ASSERT_TRUE(platform::set_cursor(id, image, {2, 3}));
    const HCURSOR previous{GetCursor()};
    ICONINFO info{};
    if (GetIconInfo(select_cursor(), &info))
    {
        EXPECT_FALSE(info.fIcon);
        EXPECT_EQ(info.xHotspot, 2u);
        EXPECT_EQ(info.yHotspot, 3u);
        DeleteObject(info.hbmColor);
        DeleteObject(info.hbmMask);
    }
    else
    {
        ADD_FAILURE();
    }
    platform::set_cursor_visible(id, false);
    EXPECT_FALSE(platform::is_cursor_visible(id));
    EXPECT_EQ(select_cursor(), nullptr);
    EXPECT_TRUE(platform::set_cursor(id, platform::system_cursor::hand));
    platform::set_cursor_visible(id, true);
    EXPECT_TRUE(platform::is_cursor_visible(id));
    EXPECT_EQ(select_cursor(), LoadCursorW(nullptr, IDC_HAND));
    SetCursor(previous);
}

TEST(cursor_test, accepts_mouse_position_in_client_coordinates)
{
    const auto owner{platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    POINT point{};
    if (!GetCursorPos(&point))
    {
        GTEST_SKIP();
    }
    ASSERT_TRUE(ScreenToClient(platform::native_window_handle(owner->get()), &point));
    EXPECT_TRUE(platform::set_mouse_position(owner->get(), {point.x, point.y}));
}
} // namespace
