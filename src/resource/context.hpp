#pragma once
#include <cassert>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <nori/core/slot_map.hpp>
#include <nori/resource/error_code.hpp>
#include <nori/resource/handle.hpp>
#include <nori/resource/path.hpp>
#include <nori/resource/value.hpp>

#include "file_registry.hpp"
#include "hierarchy.hpp"
#include "loader.hpp"
#include "model/reader.hpp"
#include "model/writer.hpp"

namespace nori::resource
{
class context
{
public:
    explicit context(std::filesystem::path root_path);

    handle create_root();
    result<handle> create(handle parent, property prop);
    result<handle> copy(handle source, handle destination);
    result<handle> move(handle source, handle destination);
    result<void> remove(handle target);

    result<void> reorder(handle target, std::size_t position);
    result<void> rename(handle target, std::string_view name);

    template <typename T>
    requires(std::assignable_from<property::value_type&, T &&> || std::same_as<std::remove_cvref_t<T>, model>)
    result<void> set(handle target, T&& value)
    {
        hierarchy& hier{hierarchy_of(target.hier)};
        assert(target.node != hier.root());
        if (const auto res{ensure_fully_loaded(hier)}; !res)
        {
            return res;
        }
        if constexpr (std::same_as<std::remove_cvref_t<T>, model>)
        {
            return model_codec::write(hier, target.node, std::forward<T>(value));
        }
        else
        {
            hier.set(target.node, std::forward<T>(value));
            hier.mark_modified();
            return {};
        }
    }

    std::string name_of(handle target) const;
    path path_of(handle target) const;
    property_type type_of(handle target) const;

    result<path> absolute_path_of(const path& target) const;
    result<handle> find(const path& target);
    result<handle> find(handle parent, const path& subpath);
    handle root_of(handle target) const;
    handle parent_of(handle target) const;
    result<std::vector<handle>> children_of(handle target);
    result<std::size_t> position_of(handle target);

    template <typename T>
    result<T> get(handle target)
    {
        if constexpr (std::same_as<T, model>)
        {
            return model_codec::read(*this, target);
        }
        else
        {
            hierarchy& hier{hierarchy_of(target.hier)};
            assert(target.node != hier.root());
            if (const auto res{load_value(hier, target.node)}; !res)
            {
                return std::unexpected{res.error()};
            }
            std::shared_lock lock{hier.lock_shared()};
            return hier.get<T>(target.node);
        }
    }

    result<void> save(handle target);
    result<void> save_as(handle target, const std::filesystem::path& file_path);

    result<void> load(handle target);
    result<void> unload(handle target);

private:
    decltype(auto) hierarchy_of(this auto& self, detail::hierarchy_handle owner)
    {
        std::lock_guard lock{self.hierarchies_mutex_};
        return self.hierarchies_.at(owner);
    }

    void erase_document(handle root);
    handle copy_subtree(handle source, handle destination);
    handle move_subtree(handle source, handle destination);

    static result<loader::reader> open_reader(hierarchy& hier);
    static loader::reader::cursor cursor_for(loader::reader& reader, const hierarchy& hier, detail::node_handle target);
    static loader::reader::cursor resolve_cursor(loader::reader& reader, const hierarchy& hier, detail::node_handle target);
    static detail::node_handle attach_placeholder(hierarchy& hier, detail::node_handle parent, const loader::reader::cursor& child);

    result<void> ensure_fully_loaded(hierarchy& hier);
    result<void> load(hierarchy& hier, detail::node_handle target);
    result<void> load_subtree(hierarchy& hier, detail::node_handle target);
    result<void> load_value(hierarchy& hier, detail::node_handle target);
    result<void> load_child_list(hierarchy& hier, detail::node_handle target);

    file_registry files_;
    mutable std::mutex hierarchies_mutex_;
    core::slot_map<detail::hierarchy_handle, hierarchy> hierarchies_;
};
} // namespace nori::resource
