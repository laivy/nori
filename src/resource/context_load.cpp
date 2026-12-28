#include <cassert>
#include <optional>
#include <ranges>
#include <shared_mutex>
#include <span>
#include <unordered_set>
#include <utility>
#include <vector>

#include "context.hpp"
#include "property.hpp"

namespace
{
struct subtree_entry
{
    nori::resource::detail::node_handle target;
    std::optional<nori::resource::loader::reader::cursor> cursor;
    std::optional<std::size_t> value_index;
    std::size_t first_child;
    std::size_t child_count;
};

std::unordered_set<nori::resource::detail::node_handle> collect_incomplete_nodes(const nori::resource::hierarchy& hier, nori::resource::detail::node_handle target)
{
    std::vector<nori::resource::detail::node_handle> materialized{target};
    for (std::size_t i{0}; i < materialized.size(); ++i)
    {
        materialized.append_range(hier.children_of(materialized[i]));
    }

    std::unordered_set<nori::resource::detail::node_handle> incomplete;
    for (const auto current : materialized | std::views::reverse)
    {
        if (!hier.is_value_loaded(current) || !hier.is_child_list_complete(current) || incomplete.contains(current))
        {
            incomplete.insert(current);
            if (const nori::resource::detail::node_handle parent{hier.parent_of(current)})
            {
                incomplete.insert(parent);
            }
        }
    }
    return incomplete;
}

nori::resource::result<void> fetch_subtree_entries(const nori::resource::hierarchy& hier, const std::unordered_set<nori::resource::detail::node_handle>& incomplete, std::vector<subtree_entry>& entries, std::vector<nori::resource::property::value_type>& values)
{
    for (std::size_t index{0}; index < entries.size(); ++index)
    {
        const subtree_entry e{entries[index]};
        if (!e.cursor)
        {
            continue;
        }

        if (!e.target || !hier.is_value_loaded(e.target))
        {
            auto value{e.cursor->value()};
            if (!value)
            {
                return std::unexpected{value.error()};
            }
            entries[index].value_index = values.size();
            values.push_back(std::move(*value));
        }

        entries[index].first_child = entries.size();
        if (e.target && hier.is_child_list_complete(e.target))
        {
            for (const auto child : hier.children_of(e.target))
            {
                if (incomplete.contains(child))
                {
                    const std::optional<nori::resource::loader::reader::cursor> cursor{e.cursor->find_child(hier.name_of(child))};
                    assert(cursor);
                    entries.push_back(subtree_entry{.target = child, .cursor = cursor});
                }
            }
        }
        else
        {
            for (const auto child : e.cursor->children())
            {
                const nori::resource::detail::node_handle existing{e.target ? hier.find_child(e.target, child.name()) : nori::resource::detail::node_handle{}};
                entries.push_back(subtree_entry{
                    .target = existing,
                    .cursor = !existing || incomplete.contains(existing) ? std::optional{child} : std::nullopt,
                });
            }
        }
        entries[index].child_count = entries.size() - entries[index].first_child;
    }
    return {};
}
} // namespace

namespace nori::resource
{
result<void> context::load(handle target)
{
    return load(hierarchy_of(target.hier), target.node);
}

result<void> context::unload(handle target)
{
    const handle root{root_of(target)};
    if (target != root && path_of(target).empty())
    {
        return std::unexpected{error_code::invalid_relationship};
    }
    if (files_.file_path_of(root).empty())
    {
        return std::unexpected{error_code::invalid_relationship};
    }
    if (target == root)
    {
        erase_document(target);
        return {};
    }

    hierarchy& hier{hierarchy_of(target.hier)};
    if (hier.has_unsaved_changes())
    {
        return std::unexpected{error_code::unsaved_changes};
    }
    hier.unload_value(target.node);
    hier.unload_children(target.node);
    return {};
}

result<loader::reader> context::open_reader(hierarchy& hier)
{
    loader* const source{hier.source()};
    if (!source)
    {
        return std::unexpected{error_code::invalid_relationship};
    }
    return source->open();
}

loader::reader::cursor context::cursor_for(loader::reader& reader, const hierarchy& hier, detail::node_handle target)
{
    detail::node_handle current{target};
    std::vector<detail::node_handle> chain;
    while (const detail::node_handle parent{hier.parent_of(current)})
    {
        chain.push_back(current);
        current = parent;
    }

    loader::reader::cursor cursor{reader.root()};
    for (const auto node : chain | std::views::reverse)
    {
        const std::optional<loader::reader::cursor> child{cursor.find_child(hier.name_of(node))};
        assert(child);
        cursor = *child;
    }
    return cursor;
}

loader::reader::cursor context::resolve_cursor(loader::reader& reader, const hierarchy& hier, detail::node_handle target)
{
    std::shared_lock lock{hier.lock_shared()};
    return cursor_for(reader, hier, target);
}

detail::node_handle context::attach_placeholder(hierarchy& hier, detail::node_handle parent, const loader::reader::cursor& child)
{
    if (const detail::node_handle existing{hier.find_child(parent, child.name())})
    {
        return existing;
    }
    const detail::node_handle node{hier.create_placeholder(child.name(), child.type())};
    const auto attached{hier.attach(parent, node)};
    assert(attached);
    return node;
}

result<void> context::ensure_fully_loaded(hierarchy& hier)
{
    return load(hier, hier.root());
}

result<void> context::load(hierarchy& hier, detail::node_handle target)
{
    {
        std::shared_lock lock{hier.lock_shared()};
        if (hier.is_fully_loaded())
        {
            return {};
        }
    }

    std::unique_lock lock{hier.lock_exclusive()};
    if (hier.is_fully_loaded())
    {
        return {};
    }

    if (const auto res{load_subtree(hier, target)}; !res)
    {
        return res;
    }
    if (target == hier.root())
    {
        hier.mark_fully_loaded();
    }
    return {};
}

result<void> context::load_subtree(hierarchy& hier, detail::node_handle target)
{
    const std::unordered_set<detail::node_handle> incomplete{collect_incomplete_nodes(hier, target)};
    if (!incomplete.contains(target))
    {
        return {};
    }

    auto reader{open_reader(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }

    std::vector<subtree_entry> entries{subtree_entry{
        .target = target,
        .cursor = cursor_for(*reader, hier, target),
    }};
    std::vector<property::value_type> values;
    if (const auto res{fetch_subtree_entries(hier, incomplete, entries, values)}; !res)
    {
        return res;
    }

    std::vector<detail::node_handle> ordered;
    for (auto& e : entries)
    {
        assert(e.target);
        if (!e.cursor)
        {
            continue;
        }

        if (e.value_index)
        {
            hier.set(e.target, std::move(values[*e.value_index]));
        }
        if (hier.is_child_list_complete(e.target))
        {
            continue;
        }

        const std::span<subtree_entry> children{std::span{entries}.subspan(e.first_child, e.child_count)};
        ordered.clear();
        ordered.reserve(children.size());
        if (!children.empty())
        {
            hier.reserve_children(e.target, children.size());
        }
        for (auto& child : children)
        {
            if (!child.target)
            {
                child.target = attach_placeholder(hier, e.target, *child.cursor);
            }
            ordered.push_back(child.target);
        }
        hier.complete_children(e.target, ordered);
    }
    return {};
}

result<void> context::load_value(hierarchy& hier, detail::node_handle target)
{
    {
        std::shared_lock lock{hier.lock_shared()};
        if (hier.is_value_loaded(target))
        {
            return {};
        }
    }

    auto reader{open_reader(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }

    const loader::reader::cursor cursor{resolve_cursor(*reader, hier, target)};
    auto value{cursor.value()};
    if (!value)
    {
        return std::unexpected{value.error()};
    }

    std::unique_lock lock{hier.lock_exclusive()};
    if (!hier.is_value_loaded(target))
    {
        hier.set(target, std::move(*value));
    }
    return {};
}

result<void> context::load_child_list(hierarchy& hier, detail::node_handle target)
{
    {
        std::shared_lock lock{hier.lock_shared()};
        if (hier.is_child_list_complete(target))
        {
            return {};
        }
    }

    auto reader{open_reader(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }

    const loader::reader::cursor cursor{resolve_cursor(*reader, hier, target)};
    const std::vector<loader::reader::cursor> children{cursor.children()};

    std::unique_lock lock{hier.lock_exclusive()};
    if (hier.is_child_list_complete(target))
    {
        return {};
    }

    std::vector<detail::node_handle> ordered;
    ordered.reserve(children.size());
    for (const auto child : children)
    {
        ordered.push_back(attach_placeholder(hier, target, child));
    }
    hier.complete_children(target, ordered);
    return {};
}
} // namespace nori::resource
