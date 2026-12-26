#pragma once
#include <concepts>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>

#include <nori/core/handle.hpp>
#include <nori/ecs/detail/component_manager.hpp>
#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/entity_manager.hpp>
#include <nori/ecs/detail/singleton_manager.hpp>
#include <nori/ecs/detail/view.hpp>
#include <nori/ecs/entity.hpp>

namespace nori::ecs
{
class world;

template <detail::component_type Component>
struct component_hook_context
{
    world& owner;
    entity target;
    Component& component;
};

template <detail::component_type Component>
using component_hook_handle = core::basic_handle<component_hook_context<Component>>;
} // namespace nori::ecs

namespace nori::ecs::detail
{
template <typename Func, typename Component>
concept hook_callback =
    std::constructible_from<std::decay_t<Func>, Func> &&
    std::invocable<std::decay_t<Func>&, const component_hook_context<Component>&>;

template <typename Method, typename Object, typename Component>
concept hook_method =
    std::is_member_function_pointer_v<Method> &&
    std::invocable<Method, Object*, const component_hook_context<Component>&>;
} // namespace nori::ecs::detail

namespace nori::ecs
{
class world
{
public:
    world();
    ~world();

    world(const world&) = delete;
    world(world&&) = delete;
    world& operator=(const world&) = delete;
    world& operator=(world&&) = delete;

    entity create();
    bool destroy(entity handle);
    void clear();
    bool is_valid(entity handle) const;
    std::size_t entity_count() const;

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
        return is_valid(handle) ? components_.add<Component>(*this, handle, std::forward<Args>(args)...) : nullptr;
    }

    template <detail::component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* set(entity handle, Args&&... args)
    {
        return is_valid(handle) ? components_.set<Component>(*this, handle, std::forward<Args>(args)...) : nullptr;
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

    template <detail::component_type Component, detail::hook_callback<Component> Func>
    component_hook_handle<Component> on_add(Func&& func)
    {
        return register_hook<Component>(&detail::component_manager::hook_set::on_add, std::forward<Func>(func));
    }

    template <detail::component_type Component, typename Object, detail::hook_method<Object, Component> Method>
    component_hook_handle<Component> on_add(Object* object, Method method)
    {
        return on_add<Component>(std::bind_front(method, object));
    }

    template <detail::component_type Component>
    bool remove_on_add(component_hook_handle<Component> handle)
    {
        return unregister_hook<Component>(&detail::component_manager::hook_set::on_add, handle);
    }

    template <detail::component_type Component, detail::hook_callback<Component> Func>
    component_hook_handle<Component> on_set(Func&& func)
    {
        return register_hook<Component>(&detail::component_manager::hook_set::on_set, std::forward<Func>(func));
    }

    template <detail::component_type Component, typename Object, detail::hook_method<Object, Component> Method>
    component_hook_handle<Component> on_set(Object* object, Method method)
    {
        return on_set<Component>(std::bind_front(method, object));
    }

    template <detail::component_type Component>
    bool remove_on_set(component_hook_handle<Component> handle)
    {
        return unregister_hook<Component>(&detail::component_manager::hook_set::on_set, handle);
    }

    template <detail::component_type Component, detail::hook_callback<Component> Func>
    component_hook_handle<Component> on_remove(Func&& func)
    {
        return register_hook<Component>(&detail::component_manager::hook_set::on_remove, std::forward<Func>(func));
    }

    template <detail::component_type Component, typename Object, detail::hook_method<Object, Component> Method>
    component_hook_handle<Component> on_remove(Object* object, Method method)
    {
        return on_remove<Component>(std::bind_front(method, object));
    }

    template <detail::component_type Component>
    bool remove_on_remove(component_hook_handle<Component> handle)
    {
        return unregister_hook<Component>(&detail::component_manager::hook_set::on_remove, handle);
    }

    template <typename... Components>
    requires((detail::component_type<std::remove_const_t<Components>> && ...))
    auto view()
    {
        return detail::view<false, detail::type_list<Components...>>{&entities_, &components_};
    }

    template <typename... Components>
    requires((detail::component_type<std::remove_const_t<Components>> && ...))
    auto view() const
    {
        return detail::view<true, detail::type_list<std::add_const_t<Components>...>>{&entities_, &components_};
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
    template <detail::component_type Component, typename Func>
    component_hook_handle<Component> register_hook(detail::component_manager::hook_delegate detail::component_manager::hook_set::* member, Func&& func)
    {
        detail::component_manager::component_pool<Component>& pool{components_.get_or_create_pool<Component>()};
        detail::component_manager::hook_set& hooks{pool.get_or_create_hooks()};
        const detail::component_manager::hook_delegate::handle raw{(hooks.*member).add([&pool, callback = std::forward<Func>(func)](world& owner, entity target, std::size_t position) mutable
        {
            const component_hook_context<Component> context{owner, target, pool.value_at(position)};
            std::invoke(callback, context);
        })};
        return component_hook_handle<Component>{raw.index, raw.generation};
    }

    template <detail::component_type Component>
    bool unregister_hook(detail::component_manager::hook_delegate detail::component_manager::hook_set::* member, component_hook_handle<Component> handle)
    {
        detail::component_manager::component_pool<Component>* const pool{components_.find_pool<Component>()};
        if (pool == nullptr)
        {
            return false;
        }
        detail::component_manager::hook_set* const hooks{pool->find_hooks()};
        if (hooks == nullptr)
        {
            return false;
        }
        return (hooks->*member).remove(detail::component_manager::hook_delegate::handle{handle.index, handle.generation});
    }

    detail::entity_manager entities_;
    detail::singleton_manager singletons_;
    detail::component_manager components_;
};
} // namespace nori::ecs
