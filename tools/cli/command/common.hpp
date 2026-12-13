#pragma once
#include <cstddef>
#include <initializer_list>
#include <string_view>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "../protocol.hpp"

namespace nori::cli::command
{
error_code to_error_code(resource::error_code code) noexcept;

bool has_valid_param_keys(const nlohmann::json& params, std::initializer_list<std::string_view> required, std::initializer_list<std::string_view> optional = {});
result<std::size_t> parse_position(const nlohmann::json& value);

result<resource::handle> create(resource::handle parent, const resource::path& target);
bool is_root_path(const resource::path& target);
} // namespace nori::cli::command
