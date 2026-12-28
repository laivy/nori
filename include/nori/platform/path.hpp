#pragma once
#include <filesystem>
#include <string_view>

#include <nori/platform/error_code.hpp>

namespace nori::platform
{
result<std::filesystem::path> executable_path();
result<std::filesystem::path> user_data_directory(std::string_view app_name);
result<std::filesystem::path> user_config_directory(std::string_view app_name);
result<std::filesystem::path> cache_directory(std::string_view app_name);
} // namespace nori::platform
