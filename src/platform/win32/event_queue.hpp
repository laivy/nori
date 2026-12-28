#pragma once
#include <nori/platform/event.hpp>

namespace nori::platform
{
void enqueue_event(event value);
void discard_window_events(window_handle window);
bool has_console_events();
void collect_console_events(std::vector<event>& out);
} // namespace nori::platform
