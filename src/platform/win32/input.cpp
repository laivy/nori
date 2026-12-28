#include <bitset>
#include <cstddef>

#include <nori/core/win32.hpp>
#include <nori/platform/keyboard.hpp>
#include <nori/platform/mouse.hpp>
#include <nori/platform/win32.hpp>

#include "event_queue.hpp"
#include "input.hpp"

namespace
{
namespace platform = nori::platform;

struct keyboard_state
{
    static constexpr std::size_t scan_code_count{0x300};

    platform::window_handle focus;
    std::bitset<scan_code_count> pressed;
};

struct mouse_state
{
    static constexpr std::size_t button_count{static_cast<std::size_t>(platform::mouse_button::x2) + 1};

    platform::window_handle focus;
    nori::math::vec2 position;
    std::bitset<button_count> pressed;
};

keyboard_state keyboard{};
mouse_state mouse{};

void reset_pressed()
{
    keyboard.pressed.reset();
    mouse.pressed.reset();
}
} // namespace

namespace nori::platform
{
void set_keyboard_focus(window_handle window)
{
    if (keyboard.focus != window)
    {
        reset_pressed();
        keyboard.focus = window;
    }
}

void clear_mouse_focus(window_handle window)
{
    if (mouse.focus == window)
    {
        mouse.focus = {};
        mouse.position = {};
    }
}

void reset_window_input(window_handle window, bool release_focus)
{
    if (keyboard.focus == window)
    {
        reset_pressed();
        if (release_focus)
        {
            keyboard.focus = {};
        }
    }
    clear_mouse_focus(window);
}

void handle_key(window_handle window, scan_code key, bool down)
{
    const std::size_t index{static_cast<std::size_t>(key)};
    enqueue_event(key_event{window, key, down, down && keyboard.pressed[index]});
    keyboard.pressed[index] = down && key != scan_code::pause;
}

void handle_mouse_button(window_handle window, mouse_button button, bool down)
{
    mouse.pressed[static_cast<std::size_t>(button)] = down;
    enqueue_event(mouse_button_event{window, button, down});
}

void handle_mouse_position(window_handle window, math::vec2 position)
{
    enqueue_event(mouse_position_event{window, position});
    if (mouse.focus != window)
    {
        TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE, native_window_handle(window), 0};
        if (!TrackMouseEvent(&tracking))
        {
            clear_mouse_focus(mouse.focus);
            return;
        }
        mouse.focus = window;
    }
    mouse.position = position;
}

std::string key_name(scan_code key)
{
    if (key == scan_code::unknown)
    {
        return {};
    }
    wchar_t name[128]{};
    const LONG code{static_cast<LONG>(key)};
    const int length{GetKeyNameTextW((code & 0x1FF) << 16, name, ARRAYSIZE(name))};
    return length > 0 ? core::utf16_to_utf8({name, static_cast<std::size_t>(length)}) : std::string{};
}

window_handle keyboard_focus()
{
    return keyboard.focus;
}

bool is_key_down(scan_code key)
{
    return keyboard.pressed[static_cast<std::size_t>(key)];
}

bool is_mouse_button_down(mouse_button button)
{
    return mouse.pressed[static_cast<std::size_t>(button)];
}

window_handle mouse_focus()
{
    return mouse.focus;
}

math::vec2 mouse_position()
{
    return mouse.position;
}
} // namespace nori::platform
