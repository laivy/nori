#pragma once
#include <expected>

namespace nori::platform
{
enum class error_code
{
    window_creation_failed,
    window_update_failed,
    raw_input_unavailable,
    cursor_update_failed,
    event_wait_failed,
    event_wake_failed,
    console_unavailable,
    console_in_use,
    shutdown_handler_failed,
    executable_path_failed,
    clipboard_unavailable,
    clipboard_read_failed,
    clipboard_write_failed,
    invalid_clipboard_text,
    user_directory_unavailable,
    display_query_failed,
    invalid_image,
    invalid_cursor_hotspot,
    invalid_window_size_limits
};

template <typename T>
using result = std::expected<T, error_code>;
} // namespace nori::platform
