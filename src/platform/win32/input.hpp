#pragma once
#include <nori/math/vector.hpp>
#include <nori/platform/handle.hpp>
#include <nori/platform/input.hpp>

namespace nori::platform
{
void set_keyboard_focus(window_handle window);
void clear_mouse_focus(window_handle window);
void reset_window_input(window_handle window, bool release_focus);

void handle_key(window_handle window, scan_code key, bool down);
void handle_mouse_button(window_handle window, mouse_button button, bool down);
void handle_mouse_position(window_handle window, math::vec2 position);
} // namespace nori::platform
