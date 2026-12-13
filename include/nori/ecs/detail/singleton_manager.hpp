#pragma once
#include <concepts>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/type_id.hpp>

namespace nori::ecs::detail
{
class singleton_manager
{
public:
    template <singleton_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* add(Args&&... args)
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        if (id < singletons_.size() && singletons_[id])
        {
            return nullptr;
        }

        if (id >= singletons_.size())
        {
            singletons_.resize(id + 1);
        }

        auto holder{std::make_unique<singleton_holder<Component>>(std::forward<Args>(args)...)};
        Component* const value{std::addressof(holder->value)};
        singletons_[id] = std::move(holder);
        return value;
    }

    template <singleton_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    Component* set(Args&&... args)
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        if (id >= singletons_.size())
        {
            singletons_.resize(id + 1);
        }

        auto holder{std::make_unique<singleton_holder<Component>>(std::forward<Args>(args)...)};
        Component* const value{std::addressof(holder->value)};
        const std::unique_ptr<singleton_holder_base> previous{std::exchange(singletons_[id], std::move(holder))};
        return value;
    }

    template <singleton_type Component>
    Component* find()
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        if (id >= singletons_.size() || !singletons_[id])
        {
            return nullptr;
        }
        return std::addressof(static_cast<singleton_holder<Component>&>(*singletons_[id]).value);
    }

    template <singleton_type Component>
    const Component* find() const
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        if (id >= singletons_.size() || !singletons_[id])
        {
            return nullptr;
        }
        return std::addressof(static_cast<const singleton_holder<Component>&>(*singletons_[id]).value);
    }

    template <singleton_type Component>
    bool has() const
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        return id < singletons_.size() && singletons_[id] != nullptr;
    }

    template <singleton_type Component>
    bool remove()
    {
        const std::size_t id{type_id<type_domain::singleton, Component>()};
        if (id >= singletons_.size() || !singletons_[id])
        {
            return false;
        }

        const std::unique_ptr<singleton_holder_base> removed{std::move(singletons_[id])};
        return true;
    }

private:
    class singleton_holder_base
    {
    public:
        virtual ~singleton_holder_base() = default;
    };

    template <singleton_type Component>
    struct singleton_holder final : singleton_holder_base
    {
        template <typename... Args>
        explicit singleton_holder(Args&&... args) :
            value(std::forward<Args>(args)...)
        {
        }

        Component value;
    };

    std::vector<std::unique_ptr<singleton_holder_base>> singletons_;
};
} // namespace nori::ecs::detail
