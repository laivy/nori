#include <cstdlib>
#include <string>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>
#include <nori/platform.hpp>

namespace
{
TEST(path_test, returns_absolute_path_of_running_executable)
{
    const auto path{nori::platform::executable_path()};
    ASSERT_TRUE(path);
    EXPECT_TRUE(path->is_absolute());
    EXPECT_TRUE(std::filesystem::is_regular_file(*path));
    EXPECT_EQ(path->stem(), "nori_platform_tests");
}

TEST(path_test, resolves_per_user_directories_for_utf8_app_names)
{
    constexpr std::string_view name{"Nori 테스트"};
    const auto data{nori::platform::user_data_directory(name)};
    const auto config{nori::platform::user_config_directory(name)};
    const auto cache{nori::platform::cache_directory(name)};
    ASSERT_TRUE(data);
    ASSERT_TRUE(config);
    ASSERT_TRUE(cache);
    EXPECT_TRUE(data->is_absolute());
    EXPECT_TRUE(config->is_absolute());
    EXPECT_TRUE(cache->is_absolute());
    EXPECT_EQ(nori::core::path_to_utf8(data->filename()), name);
    EXPECT_EQ(nori::core::path_to_utf8(config->filename()), name);
#ifdef _WIN32
    EXPECT_EQ(*cache, *data / "cache");
#else
    EXPECT_EQ(nori::core::path_to_utf8(cache->filename()), name);
#endif
}

#ifndef _WIN32
TEST(path_test, uses_absolute_xdg_paths_and_ignores_relative_overrides)
{
    const char* const home{std::getenv("HOME")};
    if (!home || home[0] != '/')
    {
        GTEST_SKIP();
    }
    const std::filesystem::path fallback{std::filesystem::path{home} / ".local/share/Nori"};
    const char* const original{std::getenv("XDG_DATA_HOME")};
    const bool had_value{original != nullptr};
    const std::string saved{original ? original : ""};
    EXPECT_EQ(setenv("XDG_DATA_HOME", "/tmp/nori-data", 1), 0);
    EXPECT_EQ(nori::platform::user_data_directory("Nori"), std::filesystem::path{"/tmp/nori-data/Nori"});
    EXPECT_EQ(setenv("XDG_DATA_HOME", "relative", 1), 0);
    EXPECT_EQ(nori::platform::user_data_directory("Nori"), fallback);
    if (had_value)
    {
        EXPECT_EQ(setenv("XDG_DATA_HOME", saved.c_str(), 1), 0);
    }
    else
    {
        EXPECT_EQ(unsetenv("XDG_DATA_HOME"), 0);
    }
}
#endif
} // namespace
