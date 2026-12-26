#pragma once
#include <Windows.h>

#include <nori/math/integer_vector.hpp>
#include <nori/platform/display.hpp>
#include <nori/platform/mouse.hpp>
#include <nori/platform/window.hpp>

#include "icon.hpp"
#include "text_input.hpp"

namespace nori::platform
{
struct window_state
{
    window_handle id;
    HWND hwnd;
    DWORD windowed_style;
    math::uvec2 size;
    display_mode mode;
    cursor_mode cursor;
    HCURSOR shape;
    unique_icon custom_cursor;
    unique_icon icon;
    window_size_limits limits;
    bool cursor_visible;
    bool clipped;
    bool hidden_by_lock;
    unsigned modal_depth;
    text_input text;
};

window_state& lookup_window(window_handle window);
bool client_to_outer(math::uvec2 size, DWORD style, UINT dpi, RECT& rect);
math::uvec2 limit_size(math::uvec2 size, const window_size_limits& limits);
bool update_cursor(window_state& state, bool release = false);
} // namespace nori::platform
