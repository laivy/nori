#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace nori::core
{
std::filesystem::path utf8_to_path(std::string_view text);
std::string path_to_utf8(const std::filesystem::path& path);
} // namespace nori::core
