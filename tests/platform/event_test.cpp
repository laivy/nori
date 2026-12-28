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
static_assert(std::is_convertible_v<nori::platform::resize_event, nori::platform::event>);
static_assert(std::is_convertible_v<nori::platform::key_event, nori::platform::event>);
static_assert(std::is_convertible_v<nori::platform::mouse_button_event, nori::platform::event>);

#ifdef _WIN32
TEST(event_test, receives_quit_without_a_window)
{
    PostQuitMessage(0);
    ASSERT_TRUE(nori::platform::wait_events());
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<nori::platform::quit_event>(events.front()));
    nori::platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}
#endif

TEST(event_test, wakes_from_another_thread_without_a_window)
{
    const std::jthread worker{[]()
    {
        EXPECT_TRUE(nori::platform::wake_events());
    }};
    ASSERT_TRUE(nori::platform::wait_events());
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}

TEST(event_test, returns_at_deadline_without_input)
{
    const std::chrono::steady_clock::time_point start{std::chrono::steady_clock::now()};
    ASSERT_TRUE(nori::platform::wait_events_until(start));
    ASSERT_TRUE(nori::platform::wait_events_until(start + std::chrono::milliseconds{10}));
}

#ifdef _WIN32
TEST(event_test, maps_extended_navigation_keys_to_physical_scan_codes)
{
    const std::pair<UINT, nori::platform::scan_code> keys[]{
        {VK_LEFT, nori::platform::scan_code::arrow_left},
        {VK_UP, nori::platform::scan_code::arrow_up},
        {VK_RIGHT, nori::platform::scan_code::arrow_right},
        {VK_DOWN, nori::platform::scan_code::arrow_down},
        {VK_HOME, nori::platform::scan_code::home},
        {VK_END, nori::platform::scan_code::end},
        {VK_PRIOR, nori::platform::scan_code::page_up},
        {VK_NEXT, nori::platform::scan_code::page_down},
        {VK_INSERT, nori::platform::scan_code::insert},
        {VK_DELETE, nori::platform::scan_code::del},
    };
    for (const auto& [virtual_key, key] : keys)
    {
        const UINT code{MapVirtualKeyW(virtual_key, MAPVK_VK_TO_VSC_EX)};
        EXPECT_EQ(0x100u | LOBYTE(code), static_cast<UINT>(key));
    }
}
#endif
} // namespace
