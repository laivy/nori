#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "command.hpp"
#include "common.hpp"
#include "property.hpp"
#include "session.hpp"

namespace
{
std::string child_path(std::string_view parent, std::string_view name)
{
    if (parent == "/")
    {
        return std::format("/{}", name);
    }
    return std::format("{}/{}", parent, name);
}

std::unordered_map<std::string, nori::resource::handle> index_children(std::span<const nori::resource::handle> children)
{
    std::unordered_map<std::string, nori::resource::handle> index;
    index.reserve(children.size());
    for (const nori::resource::handle child : children)
    {
        index.emplace(nori::resource::name_of(child), child);
    }
    return index;
}

nori::cli::result<void> append_replace(nlohmann::ordered_json& changes, std::string_view path, nori::resource::handle before, nori::resource::handle after)
{
    auto lhs{nori::cli::command::to_json(before)};
    if (!lhs)
    {
        return std::unexpected{lhs.error()};
    }
    auto rhs{nori::cli::command::to_json(after)};
    if (!rhs)
    {
        return std::unexpected{rhs.error()};
    }
    changes.push_back(nlohmann::ordered_json{
        {"op", "replace"},
        {"path", path},
        {"before", std::move(*lhs)},
        {"after", std::move(*rhs)}
    });
    return {};
}

nori::cli::result<void> append_subtree(nlohmann::ordered_json& changes, nori::resource::handle handle, std::string path, std::string_view operation, std::string_view snapshot_name)
{
    auto snapshot{nori::cli::command::to_json(handle)};
    if (!snapshot)
    {
        return std::unexpected{snapshot.error()};
    }
    nlohmann::ordered_json change{{"op", operation}, {"path", path}};
    change[std::string{snapshot_name}] = std::move(*snapshot);
    changes.push_back(std::move(change));
    const auto children{nori::resource::children_of(handle)};
    if (!children)
    {
        return std::unexpected{nori::cli::error{.code = nori::cli::command::to_error_code(children.error())}};
    }
    for (const nori::resource::handle child : *children)
    {
        if (const auto res{append_subtree(changes, child, child_path(path, nori::resource::name_of(child)), operation, snapshot_name)}; !res)
        {
            return res;
        }
    }
    return {};
}

template <typename Read>
nori::cli::result<bool> compare_values(nori::resource::handle before, nori::resource::handle after, Read read)
{
    const auto lhs{read(before)};
    if (!lhs)
    {
        return std::unexpected{lhs.error()};
    }
    const auto rhs{read(after)};
    if (!rhs)
    {
        return std::unexpected{rhs.error()};
    }
    return *lhs == *rhs;
}

nori::cli::result<bool> is_same_value(nori::resource::handle before, nori::resource::handle after)
{
    const nori::resource::property_type type{nori::resource::type_of(before)};
    if (type != nori::resource::type_of(after))
    {
        return false;
    }
    if (type == nori::resource::property_type::binary)
    {
        return compare_values(before, after, nori::cli::command::read_property<nori::resource::binary_view>);
    }
    if (type == nori::resource::property_type::image)
    {
        return compare_values(before, after, nori::cli::command::read_property<nori::resource::image_view>);
    }
    if (type == nori::resource::property_type::audio)
    {
        return compare_values(before, after, nori::cli::command::read_property<nori::resource::audio_view>);
    }
    return compare_values(before, after, nori::cli::command::to_json);
}

void append_reorders(nlohmann::ordered_json& changes, std::span<const nori::resource::handle> before_children, std::span<const nori::resource::handle> after_children, std::string_view path)
{
    std::unordered_map<std::string, std::size_t> after_position;
    after_position.reserve(after_children.size());
    for (const auto [i, child] : std::views::enumerate(after_children))
    {
        after_position.emplace(nori::resource::name_of(child), static_cast<std::size_t>(i));
    }

    struct matched_child
    {
        std::string name;
        std::size_t before;
        std::size_t after;
    };

    std::vector<matched_child> matches;
    matches.reserve(before_children.size());
    for (const auto [i, child] : std::views::enumerate(before_children))
    {
        std::string name{nori::resource::name_of(child)};
        if (const auto it{after_position.find(name)}; it != after_position.end())
        {
            matches.push_back({std::move(name), static_cast<std::size_t>(i), it->second});
        }
    }

    const std::size_t count{matches.size()};
    std::vector<std::size_t> lengths(count, 1);
    std::vector<std::size_t> predecessors(count, count);
    std::size_t best{0};
    for (std::size_t i{0}; i < count; ++i)
    {
        for (std::size_t j{0}; j < i; ++j)
        {
            if (matches[j].after < matches[i].after && lengths[j] + 1 > lengths[i])
            {
                lengths[i] = lengths[j] + 1;
                predecessors[i] = j;
            }
        }
        if (lengths[i] > lengths[best])
        {
            best = i;
        }
    }

    std::vector<bool> ordered(count, false);
    for (std::size_t i{best}; i < count; i = predecessors[i])
    {
        ordered[i] = true;
    }

    for (std::size_t i{0}; i < count; ++i)
    {
        const matched_child& child{matches[i]};
        if (!ordered[i] && child.before != child.after)
        {
            changes.push_back(nlohmann::ordered_json{
                {"op", "reorder"},
                {"path", child_path(path, child.name)},
                {"before", child.before},
                {"after", child.after}
            });
        }
    }
}

nori::cli::result<void> append_changes(nlohmann::ordered_json& changes, nori::resource::handle before, nori::resource::handle after, std::string_view path)
{
    const bool before_document{before == nori::resource::root_of(before)};
    const bool after_document{after == nori::resource::root_of(after)};
    bool changed{before_document != after_document};
    if (!before_document && !after_document)
    {
        const auto same{is_same_value(before, after)};
        if (!same)
        {
            return std::unexpected{same.error()};
        }
        changed = !*same;
    }
    if (changed)
    {
        if (const auto res{append_replace(changes, path, before, after)}; !res)
        {
            return res;
        }
    }

    const auto before_children{nori::resource::children_of(before)};
    if (!before_children)
    {
        return std::unexpected{nori::cli::error{.code = nori::cli::command::to_error_code(before_children.error())}};
    }
    const auto after_children{nori::resource::children_of(after)};
    if (!after_children)
    {
        return std::unexpected{nori::cli::error{.code = nori::cli::command::to_error_code(after_children.error())}};
    }
    const std::unordered_map<std::string, nori::resource::handle> before_index{index_children(*before_children)};
    const std::unordered_map<std::string, nori::resource::handle> after_index{index_children(*after_children)};

    for (const nori::resource::handle before_child : *before_children)
    {
        const std::string name{nori::resource::name_of(before_child)};
        const std::string current_path{child_path(path, name)};
        if (const auto it{after_index.find(name)}; it != after_index.end())
        {
            if (const auto res{append_changes(changes, before_child, it->second, current_path)}; !res)
            {
                return res;
            }
        }
        else
        {
            if (const auto res{append_subtree(changes, before_child, current_path, "remove", "before")}; !res)
            {
                return res;
            }
        }
    }
    for (const nori::resource::handle after_child : *after_children)
    {
        const std::string name{nori::resource::name_of(after_child)};
        if (!before_index.contains(name))
        {
            if (const auto res{append_subtree(changes, after_child, child_path(path, name), "add", "after")}; !res)
            {
                return res;
            }
        }
    }
    append_reorders(changes, *before_children, *after_children, path);
    return {};
}
} // namespace

namespace nori::cli::command
{
std::optional<diff_args> parse_diff_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"before", "after"}))
    {
        return std::nullopt;
    }
    if (!params.at("before").is_string() || !params.at("after").is_string())
    {
        return std::nullopt;
    }
    return diff_args{
        resource::path{params.at("before").get_ref<const std::string&>()},
        resource::path{params.at("after").get_ref<const std::string&>()}
    };
}

result<nlohmann::ordered_json> diff(session& sess, const diff_args& args)
{
    const auto before{sess.find(args.before)};
    if (!before)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(before.error())}};
    }
    const auto after{sess.find(args.after)};
    if (!after)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(after.error())}};
    }
    const bool before_document{*before == resource::root_of(*before)};
    const bool after_document{*after == resource::root_of(*after)};
    if (before_document != after_document)
    {
        return std::unexpected{nori::cli::error{.code = error_code::type_mismatch}};
    }

    nlohmann::ordered_json changes(nlohmann::ordered_json::array());
    if (const auto res{append_changes(changes, *before, *after, "/")}; !res)
    {
        return std::unexpected{res.error()};
    }
    return changes;
}
} // namespace nori::cli::command
