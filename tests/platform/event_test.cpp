#include <chrono>
#include <thread>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include <nori/platform.hpp>

#ifdef _WIN32
#include <nori/platform/win32.hpp>
#endif

namespace
{
namespace platform = nori::platform;

static_assert(std::is_convertible_v<platform::resize_event, platform::event>);
static_assert(std::is_convertible_v<platform::key_event, platform::event>);
static_assert(std::is_convertible_v<platform::mouse_button_event, platform::event>);

#ifdef _WIN32
TEST(event_test, receives_quit_without_a_window)
{
    PostQuitMessage(0);
    ASSERT_TRUE(platform::wait_events());
    std::vector<platform::event> events;
    platform::poll_events(events);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<platform::quit_event>(events.front()));
    platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}
#endif

TEST(event_test, wakes_from_another_thread_without_a_window)
{
    const std::jthread worker{[]()
    {
        EXPECT_TRUE(platform::wake_events());
    }};
    ASSERT_TRUE(platform::wait_events());
    std::vector<platform::event> events;
    platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}

TEST(event_test, returns_at_deadline_without_input)
{
    const std::chrono::steady_clock::time_point start{std::chrono::steady_clock::now()};
    ASSERT_TRUE(platform::wait_events_until(start));
    ASSERT_TRUE(platform::wait_events_until(start + std::chrono::milliseconds{10}));
}

#ifdef _WIN32
TEST(event_test, maps_extended_navigation_keys_to_physical_scan_codes)
{
    using platform::scan_code;
    const std::pair<UINT, scan_code> keys[]{
        {VK_LEFT, scan_code::arrow_left},
        {VK_UP, scan_code::arrow_up},
        {VK_RIGHT, scan_code::arrow_right},
        {VK_DOWN, scan_code::arrow_down},
        {VK_HOME, scan_code::home},
        {VK_END, scan_code::end},
        {VK_PRIOR, scan_code::page_up},
        {VK_NEXT, scan_code::page_down},
        {VK_INSERT, scan_code::insert},
        {VK_DELETE, scan_code::del},
    };
    for (const auto& [virtual_key, key] : keys)
    {
        const UINT code{MapVirtualKeyW(virtual_key, MAPVK_VK_TO_VSC_EX)};
        EXPECT_EQ(0x100u | LOBYTE(code), static_cast<UINT>(key));
    }
}
#endif
} // namespace
