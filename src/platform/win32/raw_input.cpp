#include <cstdint>
#include <vector>

#include <Windows.h>
#include <hidusage.h>

#include "event_queue.hpp"
#include "input.hpp"
#include "raw_input.hpp"

namespace
{
bool set_devices(DWORD flags)
{
    const RAWINPUTDEVICE devices[]{
        {HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_KEYBOARD, flags, nullptr},
        {HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE, flags, nullptr},
    };
    return RegisterRawInputDevices(devices, ARRAYSIZE(devices), sizeof(RAWINPUTDEVICE)) != FALSE;
}

nori::platform::scan_code decode_scan_code(const RAWKEYBOARD& keyboard)
{
    constexpr USHORT overrun_make_code{0xFF};
    if (keyboard.MakeCode == overrun_make_code || keyboard.VKey >= 0xFF)
    {
        return nori::platform::scan_code::unknown;
    }

    WORD code{};
    if (keyboard.MakeCode == 0)
    {
        code = LOWORD(MapVirtualKeyW(keyboard.VKey, MAPVK_VK_TO_VSC_EX));
    }
    else
    {
        BYTE prefix{};
        if (keyboard.Flags & RI_KEY_E0)
        {
            prefix = 0xE0;
        }
        else if (keyboard.Flags & RI_KEY_E1)
        {
            prefix = 0xE1;
        }
        code = MAKEWORD(keyboard.MakeCode & 0x7F, prefix);
    }

    if (code == 0xE11D || code == 0xE02A || code == 0xE036)
    {
        return nori::platform::scan_code::unknown;
    }
    if (keyboard.VKey == VK_SHIFT && code != 0x2A && code != 0x36)
    {
        return nori::platform::scan_code::unknown;
    }

    switch (keyboard.VKey)
    {
    case VK_NUMLOCK:
    {
        return nori::platform::scan_code::num_lock;
    }
    case VK_PAUSE:
    {
        return nori::platform::scan_code::pause;
    }
    case VK_SNAPSHOT:
    {
        return nori::platform::scan_code::print_screen;
    }
    default:
        break;
    }

    const std::uint16_t key{LOBYTE(code)};
    if (key == 0)
    {
        return nori::platform::scan_code::unknown;
    }
    switch (HIBYTE(code))
    {
    case 0x00:
    {
        return nori::platform::scan_code{key};
    }
    case 0xE0:
    {
        return nori::platform::scan_code{static_cast<std::uint16_t>(0x100 | key)};
    }
    case 0xE1:
    {
        return nori::platform::scan_code{static_cast<std::uint16_t>(0x200 | key)};
    }
    default:
        return nori::platform::scan_code::unknown;
    }
}

void decode_mouse(const RAWMOUSE& mouse, nori::platform::window_handle window)
{
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0 && (mouse.lLastX != 0 || mouse.lLastY != 0))
    {
        nori::platform::enqueue_event(nori::platform::mouse_delta_event{window, {static_cast<float>(mouse.lLastX), static_cast<float>(mouse.lLastY)}});
    }

    struct button_transition
    {
        nori::platform::mouse_button button;
        USHORT down;
        USHORT up;
    };

    constexpr button_transition transitions[]{
        {nori::platform::mouse_button::left, RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP},
        {nori::platform::mouse_button::right, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP},
        {nori::platform::mouse_button::middle, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP},
        {nori::platform::mouse_button::x1, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP},
        {nori::platform::mouse_button::x2, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP},
    };

    for (const button_transition& transition : transitions)
    {
        if ((mouse.usButtonFlags & transition.down) != 0)
        {
            nori::platform::handle_mouse_button(window, transition.button, true);
        }
        if ((mouse.usButtonFlags & transition.up) != 0)
        {
            nori::platform::handle_mouse_button(window, transition.button, false);
        }
    }
}
} // namespace

namespace nori::platform
{
bool register_raw_input()
{
    UINT count{};
    if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) != 0)
    {
        return false;
    }
    if (count != 0)
    {
        std::vector<RAWINPUTDEVICE> devices(count);
        if (GetRegisteredRawInputDevices(devices.data(), &count, sizeof(RAWINPUTDEVICE)) == static_cast<UINT>(-1))
        {
            return false;
        }
        for (const auto& device : devices)
        {
            if (device.usUsagePage == HID_USAGE_PAGE_GENERIC && (device.usUsage == HID_USAGE_GENERIC_KEYBOARD || device.usUsage == HID_USAGE_GENERIC_MOUSE))
            {
                return false;
            }
        }
    }
    return set_devices(0);
}

void unregister_raw_input()
{
    set_devices(RIDEV_REMOVE);
}

void handle_raw_input(const RAWINPUT& data, window_handle window)
{
    if (data.header.dwType == RIM_TYPEMOUSE)
    {
        decode_mouse(data.data.mouse, window);
    }
    else if (data.header.dwType == RIM_TYPEKEYBOARD)
    {
        const RAWKEYBOARD& keyboard{data.data.keyboard};
        const scan_code key{decode_scan_code(keyboard)};
        const bool down{(keyboard.Flags & RI_KEY_BREAK) == 0};
        if (key == scan_code::unknown || (key == scan_code::pause && !down))
        {
            return;
        }
        handle_key(window, key, down);
    }
}
} // namespace nori::platform
