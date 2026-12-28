#include <algorithm>

#include <gtest/gtest.h>

#include <nori/platform.hpp>

namespace
{
TEST(display_test, lists_primary_and_window_displays_with_work_areas)
{
    const auto list{nori::platform::displays()};
    ASSERT_TRUE(list);
    const auto primary{nori::platform::primary_display()};
    ASSERT_TRUE(primary);
    EXPECT_TRUE(primary->primary);
    EXPECT_EQ(std::ranges::count(*list, true, &nori::platform::display_info::primary), 1);
    EXPECT_TRUE(std::ranges::contains(*list, primary->name, &nori::platform::display_info::name));
    for (const auto& info : *list)
    {
        EXPECT_FALSE(info.name.empty());
        EXPECT_GT(info.size.x, 0u);
        EXPECT_GT(info.size.y, 0u);
        EXPECT_LE(info.work_size.x, info.size.x);
        EXPECT_LE(info.work_size.y, info.size.y);
    }
    const nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const auto display{nori::platform::window_display(owner.get())};
    ASSERT_TRUE(display);
    EXPECT_TRUE(std::ranges::contains(*list, display->name, &nori::platform::display_info::name));
}

TEST(display_test, reports_unique_resolution_and_refresh_rate_pairs)
{
    const auto primary{nori::platform::primary_display()};
    ASSERT_TRUE(primary);
    const auto modes{nori::platform::display_resolutions(primary->name)};
    ASSERT_TRUE(modes);
    EXPECT_FALSE(modes->empty());
    for (const auto& mode : *modes)
    {
        EXPECT_GT(mode.size.x, 0u);
        EXPECT_GT(mode.size.y, 0u);
        EXPECT_EQ(std::ranges::count(*modes, mode), 1);
    }
    EXPECT_EQ(nori::platform::display_resolutions("missing-display"), std::unexpected{nori::platform::error_code::display_query_failed});
}
} // namespace
