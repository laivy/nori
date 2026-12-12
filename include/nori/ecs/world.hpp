#pragma once
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

#include <nori/ecs/component_hook.hpp>
#include <nori/ecs/detail/component_manager.hpp>
#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/entity_manager.hpp>
#include <nori/ecs/detail/singleton_manager.hpp>
#include <nori/ecs/detail/type_id.hpp>
#include <nori/ecs/entity.hpp>
#include <nori/ecs/system.hpp>
#include <nori/ecs/view.hpp>

namespace nori::ecs
{
class world
{
public:
    world();
    explicit world(system_update_config config);
    ~world();

    world(const world&) = delete;
    world(world&&) = delete;
    world& operator=(const world&) = delete;
    world& operator=(world&&) = delete;

    void set_time_scale(float scale);
    float time_scale() const;

    void update(float delta_seconds);

    entity create();
    bool destroy(entity handle);
    void clear();
    bool is_valid(entity handle) const;
    std::size_t entity_count() const;

    template <system_type System, typename... Args>
    requires std::constructible_from<System, Args...>
    bool add_system(system_update_group group, Args&&... args)
    {
        const std::size_t id{detail::type_id<detail::type_domain::system, System>()};
        if (has_system(id))
        {
            return false;
        }
        return add_system(id, group, std::make_unique<System>(std::forward<Args>(args)...));
    }

    template <system_type System>
    bool has_system() const
    {
        return has_system(detail::type_id<detail::type_domain::system, System>());
    }

    template <system_type System>
    bool set_system_enabled(bool enabled)
    {
        return set_system_enabled(detail::type_id<detail::type_domain::system, System>(), enabled);
    }

    template <detail::singleton_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* add_singleton(Args&&... args)
    {
        return singletons_.add<Component>(std::forward<Args>(args)...);
    }

    template <detail::singleton_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* set_singleton(Args&&... args)
    {
        return singletons_.set<Component>(std::forward<Args>(args)...);
    }

    template <detail::singleton_type Component>
    Component* find_singleton()
    {
        return singletons_.find<Component>();
    }

    template <detail::singleton_type Component>
    const Component* find_singleton() const
    {
        return singletons_.find<Component>();
    }

    template <detail::singleton_type Component>
    bool has_singleton() const
    {
        return singletons_.has<Component>();
    }

    template <detail::singleton_type Component>
    bool remove_singleton()
    {
        return singletons_.remove<Component>();
    }

    template <detail::component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* add(entity handle, Args&&... args)
    {
        if (!is_valid(handle))
        {
            return nullptr;
        }
        Component* const result{components_.add<Component>(*this, handle, std::forward<Args>(args)...)};
        return is_valid(handle) ? result : nullptr;
    }

    template <detail::component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* set(entity handle, Args&&... args)
    {
        if (!is_valid(handle))
        {
            return nullptr;
        }
        Component* const result{components_.set<Component>(*this, handle, std::forward<Args>(args)...)};
        return is_valid(handle) ? result : nullptr;
    }

    template <detail::component_type Component>
    Component* find(entity handle)
    {
        return is_valid(handle) ? components_.find<Component>(handle.index) : nullptr;
    }

    template <detail::component_type Component>
    const Component* find(entity handle) const
    {
        return is_valid(handle) ? components_.find<Component>(handle.index) : nullptr;
    }

    template <detail::component_type... Components>
    requires(sizeof...(Components) > 0)
    bool has(entity handle) const
    {
        return is_valid(handle) && components_.has<Components...>(handle.index);
    }

    template <detail::component_type Component>
    bool remove(entity handle)
    {
        return is_valid(handle) && components_.remove<Component>(*this, handle);
    }

    template <detail::component_type Component>
    component_hook<Component> on_add()
    {
        auto& pool{components_.get_or_create_pool<Component>()};
        return component_hook<Component>{&entities_, &pool, &pool.get_or_create_hooks().on_add};
    }

    template <detail::component_type Component>
    component_hook<Component> on_set()
    {
        auto& pool{components_.get_or_create_pool<Component>()};
        return component_hook<Component>{&entities_, &pool, &pool.get_or_create_hooks().on_set};
    }

    template <detail::component_type Component>
    component_hook<Component> on_remove()
    {
        auto& pool{components_.get_or_create_pool<Component>()};
        return component_hook<Component>{&entities_, &pool, &pool.get_or_create_hooks().on_remove};
    }

    template <typename... Components>
    requires((detail::component_type<std::remove_const_t<Components>> && ...))
    ecs::view<false, detail::type_list<Components...>> view()
    {
        return ecs::view<false, detail::type_list<Components...>>{&entities_, &components_};
    }

    template <typename... Components>
    requires((detail::component_type<std::remove_const_t<Components>> && ...))
    ecs::view<true, detail::type_list<std::add_const_t<Components>...>> view() const
    {
        return ecs::view<true, detail::type_list<std::add_const_t<Components>...>>{&entities_, &components_};
    }

    template <typename... Components, typename Function>
    requires(sizeof...(Components) > 0 && (detail::component_type<std::remove_const_t<Components>> && ...))
    void each(Function&& callback)
    {
        view<Components...>().each(std::forward<Function>(callback));
    }

    template <typename... Components, typename Function>
    requires(sizeof...(Components) > 0 && (detail::component_type<std::remove_const_t<Components>> && ...))
    void each(Function&& callback) const
    {
        view<Components...>().each(std::forward<Function>(callback));
    }

private:
    class system_scheduler;

    bool has_system(std::size_t type_id) const;
    bool add_system(std::size_t type_id, system_update_group group, std::unique_ptr<system> instance);
    bool set_system_enabled(std::size_t type_id, bool enabled);

    detail::entity_manager entities_;
    detail::singleton_manager singletons_;
    detail::component_manager components_;

    system_update_config system_config_;
    float time_scale_;
    std::unique_ptr<system_scheduler> scheduler_;
};
} // namespace nori::ecs
