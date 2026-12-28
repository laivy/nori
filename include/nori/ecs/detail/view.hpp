#pragma once
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <tuple>
#include <type_traits>

#include <nori/ecs/detail/component_manager.hpp>
#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/detail/entity_manager.hpp>
#include <nori/ecs/entity.hpp>

namespace nori::ecs::detail
{
template <typename... Ts>
struct type_list
{
};

template <bool IsConst>
using view_manager = std::conditional_t<IsConst, const component_manager, component_manager>;

template <bool IsConst, typename Component>
using view_pool_ptr = std::conditional_t<IsConst, const component_manager::component_pool<Component>*, component_manager::component_pool<Component>*>;

template <bool IsConst, typename... Components>
using view_include_pools = std::tuple<view_pool_ptr<IsConst, std::remove_const_t<Components>>...>;

template <bool IsConst, typename IncludeList, typename WithList = type_list<>, typename WithoutList = type_list<>>
class view;

template <bool IsConst, typename... Components, typename... With, typename... Without>
class view<IsConst, type_list<Components...>, type_list<With...>, type_list<Without...>>
{
public:
    struct sentinel
    {
    };

    class iterator
    {
    public:
        using iterator_concept = std::input_iterator_tag;
        using iterator_category = std::input_iterator_tag;
        using reference = std::conditional_t<sizeof...(Components) == 0, entity, std::tuple<entity, Components&...>>;
        using value_type = reference;
        using difference_type = std::ptrdiff_t;

        iterator() :
            entities_{nullptr},
            include_pools_{},
            with_pools_{},
            without_pools_{},
            driver_{nullptr},
            remaining_{0}
        {
        }

        explicit iterator(const entity_manager* entities, const view_include_pools<IsConst, Components...>& include_pools, const std::array<const component_manager::component_pool_base*, sizeof...(With)>& with_pools, const std::array<const component_manager::component_pool_base*, sizeof...(Without)>& without_pools, const component_manager::component_pool_base* driver) :
            entities_{entities},
            include_pools_{include_pools},
            with_pools_{with_pools},
            without_pools_{without_pools},
            driver_{driver},
            remaining_{driver ? driver->size() : 0}
        {
            advance_to_match();
        }

        reference operator*() const
        {
            const std::size_t position{remaining_ - 1};
            const std::uint32_t entity_index{driver_->entity_at(position)};
            const entity handle{entities_->make_handle(entity_index)};
            if constexpr (sizeof...(Components) == 0)
            {
                return handle;
            }
            else
            {
                return std::apply([&](auto... pool)
                {
                    return reference{handle, (pool == driver_ ? pool->value_at(position) : *pool->find(entity_index))...};
                }, include_pools_);
            }
        }

        iterator& operator++()
        {
            --remaining_;
            advance_to_match();
            return *this;
        }

        void operator++(int)
        {
            ++(*this);
        }

        bool operator==(sentinel) const
        {
            return remaining_ == 0;
        }

    private:
        void advance_to_match()
        {
            while (remaining_ != 0 && !matches(driver_->entity_at(remaining_ - 1)))
            {
                --remaining_;
            }
        }

        bool matches(std::uint32_t entity_index) const
        {
            if constexpr (sizeof...(Without) > 0)
            {
                for (const component_manager::component_pool_base* const pool : without_pools_)
                {
                    if (pool != nullptr && pool->has(entity_index))
                    {
                        return false;
                    }
                }
            }

            if constexpr (sizeof...(With) > 0)
            {
                for (const component_manager::component_pool_base* const pool : with_pools_)
                {
                    if (pool != driver_ && !pool->has(entity_index))
                    {
                        return false;
                    }
                }
            }

            if constexpr (sizeof...(Components) > 0)
            {
                return std::apply([&](auto... pool)
                {
                    return ((pool == driver_ || pool->has(entity_index)) && ...);
                }, include_pools_);
            }
            else
            {
                return true;
            }
        }

        const entity_manager* entities_;
        view_include_pools<IsConst, Components...> include_pools_;
        std::array<const component_manager::component_pool_base*, sizeof...(With)> with_pools_;
        std::array<const component_manager::component_pool_base*, sizeof...(Without)> without_pools_;
        const component_manager::component_pool_base* driver_;
        std::size_t remaining_;
    };

    explicit view(const entity_manager* entities, view_manager<IsConst>* components) :
        entities_{entities},
        components_{components}
    {
    }

    template <component_type... Added>
    requires(sizeof...(Added) > 0)
    auto with() const
    {
        return view<IsConst, type_list<Components...>, type_list<With..., Added...>, type_list<Without...>>{entities_, components_};
    }

    template <component_type... Excluded>
    requires(sizeof...(Excluded) > 0)
    auto without() const
    {
        return view<IsConst, type_list<Components...>, type_list<With...>, type_list<Without..., Excluded...>>{entities_, components_};
    }

    template <typename Function>
    requires(sizeof...(Components) + sizeof...(With) > 0 && (std::invocable<Function&, entity, Components&...> || (sizeof...(Components) > 0 && std::invocable<Function&, Components&...>)))
    void each(Function&& callback) const
    {
        for (iterator it{begin()}; it != end(); ++it)
        {
            if constexpr (sizeof...(Components) == 0)
            {
                std::invoke(callback, *it);
            }
            else if constexpr (std::invocable<Function&, entity, Components&...>)
            {
                std::apply(callback, *it);
            }
            else
            {
                std::apply([&](entity, Components&... values)
                {
                    std::invoke(callback, values...);
                }, *it);
            }
        }
    }

    iterator begin() const
    requires(sizeof...(Components) + sizeof...(With) > 0)
    {
        if constexpr (has_conflicting_filter())
        {
            return {};
        }
        else
        {
            const view_include_pools<IsConst, Components...> include_pools{components_->template find_pool<std::remove_const_t<Components>>()...};
            const std::array<const component_manager::component_pool_base*, sizeof...(With)> with_pools{components_->template find_pool<With>()...};

            const component_manager::component_pool_base* driver{nullptr};
            const auto consider_pool = [&](const component_manager::component_pool_base* pool)
            {
                if (pool == nullptr || pool->size() == 0)
                {
                    return false;
                }
                if (driver == nullptr || pool->size() < driver->size())
                {
                    driver = pool;
                }
                return true;
            };
            const auto select_driver = [&](auto... pools)
            {
                return (consider_pool(pools) && ...);
            };
            if (!std::apply(select_driver, include_pools) || !std::apply(select_driver, with_pools))
            {
                return {};
            }

            const std::array<const component_manager::component_pool_base*, sizeof...(Without)> without_pools{components_->template find_pool<Without>()...};
            return iterator{entities_, include_pools, with_pools, without_pools, driver};
        }
    }

    sentinel end() const
    requires(sizeof...(Components) + sizeof...(With) > 0)
    {
        return {};
    }

private:
    template <typename Target, typename... List>
    static consteval bool contains_type()
    {
        return (std::same_as<Target, List> || ...);
    }

    static consteval bool has_conflicting_filter()
    {
        if constexpr (sizeof...(Without) == 0)
        {
            return false;
        }
        else
        {
            return (contains_type<std::remove_const_t<Components>, Without...>() || ...) || (contains_type<With, Without...>() || ...);
        }
    }

    const entity_manager* entities_;
    view_manager<IsConst>* components_;
};
} // namespace nori::ecs::detail
