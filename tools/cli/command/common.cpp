#include <algorithm>
#include <cstdint>
#include <filesystem>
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

result<void> prepare_edit(resource::handle target)
{
    if (const auto res{resource::load(resource::root_of(target))}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    return {};
}

result<resource::handle> create(const resource::path& target)
{
    if (!target.has_file_path())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    if (const auto res{resource::find(target)})
    {
        if (const auto edit_res{prepare_edit(*res)}; !edit_res)
        {
            return std::unexpected{edit_res.error()};
        }
        return *res;
    }
    else if (res.error() != resource::error_code::not_found)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }

    resource::handle document{};
    const resource::path file_path{target.file_path()};
    if (const auto res{resource::find(file_path)})
    {
        document = *res;
    }
    else if (res.error() == resource::error_code::not_found)
    {
        const resource::handle created{resource::create_root()};
        document = created;
    }
    else
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }

    if (const auto res{prepare_edit(document)}; !res)
    {
        return std::unexpected{res.error()};
    }
    resource::handle current{document};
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

        const resource::handle created{resource::create(current, name, resource::empty)};
        if (!created)
        {
            return std::unexpected{nori::cli::error{.code = error_code::already_exists}};
        }
        current = created;
    }
    return current;
}

result<resource::handle> create(resource::handle parent, const resource::path& target)
{
    if (target.has_file_path())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    if (const auto res{prepare_edit(parent)}; !res)
    {
        return std::unexpected{res.error()};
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

        const resource::handle created{resource::create(current, name, resource::empty)};
        if (!created)
        {
            return std::unexpected{nori::cli::error{.code = error_code::already_exists}};
        }
        current = created;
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

result<void> save(resource::handle target, std::filesystem::path file_path)
{
    const resource::handle root{resource::root_of(target)};
    const resource::path current_path{resource::path_of(root)};
    if (!current_path.empty())
    {
        if (const auto res{resource::save(root)}; !res)
        {
            return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
        }
        return {};
    }

    if (file_path.has_parent_path())
    {
        std::error_code error;
        std::filesystem::create_directories(file_path.parent_path(), error);
        if (error)
        {
            return std::unexpected{nori::cli::error{.code = error_code::io_error}};
        }
    }
    if (const auto res{resource::save_as(root, file_path)}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    return {};
}
} // namespace nori::cli::command
