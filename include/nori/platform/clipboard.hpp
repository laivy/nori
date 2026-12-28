#pragma once
#include <string>
#include <string_view>

#include <nori/platform/error_code.hpp>

namespace nori::platform
{
result<std::string> clipboard_text();
result<void> set_clipboard_text(std::string_view text);
} // namespace nori::platform
