#include <algorithm>
#include <cassert>
#include <filesystem>
#include <optional>
#include <ranges>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nori/core/encoding.hpp>

#include "context.hpp"

namespace nori::resource
{
std::string context::name_of(handle target) const
{
    const hierarchy& hier{hierarchy_of(target.hier)};
    std::shared_lock lock{hier.lock_shared()};
    return std::string{hier.name_of(target.node)};
}

path context::path_of(handle target) const
{
    const hierarchy& hier{hierarchy_of(target.hier)};
    std::shared_lock lock{hier.lock_shared()};

    const handle root{hier.identity_of(hier.root())};
    if (target == root)
    {
        const std::filesystem::path file_path{files_.file_path_of(root)};
        return file_path.empty() ? path{} : path{file_path};
    }

    std::vector<std::string_view> names;
    for (detail::node_handle current{target.node}; current != root.node; current = hier.parent_of(current))
    {
        if (!current)
        {
            return {};
        }
        names.push_back(hier.name_of(current));
    }

    std::string subpath;
    for (const std::string_view name : names | std::views::reverse)
    {
        if (!subpath.empty())
        {
            subpath.push_back(path::separator);
        }
        subpath.append(name);
    }
    const std::filesystem::path file_path{files_.file_path_of(root)};
    if (file_path.empty())
    {
        return path{std::move(subpath)};
    }
    return path{file_path} / path{std::move(subpath)};
}

property_type context::type_of(handle target) const
{
    const hierarchy& hier{hierarchy_of(target.hier)};
    std::shared_lock lock{hier.lock_shared()};
    return hier.type_of(target.node);
}

result<path> context::absolute_path_of(const path& target) const
{
    const auto abs_file_path{files_.absolute(target.file_path())};
    if (!abs_file_path)
    {
        return std::unexpected{abs_file_path.error()};
    }

    std::string value{core::path_to_utf8(*abs_file_path)};
    const std::string_view input{target.string_view()};
    if (const std::size_t pos{input.find(path::subpath_delimiter)}; pos != std::string_view::npos)
    {
        value.append(input.substr(pos));
    }

    return path{std::move(value)};
}

result<handle> context::find(const path& target)
{
    const auto abs_file_path{files_.absolute(target.file_path())};
    if (!abs_file_path)
    {
        return std::unexpected{abs_file_path.error()};
    }

    if (const handle root{files_.find(*abs_file_path)})
    {
        return find(root, path{target.subpath()});
    }

    const handle root{create_root()};
    hierarchy& hier{hierarchy_of(root.hier)};
    hier.set_source(*abs_file_path);
    if (const auto res{hier.source()->open()}; !res)
    {
        erase_document(root);
        return std::unexpected{res.error()};
    }
    hier.unload_children(root.node);

    const auto found{find(root, path{target.subpath()})};
    if (!found)
    {
        erase_document(root);
        return std::unexpected{found.error()};
    }

    const handle bound_root{files_.bind(root, *abs_file_path)};
    if (root != bound_root)
    {
        erase_document(root);
        return find(bound_root, path{target.subpath()});
    }
    return found;
}

result<handle> context::find(handle parent, const path& subpath)
{
    if (subpath.has_file_path())
    {
        return std::unexpected{error_code::invalid_path};
    }

    hierarchy& hier{hierarchy_of(parent.hier)};
    std::optional<loader::reader> reader;
    std::optional<loader::reader::cursor> cursor;
    for (const auto name : subpath_iterator{subpath})
    {
        if (name == ".")
        {
            continue;
        }
        if (name == "..")
        {
            std::shared_lock lock{hier.lock_shared()};
            const detail::node_handle ancestor{hier.parent_of(parent.node)};
            if (!ancestor)
            {
                return std::unexpected{error_code::invalid_path};
            }
            parent = hier.identity_of(ancestor);
            cursor.reset();
            continue;
        }
        if (!is_valid_property_name(name))
        {
            return std::unexpected{error_code::invalid_path};
        }
        {
            std::shared_lock lock{hier.lock_shared()};
            if (const detail::node_handle child{hier.find_child(parent.node, name)})
            {
                parent = hier.identity_of(child);
                cursor.reset();
                continue;
            }
            if (hier.is_child_list_complete(parent.node))
            {
                return std::unexpected{error_code::not_found};
            }
        }

        if (!reader)
        {
            auto res{open_reader(hier)};
            if (!res)
            {
                return std::unexpected{res.error()};
            }
            reader.emplace(std::move(*res));
        }
        if (!cursor)
        {
            cursor = resolve_cursor(*reader, hier, parent.node);
        }
        cursor = cursor->find_child(name);
        if (!cursor)
        {
            return std::unexpected{error_code::not_found};
        }

        std::unique_lock lock{hier.lock_exclusive()};
        parent = hier.identity_of(attach_placeholder(hier, parent.node, *cursor));
    }
    return parent;
}

handle context::root_of(handle target) const
{
    const hierarchy& hier{hierarchy_of(target.hier)};
    std::shared_lock lock{hier.lock_shared()};
    return hier.identity_of(hier.root());
}

handle context::parent_of(handle target) const
{
    const hierarchy& hier{hierarchy_of(target.hier)};
    std::shared_lock lock{hier.lock_shared()};
    return hier.identity_of(hier.parent_of(target.node));
}

result<std::vector<handle>> context::children_of(handle target)
{
    hierarchy& hier{hierarchy_of(target.hier)};
    if (const auto res{load_child_list(hier, target.node)}; !res)
    {
        return std::unexpected{res.error()};
    }

    std::shared_lock lock{hier.lock_shared()};
    const std::span<const detail::node_handle> children{hier.children_of(target.node)};
    std::vector<handle> handles;
    handles.reserve(children.size());
    for (const detail::node_handle child : children)
    {
        handles.push_back(hier.identity_of(child));
    }
    return handles;
}

result<std::size_t> context::position_of(handle target)
{
    hierarchy& hier{hierarchy_of(target.hier)};
    detail::node_handle parent{};
    {
        std::shared_lock lock{hier.lock_shared()};
        parent = hier.parent_of(target.node);
    }
    if (!parent)
    {
        return std::unexpected{error_code::invalid_relationship};
    }
    if (const auto res{load_child_list(hier, parent)}; !res)
    {
        return std::unexpected{res.error()};
    }
    std::shared_lock lock{hier.lock_shared()};
    const std::span<const detail::node_handle> siblings{hier.children_of(parent)};
    const auto it{std::ranges::find(siblings, target.node)};
    assert(it != siblings.end());
    return static_cast<std::size_t>(it - siblings.begin());
}
} // namespace nori::resource
