#include <algorithm>
#include <cassert>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nori/core/encoding.hpp>

#include "codec/writer.hpp"
#include "context.hpp"
#include "property.hpp"

namespace
{
nori::resource::result<void> serialize(const std::filesystem::path& file_path, const nori::resource::hierarchy& hier, nori::resource::detail::node_handle root)
{
    struct task
    {
        nori::resource::detail::node_handle target;
        std::uint32_t depth;
    };

    std::vector<task> tasks;
    for (const auto child : hier.children_of(root) | std::views::reverse)
    {
        tasks.emplace_back(child, 0);
    }

    nori::resource::codec::writer writer{file_path};
    while (!tasks.empty())
    {
        const auto [target, depth]{tasks.back()};
        tasks.pop_back();
        if (const auto res{writer.append(hier.name_of(target), hier.value_of(target), depth)}; !res)
        {
            return res;
        }
        for (const auto child : hier.children_of(target) | std::views::reverse)
        {
            tasks.emplace_back(child, depth + 1);
        }
    }
    return writer.finish();
}

nori::resource::result<nori::resource::loader::reader> reader_of(nori::resource::hierarchy& hier)
{
    nori::resource::loader* const source{hier.source()};
    if (!source)
    {
        return std::unexpected{nori::resource::error_code::invalid_relationship};
    }
    return source->open();
}

nori::resource::loader::reader::cursor cursor_for(nori::resource::loader::reader& reader, const nori::resource::hierarchy& hier, nori::resource::detail::node_handle target)
{
    nori::resource::detail::node_handle current{target};
    std::vector<nori::resource::detail::node_handle> chain;
    while (const nori::resource::detail::node_handle parent{hier.parent_of(current)})
    {
        chain.push_back(current);
        current = parent;
    }

    nori::resource::loader::reader::cursor cursor{reader.root()};
    for (const auto node : chain | std::views::reverse)
    {
        const std::optional<nori::resource::loader::reader::cursor> child{cursor.find_child(hier.name_of(node))};
        assert(child);
        cursor = *child;
    }
    return cursor;
}
} // namespace

namespace nori::resource
{
context::context(std::filesystem::path root_path) :
    files_{std::move(root_path)}
{
}

handle context::create_root()
{
    std::lock_guard lock{hierarchies_mutex_};

    const detail::hierarchy_handle hid{hierarchies_.emplace()};
    hierarchy& hier{hierarchies_.at(hid)};
    hier.set_identity(hid);

    property prop{.value = empty_t{}};
    const detail::node_handle node{hier.create(std::move(prop))};
    hier.set_root(node);

    return handle{hid, node};
}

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
    if (!value.ends_with(path::extension) || value.contains(path::subpath_delimiter))
    {
        return std::unexpected{error_code::invalid_path};
    }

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
            auto res{reader_of(hier)};
            if (!res)
            {
                return std::unexpected{res.error()};
            }
            reader.emplace(std::move(*res));
        }
        if (!cursor)
        {
            std::shared_lock lock{hier.lock_shared()};
            cursor = cursor_for(*reader, hier, parent.node);
        }
        cursor = cursor->find_child(name);
        if (!cursor)
        {
            return std::unexpected{error_code::not_found};
        }

        std::unique_lock lock{hier.lock_exclusive()};
        if (const detail::node_handle existing{hier.find_child(parent.node, name)})
        {
            parent = hier.identity_of(existing);
            continue;
        }
        const detail::node_handle child_node{hier.create_placeholder(cursor->name(), cursor->type())};
        const auto attached{hier.attach(parent.node, child_node)};
        assert(attached);
        parent = hier.identity_of(child_node);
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

result<void> context::save(handle target)
{
    const std::filesystem::path file_path{files_.file_path_of(target)};
    if (file_path.empty())
    {
        return std::unexpected{error_code::invalid_relationship};
    }

    hierarchy& hier{hierarchy_of(target.hier)};
    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return res;
    }
    if (const auto res{serialize(file_path, hier, target.node)}; !res)
    {
        return res;
    }
    hier.set_source(file_path);
    return {};
}

result<void> context::save_as(handle target, const std::filesystem::path& file_path)
{
    if (target != root_of(target))
    {
        return std::unexpected{error_code::invalid_relationship};
    }

    const auto abs_file_path{files_.absolute(file_path)};
    if (!abs_file_path)
    {
        return std::unexpected{abs_file_path.error()};
    }

    if (const handle conflict{files_.find(*abs_file_path)}; conflict && conflict != target)
    {
        return std::unexpected{error_code::name_conflict};
    }

    hierarchy& hier{hierarchy_of(target.hier)};
    if (const auto res{ensure_fully_loaded(hier)}; !res)
    {
        return res;
    }

    if (const auto res{serialize(*abs_file_path, hier, target.node)}; !res)
    {
        return res;
    }
    if (files_.bind(target, *abs_file_path) != target)
    {
        return std::unexpected{error_code::name_conflict};
    }
    hier.set_source(*abs_file_path);
    return {};
}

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

void context::erase_document(handle root)
{
    files_.unbind(root);
    std::lock_guard lock{hierarchies_mutex_};
    hierarchies_.erase(root.hier);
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
    std::vector<detail::node_handle> materialized{target};
    for (std::size_t i{0}; i < materialized.size(); ++i)
    {
        materialized.append_range(hier.children_of(materialized[i]));
    }

    std::unordered_set<detail::node_handle> incomplete;
    for (const auto current : materialized | std::views::reverse)
    {
        if (!hier.is_value_loaded(current) || !hier.is_child_list_complete(current) || incomplete.contains(current))
        {
            incomplete.insert(current);
            if (const detail::node_handle parent{hier.parent_of(current)})
            {
                incomplete.insert(parent);
            }
        }
    }
    if (!incomplete.contains(target))
    {
        return {};
    }

    struct entry
    {
        detail::node_handle target;
        std::optional<loader::reader::cursor> cursor;
        std::optional<std::size_t> value_index;
        std::size_t first_child;
        std::size_t child_count;
    };

    auto reader{reader_of(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }

    std::vector<entry> entries{entry{
        .target = target,
        .cursor = cursor_for(*reader, hier, target),
    }};
    std::vector<property::value_type> values;
    for (std::size_t index{0}; index < entries.size(); ++index)
    {
        const entry e{entries[index]};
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
                    const std::optional<loader::reader::cursor> cursor{e.cursor->find_child(hier.name_of(child))};
                    assert(cursor);
                    entries.push_back(entry{.target = child, .cursor = cursor});
                }
            }
        }
        else
        {
            for (const auto child : e.cursor->children())
            {
                const detail::node_handle existing{e.target ? hier.find_child(e.target, child.name()) : detail::node_handle{}};
                entries.push_back(entry{
                    .target = existing,
                    .cursor = !existing || incomplete.contains(existing) ? std::optional{child} : std::nullopt,
                });
            }
        }
        entries[index].child_count = entries.size() - entries[index].first_child;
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

        const std::span<entry> children{std::span{entries}.subspan(e.first_child, e.child_count)};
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
                child.target = hier.create_placeholder(child.cursor->name(), child.cursor->type());
                const auto res{hier.attach(e.target, child.target)};
                assert(res);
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

    auto reader{reader_of(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }
    loader::reader::cursor cursor{reader->root()};
    {
        std::shared_lock lock{hier.lock_shared()};
        cursor = cursor_for(*reader, hier, target);
    }
    auto value{cursor.value()};
    if (!value)
    {
        return std::unexpected{value.error()};
    }
    {
        std::unique_lock lock{hier.lock_exclusive()};
        if (!hier.is_value_loaded(target))
        {
            hier.set(target, std::move(*value));
        }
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

    auto reader{reader_of(hier)};
    if (!reader)
    {
        return std::unexpected{reader.error()};
    }

    loader::reader::cursor cursor{reader->root()};
    {
        std::shared_lock lock{hier.lock_shared()};
        cursor = cursor_for(*reader, hier, target);
    }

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
        detail::node_handle existing{hier.find_child(target, child.name())};
        if (!existing)
        {
            existing = hier.create_placeholder(child.name(), child.type());
            const auto res{hier.attach(target, existing)};
            assert(res);
        }
        ordered.push_back(existing);
    }
    hier.complete_children(target, ordered);
    return {};
}
} // namespace nori::resource
