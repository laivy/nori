#pragma once
#include <nori/platform/error_code.hpp>

namespace nori::platform
{
bool has_console();
result<void> enable_console_input();
void disable_console_input();

result<void> enable_shutdown_events();
void disable_shutdown_events();
} // namespace nori::platform
