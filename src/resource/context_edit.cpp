#include <cassert>
#include <ranges>
#include <shared_mutex>
#include <utility>
#include <vector>

#include "context.hpp"
#include "property.hpp"

namespace nori::resource
{
result<handle> context::create(handle parent, property prop)
{
    hierarchy& hier{hierarchy_of(parent.hier)};
    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return std::unexpected{res.error()};
    }

    const detail::node_handle node{hier.create(std::move(prop))};
    if (const auto res{hier.attach(parent.node, node)}; !res)
    {
        hier.remove(node);
        return std::unexpected{res.error()};
    }
    hier.mark_modified();
    return handle{parent.hier, node};
}

result<handle> context::copy(handle source, handle destination)
{
    if (source.hier == destination.hier)
    {
        if (parent_of(source) == destination)
        {
            return source;
        }
        for (handle current{destination}; current; current = parent_of(current))
        {
            if (current == source)
            {
                return std::unexpected{error_code::invalid_relationship};
            }
        }
    }
    else
    {
        if (const auto res{load(hierarchy_of(source.hier), source.node)}; !res)
        {
            return std::unexpected{res.error()};
        }
    }

    hierarchy& dst_hier{hierarchy_of(destination.hier)};
    if (const auto res{ensure_fully_loaded(dst_hier)}; !res)
    {
        return std::unexpected{res.error()};
    }

    const handle copied{copy_subtree(source, destination)};
    dst_hier.mark_modified();
    return copied;
}

result<handle> context::move(handle source, handle destination)
{
    if (source.hier == destination.hier)
    {
        hierarchy& hier{hierarchy_of(destination.hier)};
        if (hier.parent_of(source.node) == destination.node)
        {
            return source;
        }
        for (detail::node_handle current{destination.node}; current; current = hier.parent_of(current))
        {
            if (current == source.node)
            {
                return std::unexpected{error_code::invalid_relationship};
            }
        }
        if (const detail::node_handle existing{hier.find_child(destination.node, hier.name_of(source.node))})
        {
            for (detail::node_handle current{source.node}; current; current = hier.parent_of(current))
            {
                if (current == existing)
                {
                    return std::unexpected{error_code::invalid_relationship};
                }
            }
        }
        if (const auto res{ensure_fully_loaded(hier)}; !res)
        {
            return std::unexpected{res.error()};
        }
        const handle moved{move_subtree(source, destination)};
        hier.mark_modified();
        return moved;
    }

    hierarchy& src_hier{hierarchy_of(source.hier)};
    hierarchy& dst_hier{hierarchy_of(destination.hier)};
    assert(source.node != src_hier.root());
    if (const auto res{ensure_fully_loaded(src_hier)}; !res)
    {
        return std::unexpected{res.error()};
    }
    if (const auto res{ensure_fully_loaded(dst_hier)}; !res)
    {
        return std::unexpected{res.error()};
    }

    const handle copied{copy_subtree(source, destination)};
    dst_hier.mark_modified();
    src_hier.remove(source.node);
    src_hier.mark_modified();
    return copied;
}

result<void> context::remove(handle target)
{
    hierarchy& hier{hierarchy_of(target.hier)};
    if (target.node == hier.root())
    {
        erase_document(target);
        return {};
    }

    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return res;
    }
    hier.remove(target.node);
    hier.mark_modified();
    return {};
}

result<void> context::reorder(handle target, std::size_t position)
{
    hierarchy& hier{hierarchy_of(target.hier)};
    if (!hier.parent_of(target.node))
    {
        return std::unexpected{error_code::invalid_relationship};
    }
    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return res;
    }
    return hier.reorder(target.node, position);
}

result<void> context::rename(handle target, std::string_view name)
{
    hierarchy& hier{hierarchy_of(target.hier)};
    if (hier.name_of(target.node) == name)
    {
        return {};
    }
    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return res;
    }
    return hier.rename(target.node, name);
}

handle context::copy_subtree(handle source, handle destination)
{
    struct entry
    {
        std::size_t parent;
        detail::node_handle source;
        property prop;
        detail::node_handle destination;
    };

    std::vector<entry> entries;
    {
        const hierarchy& src_hier{hierarchy_of(source.hier)};
        std::shared_lock lock{src_hier.lock_shared()};
        entries.push_back(entry{.source = source.node});
        for (std::size_t i{0}; i < entries.size(); ++i)
        {
            const detail::node_handle source_node{entries[i].source};
            entries[i].prop.name = src_hier.name_of(source_node);
            entries[i].prop.value = src_hier.value_of(source_node);
            for (const auto child : src_hier.children_of(source_node))
            {
                entries.push_back(entry{.parent = i, .source = child});
            }
        }
    }

    hierarchy& dst_hier{hierarchy_of(destination.hier)};
    for (auto&& [i, e] : entries | std::views::enumerate)
    {
        const detail::node_handle parent{i == 0 ? destination.node : entries[e.parent].destination};
        if (!parent)
        {
            continue;
        }
        e.destination = dst_hier.find_child(parent, e.prop.name);
    }

    for (auto&& [i, e] : entries | std::views::enumerate)
    {
        if (e.destination)
        {
            dst_hier.set(e.destination, std::move(e.prop.value));
            continue;
        }
        const detail::node_handle parent{i == 0 ? destination.node : entries[e.parent].destination};
        e.destination = dst_hier.create(std::move(e.prop));
        const auto res{dst_hier.attach(parent, e.destination)};
        assert(res);
    }
    return dst_hier.identity_of(entries.front().destination);
}

handle context::move_subtree(handle source, handle destination)
{
    struct entry
    {
        detail::node_handle parent;
        detail::node_handle source;
        detail::node_handle destination;
    };

    hierarchy& hier{hierarchy_of(destination.hier)};
    std::vector<entry> entries;
    entries.push_back(entry{destination.node, source.node});
    for (std::size_t i{0}; i < entries.size(); ++i)
    {
        const auto [parent, src, _]{entries[i]};
        const detail::node_handle existing{hier.find_child(parent, hier.name_of(src))};
        entries[i].destination = existing;
        if (existing)
        {
            for (const auto child : hier.children_of(src))
            {
                entries.push_back(entry{existing, child});
            }
        }
    }

    for (const auto& e : entries)
    {
        if (e.destination)
        {
            hier.set(e.destination, std::move(hier.value_of(e.source)));
        }
        else
        {
            const auto res{hier.attach(e.parent, e.source)};
            assert(res);
        }
    }

    for (const auto& e : entries | std::views::reverse)
    {
        if (e.destination)
        {
            hier.remove(e.source);
        }
    }
    const detail::node_handle merged{entries.front().destination};
    return merged ? hier.identity_of(merged) : source;
}
} // namespace nori::resource
