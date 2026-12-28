#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

#include <nori/math/integer_vector.hpp>
#include <nori/math/vector.hpp>
#include <nori/platform/error_code.hpp>
#include <nori/platform/handle.hpp>
#include <nori/platform/input.hpp>

namespace nori::platform
{
struct quit_event
{
};

struct console_input_event
{
    std::string text;
};

struct close_event
{
    window_handle window;
};

struct focus_event
{
    window_handle window;
    bool focused;
};

struct resize_event
{
    window_handle window;
    math::uvec2 size;
    math::uvec2 drawable_size;
};

struct input_reset_event
{
    window_handle window;
};

struct key_event
{
    window_handle window;
    scan_code key;
    bool pressed;
    bool repeat;
};

struct text_input_event
{
    window_handle window;
    char32_t codepoint;
};

struct text_editing_event
{
    window_handle window;
    std::string text;
    std::uint32_t cursor;
    std::uint32_t selection_start;
    std::uint32_t selection_length;
};

struct mouse_position_event
{
    window_handle window;
    math::vec2 position;
};

struct mouse_delta_event
{
    window_handle window;
    math::vec2 delta;
};

struct mouse_button_event
{
    window_handle window;
    mouse_button button;
    bool pressed;
};

struct mouse_wheel_event
{
    window_handle window;
    float delta;
};

struct file_drop_event
{
    window_handle window;
    math::vec2 position;
    std::vector<std::filesystem::path> paths;
};

using event = std::variant<
    quit_event,
    console_input_event,
    close_event,
    focus_event,
    resize_event,
    input_reset_event,
    key_event,
    text_input_event,
    text_editing_event,
    mouse_position_event,
    mouse_delta_event,
    mouse_button_event,
    mouse_wheel_event,
    file_drop_event
>;

void poll_events(std::vector<event>& out);
result<void> wait_events();
result<void> wait_events_until(std::chrono::steady_clock::time_point deadline);
result<void> wake_events();
} // namespace nori::platform
