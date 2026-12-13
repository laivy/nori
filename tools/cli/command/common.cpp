#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>

#include <nori/resource.hpp>

#include "common.hpp"

namespace nori::cli::command
{
error_code to_error_code(resource::error_code code) noexcept
{
    switch (code)
    {
    case resource::error_code::not_found:
    {
        return error_code::not_found;
    }
    case resource::error_code::invalid_path:
    {
        return error_code::invalid_argument;
    }
    case resource::error_code::type_mismatch:
    {
        return error_code::type_mismatch;
    }
    case resource::error_code::io_failure:
    {
        return error_code::io_error;
    }
    case resource::error_code::invalid_format:
    {
        return error_code::invalid_format;
    }
    case resource::error_code::name_conflict:
    {
        return error_code::already_exists;
    }
    case resource::error_code::invalid_relationship:
    {
        return error_code::invalid_argument;
    }
    case resource::error_code::unsaved_changes:
    {
        return error_code::invalid_argument;
    }
    default:
        std::unreachable();
    }
}

bool has_valid_param_keys(const nlohmann::json& params, std::initializer_list<std::string_view> required, std::initializer_list<std::string_view> optional)
{
    for (const std::string_view name : required)
    {
        if (!params.contains(name))
        {
            return false;
        }
    }

    for (const auto& [name, _] : params.items())
    {
        if (!std::ranges::contains(required, name) && !std::ranges::contains(optional, name))
        {
            return false;
        }
    }
    return true;
}

result<std::size_t> parse_position(const nlohmann::json& value)
{
    if (value.is_number_unsigned())
    {
        const auto parsed{value.get<std::uint64_t>()};
        if (std::in_range<std::size_t>(parsed))
        {
            return static_cast<std::size_t>(parsed);
        }
    }
    else if (value.is_number_integer())
    {
        const auto parsed{value.get<std::int64_t>()};
        if (std::in_range<std::size_t>(parsed))
        {
            return static_cast<std::size_t>(parsed);
        }
    }
    return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
}

result<resource::handle> create(resource::handle parent, const resource::path& target)
{
    if (target.has_file_path())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    resource::handle current{parent};
    for (const std::string_view name : resource::subpath_iterator{target})
    {
        if (const auto res{resource::find(current, name)})
        {
            current = *res;
            continue;
        }
        else if (res.error() != resource::error_code::not_found)
        {
            return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
        }

        const resource::result<resource::handle> res{resource::create(current, name, resource::empty)};
        if (!res)
        {
            return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
        }
        current = *res;
    }
    return current;
}

bool is_root_path(const resource::path& target)
{
    if (!target.has_file_path())
    {
        return false;
    }
    std::size_t depth{0};
    for (const std::string_view component : resource::subpath_iterator{target})
    {
        if (component == ".")
        {
            continue;
        }
        if (component == "..")
        {
            if (depth == 0)
            {
                return false;
            }
            --depth;
            continue;
        }
        ++depth;
    }
    return depth == 0;
}
} // namespace nori::cli::command
