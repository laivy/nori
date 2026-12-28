#pragma once
#include <cstdint>
#include <string>

#include <nori/math/integer_vector.hpp>
#include <nori/platform/handle.hpp>
#include <nori/platform/input.hpp>

namespace nori::platform
{
std::string key_name(scan_code key);

window_handle keyboard_focus();
bool is_key_down(scan_code key);

void start_text_input(window_handle window);
void stop_text_input(window_handle window);
void set_text_input_area(window_handle window, math::ivec2 position, math::uvec2 size, std::int32_t cursor_offset = 0);
} // namespace nori::platform
