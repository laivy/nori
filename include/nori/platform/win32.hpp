#pragma once
#include <Windows.h>

#include <nori/platform/error_code.hpp>
#include <nori/platform/handle.hpp>

namespace nori::platform
{
HWND native_window_handle(window_handle window);

result<void> create_console();
result<void> attach_console();
result<void> detach_console();
} // namespace nori::platform
