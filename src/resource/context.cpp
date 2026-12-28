#include <cstdint>
#include <filesystem>
#include <ranges>
#include <utility>
#include <vector>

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

void context::erase_document(handle root)
{
    files_.unbind(root);
    std::lock_guard lock{hierarchies_mutex_};
    hierarchies_.erase(root.hier);
}
} // namespace nori::resource
