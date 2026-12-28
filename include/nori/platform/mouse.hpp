#pragma once
#include <nori/math/integer_vector.hpp>
#include <nori/math/vector.hpp>
#include <nori/platform/error_code.hpp>
#include <nori/platform/handle.hpp>
#include <nori/platform/input.hpp>

namespace nori::resource
{
struct image_view;
}

namespace nori::platform
{
enum class cursor_mode
{
    free,
    confined,
    locked
};

enum class system_cursor
{
    arrow,
    text,
    hand,
    crosshair,
    wait,
    progress,
    forbidden,
    move,
    resize_horizontal,
    resize_vertical,
    resize_nw_se,
    resize_ne_sw
};

cursor_mode current_cursor_mode(window_handle window);
result<void> set_cursor_mode(window_handle window, cursor_mode mode);
bool is_cursor_visible(window_handle window);
void set_cursor_visible(window_handle window, bool visible);
result<void> set_cursor(window_handle window, system_cursor cursor);
result<void> set_cursor(window_handle window, resource::image_view image, math::uvec2 hotspot = {});

bool is_mouse_button_down(mouse_button button);
window_handle mouse_focus();
math::vec2 mouse_position();
result<void> set_mouse_position(window_handle window, math::ivec2 position);
} // namespace nori::platform
