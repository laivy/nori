#pragma once
#include <Windows.h>

#include <nori/platform/handle.hpp>

namespace nori::platform
{
bool register_raw_input();
void unregister_raw_input();
void handle_raw_input(const RAWINPUT& data, window_handle window);
} // namespace nori::platform
