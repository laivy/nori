#pragma once
#include <optional>
#include <string_view>

#include <nori/platform/display.hpp>
#include <nori/platform/handle.hpp>

namespace nori::resource
{
struct image_view;
}

namespace nori::platform::detail
{
class window_deleter
{
public:
    void operator()(window_handle handle) const;
};
} // namespace nori::platform::detail

namespace nori::platform
{
using unique_window_handle = core::unique_handle<window_handle, detail::window_deleter>;

struct window_desc
{
    std::string_view title;
    math::uvec2 size;
    display_mode mode;
    bool resizable;
    bool visible;
};

struct window_size_limits
{
    std::optional<math::uvec2> minimum;
    std::optional<math::uvec2> maximum;
};

result<unique_window_handle> create_window(window_desc desc);

void show_window(window_handle window);
void hide_window(window_handle window);
void minimize_window(window_handle window);
void maximize_window(window_handle window);
void restore_window(window_handle window);

void set_file_drop_enabled(window_handle window, bool enabled);

result<void> set_window_title(window_handle window, std::string_view title);
result<void> set_window_icon(window_handle window, resource::image_view image);
void reset_window_icon(window_handle window);

math::ivec2 window_position(window_handle window);
result<void> set_window_position(window_handle window, math::ivec2 position);
math::uvec2 window_size(window_handle window);
result<void> set_window_size(window_handle window, math::uvec2 size);
result<void> set_window_size_limits(window_handle window, window_size_limits limits);
math::uvec2 window_drawable_size(window_handle window);
float window_display_scale(window_handle window);

bool is_window_always_on_top(window_handle window);
result<void> set_window_always_on_top(window_handle window, bool enabled);

bool is_window_visible(window_handle window);
bool is_window_minimized(window_handle window);
bool is_window_maximized(window_handle window);
bool is_window_focused(window_handle window);
} // namespace nori::platform
