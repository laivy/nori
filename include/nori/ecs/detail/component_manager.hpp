#pragma once
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#include <nori/core/multicast_delegate.hpp>
#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/entity_manager.hpp>
#include <nori/ecs/detail/type_id.hpp>
#include <nori/ecs/entity.hpp>

namespace nori::ecs
{
class world;
} // namespace nori::ecs

namespace nori::ecs::detail
{
class component_manager
{
public:
    using hook_delegate = core::multicast_delegate<void(world&, entity)>;

    class component_pool_base
    {
    public:
        virtual ~component_pool_base() = default;

        virtual bool remove(world& owner, entity handle) = 0;
        virtual void clear(world& owner, const entity_manager& entities) = 0;

        std::size_t size() const noexcept
        {
            return packed_.size();
        }

        bool has(std::uint32_t index) const noexcept
        {
            return index_of(index) != invalid_dense_index;
        }

        std::uint32_t entity_at(std::size_t position) const noexcept
        {
            return packed_[position];
        }

        std::uint32_t index_of(std::uint32_t entity_index) const noexcept
        {
            const std::size_t page_index{entity_index / sparse_page_size};
            if (page_index >= sparse_pages_.size() || !sparse_pages_[page_index])
            {
                return invalid_dense_index;
            }
            return (*sparse_pages_[page_index])[entity_index % sparse_page_size];
        }

        static constexpr std::size_t sparse_page_size{4096};
        static constexpr std::uint32_t invalid_dense_index{std::numeric_limits<std::uint32_t>::max()};

    protected:
        using sparse_page = std::array<std::uint32_t, sparse_page_size>;

        std::uint32_t& get_or_create_sparse_slot(std::uint32_t entity_index)
        {
            const std::size_t page_index{entity_index / sparse_page_size};
            if (page_index >= sparse_pages_.size())
            {
                sparse_pages_.resize(page_index + 1);
            }
            if (!sparse_pages_[page_index])
            {
                auto new_page{std::make_unique_for_overwrite<sparse_page>()};
                new_page->fill(invalid_dense_index);
                sparse_pages_[page_index] = std::move(new_page);
            }
            return (*sparse_pages_[page_index])[entity_index % sparse_page_size];
        }

        void set_sparse_slot(std::uint32_t entity_index, std::uint32_t dense_index) noexcept
        {
            (*sparse_pages_[entity_index / sparse_page_size])[entity_index % sparse_page_size] = dense_index;
        }

        std::vector<std::unique_ptr<sparse_page>> sparse_pages_;
        std::vector<std::uint32_t> packed_;
    };

    template <component_type Component>
    class component_pool;

    template <component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* add(world& owner, entity handle, Args&&... args)
    {
        return get_or_create_pool<Component>().add(owner, handle, std::forward<Args>(args)...);
    }

    template <component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* set(world& owner, entity handle, Args&&... args)
    {
        return get_or_create_pool<Component>().set(owner, handle, std::forward<Args>(args)...);
    }

    template <component_type Component>
    Component* find(std::uint32_t index)
    {
        component_pool<Component>* const pool{find_pool<Component>()};
        return pool ? pool->find(index) : nullptr;
    }

    template <component_type Component>
    const Component* find(std::uint32_t index) const
    {
        const component_pool<Component>* const pool{find_pool<Component>()};
        return pool ? pool->find(index) : nullptr;
    }

    template <component_type... Components>
    requires(sizeof...(Components) > 0)
    bool has(std::uint32_t index) const
    {
        if constexpr (sizeof...(Components) == 1)
        {
            const component_pool<Components...>* const pool{find_pool<Components...>()};
            return pool && pool->has(index);
        }
        else
        {
            return (has<Components>(index) && ...);
        }
    }

    template <component_type Component>
    bool remove(world& owner, entity handle)
    {
        component_pool<Component>* const pool{find_pool<Component>()};
        return pool && pool->remove(owner, handle);
    }

    void remove_all(world& owner, const entity_manager& entities, entity handle);
    void clear(world& owner, const entity_manager& entities);

    template <component_type Component>
    component_pool<Component>* find_pool()
    {
        const std::size_t id{type_id<type_domain::component, Component>()};
        if (id >= pools_.size() || !pools_[id])
        {
            return nullptr;
        }
        return static_cast<component_pool<Component>*>(pools_[id].get());
    }

    template <component_type Component>
    const component_pool<Component>* find_pool() const
    {
        const std::size_t id{type_id<type_domain::component, Component>()};
        if (id >= pools_.size() || !pools_[id])
        {
            return nullptr;
        }
        return static_cast<const component_pool<Component>*>(pools_[id].get());
    }

    template <component_type Component>
    component_pool<Component>& get_or_create_pool()
    {
        const std::size_t id{type_id<type_domain::component, Component>()};
        if (id < pools_.size() && pools_[id])
        {
            return *static_cast<component_pool<Component>*>(pools_[id].get());
        }

        if (id >= pools_.size())
        {
            pools_.resize(id + 1);
        }

        auto created{std::make_unique<component_pool<Component>>()};
        component_pool<Component>* const pool{created.get()};
        active_pools_.push_back(pool);
        pools_[id] = std::move(created);
        return *pool;
    }

private:
    std::vector<std::unique_ptr<component_pool_base>> pools_;
    std::vector<component_pool_base*> active_pools_;
};

template <component_type Component>
class component_manager::component_pool final : public component_pool_base
{
public:
    struct hook_set
    {
        hook_delegate on_add;
        hook_delegate on_set;
        hook_delegate on_remove;
        std::vector<std::uint32_t> removing_entities;
    };

    component_pool() = default;

    ~component_pool() override
    {
        if constexpr (!is_empty_tag && !std::is_trivially_destructible_v<Component>)
        {
            for (std::size_t i{0}; i < packed_.size(); ++i)
            {
                std::destroy_at(ptr_at(i));
            }
        }
    }

    component_pool(const component_pool&) = delete;
    component_pool(component_pool&&) = delete;
    component_pool& operator=(const component_pool&) = delete;
    component_pool& operator=(component_pool&&) = delete;

    hook_set& get_or_create_hooks()
    {
        if (!hooks_)
        {
            hooks_ = std::make_unique<hook_set>();
        }
        return *hooks_;
    }

    template <typename... Args>
    Component* add(world& owner, entity handle, Args&&... args)
    {
        if (index_of(handle.index) != invalid_dense_index || packed_.size() == invalid_dense_index)
        {
            return nullptr;
        }

        std::uint32_t& sparse_slot{get_or_create_sparse_slot(handle.index)};
        const std::uint32_t dense_index{static_cast<std::uint32_t>(packed_.size())};
        packed_.reserve(packed_.size() + 1);

        Component* added{nullptr};
        if constexpr (is_empty_tag)
        {
            if constexpr (sizeof...(Args) > 0)
            {
                [[maybe_unused]] const Component constructed(std::forward<Args>(args)...);
            }
            packed_.push_back(handle.index);
            sparse_slot = dense_index;
            added = std::addressof(storage_);
        }
        else
        {
            if (dense_index / page::capacity == storage_.size())
            {
                storage_.push_back(std::make_unique_for_overwrite<page>());
            }

            added = std::construct_at(raw_ptr_at(dense_index), std::forward<Args>(args)...);
            packed_.push_back(handle.index);
            sparse_slot = dense_index;
        }

        if (hooks_ && hooks_->on_add.is_bound())
        {
            hooks_->on_add.broadcast(owner, handle);
            return find(handle.index);
        }
        return added;
    }

    template <typename... Args>
    Component* set(world& owner, entity handle, Args&&... args)
    {
        const std::uint32_t position{index_of(handle.index)};
        if (position == invalid_dense_index)
        {
            return add(owner, handle, std::forward<Args>(args)...);
        }

        Component* updated{nullptr};
        if constexpr (is_empty_tag)
        {
            if constexpr (sizeof...(Args) > 0)
            {
                [[maybe_unused]] const Component constructed(std::forward<Args>(args)...);
            }
            updated = std::addressof(storage_);
        }
        else
        {
            Component* const existing{ptr_at(position)};
            if constexpr (sizeof...(Args) == 0)
            {
                Component replacement{};
                *existing = std::move(replacement);
            }
            else
            {
                Component replacement(std::forward<Args>(args)...);
                *existing = std::move(replacement);
            }
            updated = existing;
        }

        if (hooks_ && hooks_->on_set.is_bound())
        {
            hooks_->on_set.broadcast(owner, handle);
            return find(handle.index);
        }
        return updated;
    }

    Component* find(std::uint32_t index) noexcept
    {
        const std::uint32_t position{index_of(index)};
        return position == invalid_dense_index ? nullptr : std::addressof(value_at(position));
    }

    const Component* find(std::uint32_t index) const noexcept
    {
        const std::uint32_t position{index_of(index)};
        return position == invalid_dense_index ? nullptr : std::addressof(value_at(position));
    }

    Component& value_at([[maybe_unused]] std::size_t position) noexcept
    {
        if constexpr (is_empty_tag)
        {
            return storage_;
        }
        else
        {
            return *ptr_at(position);
        }
    }

    const Component& value_at([[maybe_unused]] std::size_t position) const noexcept
    {
        if constexpr (is_empty_tag)
        {
            return storage_;
        }
        else
        {
            return *ptr_at(position);
        }
    }

    bool remove(world& owner, entity handle) override
    {
        std::uint32_t position{index_of(handle.index)};
        if (position == invalid_dense_index)
        {
            return false;
        }

        if (hooks_ && hooks_->on_remove.is_bound())
        {
            if (is_removing(handle.index))
            {
                return false;
            }

            hooks_->removing_entities.push_back(handle.index);
            hooks_->on_remove.broadcast(owner, handle);
            if (std::erase(hooks_->removing_entities, handle.index) == 0)
            {
                return true;
            }

            position = index_of(handle.index);
            if (position == invalid_dense_index)
            {
                return true;
            }
        }

        erase_at(handle.index, position);
        return true;
    }

    void clear(world& owner, const entity_manager& entities) override
    {
        if (hooks_ && hooks_->on_remove.is_bound())
        {
            while (!packed_.empty())
            {
                const std::uint32_t entity_index{packed_.back()};
                if (is_removing(entity_index))
                {
                    erase_at(entity_index, static_cast<std::uint32_t>(packed_.size() - 1));
                    std::erase(hooks_->removing_entities, entity_index);
                    continue;
                }
                remove(owner, entities.make_handle(entity_index));
            }
            sparse_pages_.clear();
            if constexpr (!is_empty_tag)
            {
                storage_.clear();
            }
            return;
        }

        if (hooks_)
        {
            hooks_->removing_entities.clear();
        }

        if constexpr (is_empty_tag)
        {
            packed_.clear();
            sparse_pages_.clear();
        }
        else
        {
            const std::size_t count{packed_.size()};
            packed_.clear();
            sparse_pages_.clear();
            const std::vector<std::unique_ptr<page>> old_storage{std::move(storage_)};

            if constexpr (!std::is_trivially_destructible_v<Component>)
            {
                for (std::size_t i{0}; i < count; ++i)
                {
                    std::byte* const slot_storage{old_storage[i / page::capacity]->slots[i % page::capacity].storage};
                    std::destroy_at(std::launder(reinterpret_cast<Component*>(slot_storage)));
                }
            }
        }
    }

private:
    struct page
    {
        struct slot
        {
            alignas(Component) std::byte storage[sizeof(Component)];
        };

        static constexpr std::size_t capacity{256};

        std::array<slot, capacity> slots;
    };

    bool is_removing(std::uint32_t index) const
    {
        return hooks_ && std::ranges::contains(hooks_->removing_entities, index);
    }

    void erase_at(std::uint32_t entity_index, std::uint32_t position)
    {
        const std::size_t last_position{packed_.size() - 1};
        if (position != last_position)
        {
            const std::uint32_t last_entity{packed_[last_position]};
            if constexpr (!is_empty_tag)
            {
                *ptr_at(position) = std::move(*ptr_at(last_position));
            }
            packed_[position] = last_entity;
            set_sparse_slot(last_entity, position);
        }

        if constexpr (!is_empty_tag)
        {
            std::destroy_at(ptr_at(last_position));
        }
        packed_.pop_back();
        set_sparse_slot(entity_index, invalid_dense_index);
    }

    Component* raw_ptr_at(std::size_t position) noexcept
    {
        std::byte* const slot_storage{storage_[position / page::capacity]->slots[position % page::capacity].storage};
        return reinterpret_cast<Component*>(slot_storage);
    }

    Component* ptr_at(std::size_t position) noexcept
    {
        std::byte* const slot_storage{storage_[position / page::capacity]->slots[position % page::capacity].storage};
        return std::launder(reinterpret_cast<Component*>(slot_storage));
    }

    const Component* ptr_at(std::size_t position) const noexcept
    {
        const std::byte* const slot_storage{storage_[position / page::capacity]->slots[position % page::capacity].storage};
        return std::launder(reinterpret_cast<const Component*>(slot_storage));
    }

    static constexpr bool is_empty_tag{
        std::is_empty_v<Component> &&
        std::is_trivially_default_constructible_v<Component> &&
        std::is_trivially_destructible_v<Component>
    };

    std::conditional_t<is_empty_tag, Component, std::vector<std::unique_ptr<page>>> storage_;
    std::unique_ptr<hook_set> hooks_;
};
} // namespace nori::ecs::detail
