#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nori/math/integer_vector.hpp>
#include <nori/platform/error_code.hpp>
#include <nori/platform/handle.hpp>

namespace nori::platform
{
enum class display_mode
{
    windowed,
    borderless
};

struct display_settings
{
    display_mode mode;
    math::uvec2 size;
};

struct display_info
{
    std::string name;
    math::ivec2 position;
    math::uvec2 size;
    math::ivec2 work_position;
    math::uvec2 work_size;
    std::uint32_t refresh_rate_hz;
    bool primary;
};

struct display_resolution
{
    constexpr bool operator==(const display_resolution&) const = default;

    math::uvec2 size;
    std::uint32_t refresh_rate_hz;
};

result<std::vector<display_info>> displays();
result<display_info> primary_display();
result<display_info> window_display(window_handle window);
result<std::vector<display_resolution>> display_resolutions(std::string_view name);

display_settings current_display_settings(window_handle window);
result<void> set_display_settings(window_handle window, display_settings settings);
} // namespace nori::platform
