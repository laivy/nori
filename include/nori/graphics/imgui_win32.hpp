#pragma once
#include <Windows.h>

namespace nori::graphics::imgui
{
bool initialize(HWND hwnd);
bool process_window_message(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param);
} // namespace nori::graphics::imgui
