#pragma once
#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

#include <nori/core/handle.hpp>
#include <nori/core/multicast_delegate.hpp>
#include <nori/ecs/detail/component_manager.hpp>
#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/entity_manager.hpp>
#include <nori/ecs/entity.hpp>

namespace nori::ecs
{
class world;

template <detail::component_type Component>
struct component_hook_context
{
    nori::ecs::world& world;
    nori::ecs::entity entity;
    Component& component;
};

template <detail::component_type Component>
class component_hook
{
public:
    using handle = core::basic_handle<component_hook<Component>>;

    explicit component_hook(const detail::entity_manager* entities, detail::component_manager::component_pool<Component>* pool, detail::component_manager::hook_delegate* delegate) noexcept :
        entities_{entities},
        pool_{pool},
        delegate_{delegate}
    {
    }

    template <typename Func>
    requires(std::constructible_from<std::decay_t<Func>, Func> && std::is_invocable_r_v<void, std::decay_t<Func>&, const component_hook_context<Component>&>)
    handle add(Func&& func)
    {
        const detail::entity_manager* const entities{entities_};
        detail::component_manager::component_pool<Component>* const pool{pool_};
        auto wrapper = [entities, pool, callback = std::forward<Func>(func)](world& owner, entity target) mutable
        {
            if (!entities->is_valid(target))
            {
                return;
            }
            if (Component* const value{pool->find(target.index)})
            {
                const component_hook_context<Component> context{owner, target, *value};
                callback(context);
            }
        };
        const detail::component_manager::hook_delegate::handle raw{delegate_->add(std::move(wrapper))};
        return handle{raw.index, raw.generation};
    }

    template <typename Object, typename Method>
    requires(std::is_member_function_pointer_v<Method> && std::is_invocable_r_v<void, Method, Object*, const component_hook_context<Component>&>)
    handle add(Object* object, Method method)
    {
        auto wrapper = [object, method](const component_hook_context<Component>& context)
        {
            std::invoke(method, object, context);
        };
        return add(std::move(wrapper));
    }

    bool remove(handle h)
    {
        return delegate_->remove(detail::component_manager::hook_delegate::handle{h.index, h.generation});
    }

    bool is_bound() const
    {
        return delegate_->is_bound();
    }

private:
    const detail::entity_manager* entities_;
    detail::component_manager::component_pool<Component>* pool_;
    detail::component_manager::hook_delegate* delegate_;
};
} // namespace nori::ecs
