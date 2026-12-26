#pragma once
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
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
    using hook_delegate = core::multicast_delegate<void(world&, entity, std::size_t)>;

    struct hook_set
    {
        hook_delegate on_add;
        hook_delegate on_set;
        hook_delegate on_remove;
    };

    class component_pool_base
    {
    public:
        virtual ~component_pool_base() = default;

        hook_set* find_hooks();
        hook_set& get_or_create_hooks();

        bool remove(world& owner, entity handle);
        void clear(world& owner, const entity_manager& entities);

        std::size_t size() const
        {
            return packed_.size();
        }

        bool has(std::uint32_t index) const
        {
            return index_of(index) != invalid_dense_index;
        }

        std::uint32_t entity_at(std::size_t position) const
        {
            return packed_[position];
        }

        std::uint32_t index_of(std::uint32_t entity_index) const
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

        std::vector<std::uint32_t> packed_;
        std::unique_ptr<hook_set> hooks_;

    private:
        void erase_at(std::uint32_t position);
        void set_sparse_slot(std::uint32_t entity_index, std::uint32_t dense_index);
        virtual void erase_value(std::uint32_t position) = 0;
        virtual void clear_storage() = 0;

        std::vector<std::unique_ptr<sparse_page>> sparse_pages_;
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
    auto find(this auto& self, std::uint32_t index)
    {
        const auto pool{self.template find_pool<Component>()};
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

    void remove_all(world& owner, entity handle);
    void clear(world& owner, const entity_manager& entities);

    template <component_type Component, typename Self>
    auto find_pool(this Self& self)
    {
        using pool_type = std::conditional_t<std::is_const_v<Self>, const component_pool<Component>, component_pool<Component>>;
        const std::size_t id{type_id<type_domain::component, Component>()};
        return id < self.pools_.size() ? static_cast<pool_type*>(self.pools_[id].get()) : nullptr;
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
    component_pool() = default;

    component_pool(const component_pool&) = delete;
    component_pool(component_pool&&) = delete;
    component_pool& operator=(const component_pool&) = delete;
    component_pool& operator=(component_pool&&) = delete;

    template <typename... Args>
    Component* add(world& owner, entity handle, Args&&... args)
    {
        if (index_of(handle.index) != invalid_dense_index || packed_.size() == invalid_dense_index)
        {
            return nullptr;
        }

        std::uint32_t& sparse_slot{get_or_create_sparse_slot(handle.index)};
        const std::uint32_t dense_index{static_cast<std::uint32_t>(packed_.size())};

        Component* added{nullptr};
        if constexpr (is_empty_tag)
        {
            if constexpr (sizeof...(Args) > 0)
            {
                [[maybe_unused]] const Component constructed(std::forward<Args>(args)...);
            }
            added = std::addressof(storage_);
        }
        else
        {
            added = std::addressof(storage_.emplace_back(std::forward<Args>(args)...));
        }
        packed_.push_back(handle.index);
        sparse_slot = dense_index;

        if (hooks_ && hooks_->on_add.is_bound())
        {
            hooks_->on_add.broadcast(owner, handle, dense_index);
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
            storage_[position] = Component(std::forward<Args>(args)...);
            updated = std::addressof(storage_[position]);
        }

        if (hooks_ && hooks_->on_set.is_bound())
        {
            hooks_->on_set.broadcast(owner, handle, position);
        }
        return updated;
    }

    auto find(this auto& self, std::uint32_t index)
    {
        const std::uint32_t position{self.index_of(index)};
        return position == invalid_dense_index ? nullptr : std::addressof(self.value_at(position));
    }

    decltype(auto) value_at(this auto& self, [[maybe_unused]] std::size_t position)
    {
        if constexpr (is_empty_tag)
        {
            return (self.storage_);
        }
        else
        {
            return self.storage_[position];
        }
    }

private:
    void erase_value([[maybe_unused]] std::uint32_t position) override
    {
        if constexpr (!is_empty_tag)
        {
            if (position != storage_.size() - 1)
            {
                storage_[position] = std::move(storage_.back());
            }
            storage_.pop_back();
        }
    }

    void clear_storage() override
    {
        if constexpr (!is_empty_tag)
        {
            const std::vector<Component> old_storage{std::move(storage_)};
        }
    }

    static constexpr bool is_empty_tag{
        std::is_empty_v<Component> &&
        std::is_trivially_default_constructible_v<Component> &&
        std::is_trivially_destructible_v<Component>
    };

    std::conditional_t<is_empty_tag, Component, std::vector<Component>> storage_;
};
} // namespace nori::ecs::detail
