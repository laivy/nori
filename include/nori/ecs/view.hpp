#pragma once
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>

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
} // namespace nori::ecs::detail

namespace nori::ecs
{
template <bool IsConst, typename IncludeList, typename WithList = detail::type_list<>, typename WithoutList = detail::type_list<>>
class view;

template <bool IsConst, typename... Components, typename... With, typename... Without>
class view<IsConst, detail::type_list<Components...>, detail::type_list<With...>, detail::type_list<Without...>>
{
public:
    struct sentinel
    {
    };

    class iterator;

    explicit view(const detail::entity_manager* entities, std::conditional_t<IsConst, const detail::component_manager, detail::component_manager>* components) noexcept :
        entities_{entities},
        components_{components}
    {
    }

    template <detail::component_type... Added>
    requires(sizeof...(Added) > 0)
    auto with() const noexcept
    {
        return view<IsConst, detail::type_list<Components...>, detail::type_list<With..., Added...>, detail::type_list<Without...>>{entities_, components_};
    }

    template <detail::component_type... Excluded>
    requires(sizeof...(Excluded) > 0)
    auto without() const noexcept
    {
        return view<IsConst, detail::type_list<Components...>, detail::type_list<With...>, detail::type_list<Without..., Excluded...>>{entities_, components_};
    }

    template <typename Function>
    requires(sizeof...(Components) + sizeof...(With) > 0 && (std::invocable<Function&, entity, Components&...> || (sizeof...(Components) > 0 && std::invocable<Function&, Components&...>)))
    void each(Function&& callback) const
    {
        if constexpr (has_conflicting_filter())
        {
            return;
        }
        else
        {
            [[maybe_unused]] const include_pools_tuple include_pools{components_->template find_pool<std::remove_const_t<Components>>()...};
            [[maybe_unused]] const std::array<const pool_base*, sizeof...(With)> with_pools{components_->template find_pool<With>()...};
            [[maybe_unused]] const std::array<const pool_base*, sizeof...(Without)> without_pools{components_->template find_pool<Without>()...};

            if constexpr (sizeof...(Components) > 0)
            {
                const bool missing_include{std::apply([](const auto*... pool)
                {
                    return (((pool == nullptr) || pool->size() == 0) || ...);
                }, include_pools)};
                if (missing_include)
                {
                    return;
                }
            }

            if constexpr (sizeof...(With) > 0)
            {
                for (const pool_base* const pool : with_pools)
                {
                    if (pool == nullptr || pool->size() == 0)
                    {
                        return;
                    }
                }
            }

            std::array<std::size_t, sizeof...(Components) + sizeof...(With)> sizes{};
            if constexpr (sizeof...(Components) > 0)
            {
                std::apply([&sizes](const auto*... pool)
                {
                    std::size_t index{0};
                    ((sizes[index++] = pool->size()), ...);
                }, include_pools);
            }
            if constexpr (sizeof...(With) > 0)
            {
                for (std::size_t i{0}; i < sizeof...(With); ++i)
                {
                    sizes[sizeof...(Components) + i] = with_pools[i]->size();
                }
            }

            const std::size_t smallest_idx{static_cast<std::size_t>(std::ranges::min_element(sizes) - sizes.begin())};
            if constexpr (sizeof...(Components) > 0)
            {
                if (smallest_idx < sizeof...(Components))
                {
                    dispatch_include_driver<0>(smallest_idx, include_pools, with_pools, without_pools, callback);
                    return;
                }
            }

            if constexpr (sizeof...(With) > 0)
            {
                each_with_tag_driver(smallest_idx - sizeof...(Components), include_pools, with_pools, without_pools, callback);
            }
        }
    }

    iterator begin() const noexcept
    requires(sizeof...(Components) + sizeof...(With) > 0);

    sentinel end() const noexcept
    requires(sizeof...(Components) + sizeof...(With) > 0)
    {
        return {};
    }

private:
    using manager_type = std::conditional_t<IsConst, const detail::component_manager, detail::component_manager>;
    using pool_base = detail::component_manager::component_pool_base;
    template <typename Component>
    using pool_ptr = std::conditional_t<IsConst, const detail::component_manager::component_pool<Component>*, detail::component_manager::component_pool<Component>*>;
    using include_pools_tuple = std::tuple<pool_ptr<std::remove_const_t<Components>>...>;

    template <typename Target, typename... List>
    static consteval bool contains_type() noexcept
    {
        return (std::same_as<Target, List> || ...);
    }

    static consteval bool has_conflicting_filter() noexcept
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

    static bool matches_without(std::uint32_t entity_index, [[maybe_unused]] const std::array<const pool_base*, sizeof...(Without)>& without_pools) noexcept
    {
        if constexpr (sizeof...(Without) > 0)
        {
            for (const pool_base* const pool : without_pools)
            {
                if (pool != nullptr && pool->has(entity_index))
                {
                    return false;
                }
            }
        }
        return true;
    }

    static bool matches_with(std::uint32_t entity_index, [[maybe_unused]] const std::array<const pool_base*, sizeof...(With)>& with_pools, [[maybe_unused]] std::size_t skip_index) noexcept
    {
        if constexpr (sizeof...(With) > 0)
        {
            for (std::size_t i{0}; i < sizeof...(With); ++i)
            {
                if (i != skip_index && !with_pools[i]->has(entity_index))
                {
                    return false;
                }
            }
        }
        return true;
    }

    template <typename Function>
    void invoke_callback(std::uint32_t entity_index, Function& callback, Components&... values) const
    {
        if constexpr (std::invocable<Function&, entity, Components&...>)
        {
            std::invoke(callback, entities_->make_handle(entity_index), values...);
        }
        else
        {
            std::invoke(callback, values...);
        }
    }

    template <std::size_t DriverIndex, typename Function>
    void dispatch_include_driver(std::size_t smallest_idx, const include_pools_tuple& include_pools, const std::array<const pool_base*, sizeof...(With)>& with_pools, const std::array<const pool_base*, sizeof...(Without)>& without_pools, Function& callback) const
    {
        if constexpr (DriverIndex < sizeof...(Components))
        {
            if (smallest_idx == DriverIndex)
            {
                each_with_include_driver<DriverIndex>(include_pools, with_pools, without_pools, callback);
            }
            else
            {
                dispatch_include_driver<DriverIndex + 1>(smallest_idx, include_pools, with_pools, without_pools, callback);
            }
        }
    }

    template <std::size_t DriverIndex, typename Function>
    void each_with_include_driver(const include_pools_tuple& include_pools, const std::array<const pool_base*, sizeof...(With)>& with_pools, const std::array<const pool_base*, sizeof...(Without)>& without_pools, Function& callback) const
    {
        const pool_base* const driver{std::get<DriverIndex>(include_pools)};
        for (std::size_t remaining{driver->size()}; remaining != 0; --remaining)
        {
            if (remaining > driver->size())
            {
                remaining = driver->size();
                if (remaining == 0)
                {
                    break;
                }
            }

            const std::size_t position{remaining - 1};
            const std::uint32_t entity_index{driver->entity_at(position)};
            if (!matches_without(entity_index, without_pools) || !matches_with(entity_index, with_pools, sizeof...(With)))
            {
                continue;
            }
            invoke_include_if_present<DriverIndex>(include_pools, position, entity_index, callback, std::index_sequence_for<Components...>{});
        }
    }

    template <std::size_t DriverIndex, typename Function, std::size_t... Indices>
    void invoke_include_if_present(const include_pools_tuple& include_pools, std::size_t position, std::uint32_t entity_index, Function& callback, std::index_sequence<Indices...>) const
    {
        const std::tuple values{
            (Indices == DriverIndex ? std::addressof(std::get<Indices>(include_pools)->value_at(position)) : std::get<Indices>(include_pools)->find(entity_index))...
        };
        if (((std::get<Indices>(values) == nullptr) || ...))
        {
            return;
        }
        invoke_callback(entity_index, callback, static_cast<Components&>(*std::get<Indices>(values))...);
    }

    template <typename Function>
    void each_with_tag_driver(std::size_t driver_index, [[maybe_unused]] const include_pools_tuple& include_pools, const std::array<const pool_base*, sizeof...(With)>& with_pools, const std::array<const pool_base*, sizeof...(Without)>& without_pools, Function& callback) const
    {
        const pool_base* const driver{with_pools[driver_index]};
        for (std::size_t remaining{driver->size()}; remaining != 0; --remaining)
        {
            if (remaining > driver->size())
            {
                remaining = driver->size();
                if (remaining == 0)
                {
                    break;
                }
            }

            const std::uint32_t entity_index{driver->entity_at(remaining - 1)};
            if (!matches_without(entity_index, without_pools) || !matches_with(entity_index, with_pools, driver_index))
            {
                continue;
            }
            invoke_all_includes_if_present(include_pools, entity_index, callback, std::index_sequence_for<Components...>{});
        }
    }

    template <typename Function, std::size_t... Indices>
    void invoke_all_includes_if_present([[maybe_unused]] const include_pools_tuple& include_pools, std::uint32_t entity_index, Function& callback, std::index_sequence<Indices...>) const
    {
        if constexpr (sizeof...(Components) == 0)
        {
            invoke_callback(entity_index, callback);
        }
        else
        {
            const std::tuple values{std::get<Indices>(include_pools)->find(entity_index)...};
            if (((std::get<Indices>(values) == nullptr) || ...))
            {
                return;
            }
            invoke_callback(entity_index, callback, static_cast<Components&>(*std::get<Indices>(values))...);
        }
    }

    const detail::entity_manager* entities_;
    manager_type* components_;
};

template <bool IsConst, typename... Components, typename... With, typename... Without>
class view<IsConst, detail::type_list<Components...>, detail::type_list<With...>, detail::type_list<Without...>>::iterator
{
public:
    using iterator_concept = std::input_iterator_tag;
    using iterator_category = std::input_iterator_tag;
    using reference = std::conditional_t<sizeof...(Components) == 0, entity, std::tuple<entity, Components&...>>;
    using value_type = reference;
    using difference_type = std::ptrdiff_t;

    iterator() noexcept :
        entities_{nullptr},
        with_pools_{},
        without_pools_{},
        driver_{nullptr},
        remaining_{0}
    {
    }

    explicit iterator(const detail::entity_manager* entities, const include_pools_tuple& include_pools, const std::array<const pool_base*, sizeof...(With)>& with_pools, const std::array<const pool_base*, sizeof...(Without)>& without_pools, const pool_base* driver) noexcept :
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
            return dereference(handle, position, entity_index, std::index_sequence_for<Components...>{});
        }
    }

    iterator& operator++() noexcept
    {
        if (remaining_ != 0)
        {
            --remaining_;
            advance_to_match();
        }
        return *this;
    }

    void operator++(int) noexcept
    {
        ++(*this);
    }

    bool operator==(sentinel) const noexcept
    {
        return remaining_ == 0;
    }

private:
    void advance_to_match() noexcept
    {
        while (remaining_ != 0)
        {
            if (remaining_ > driver_->size())
            {
                remaining_ = driver_->size();
                if (remaining_ == 0)
                {
                    return;
                }
            }

            if (matches(driver_->entity_at(remaining_ - 1)))
            {
                return;
            }
            --remaining_;
        }
    }

    bool matches(std::uint32_t entity_index) const noexcept
    {
        if (!view::matches_without(entity_index, without_pools_))
        {
            return false;
        }

        if constexpr (sizeof...(With) > 0)
        {
            for (const pool_base* const pool : with_pools_)
            {
                if (pool != driver_ && !pool->has(entity_index))
                {
                    return false;
                }
            }
        }

        if constexpr (sizeof...(Components) > 0)
        {
            return std::apply([entity_index, this](const auto*... pool)
            {
                return (((static_cast<const pool_base*>(pool) == driver_) || pool->has(entity_index)) && ...);
            }, include_pools_);
        }
        else
        {
            return true;
        }
    }

    template <std::size_t... Indices>
    reference dereference(entity handle, std::size_t position, std::uint32_t entity_index, std::index_sequence<Indices...>) const noexcept
    {
        return reference{
            handle,
            static_cast<Components&>(*(
                static_cast<const pool_base*>(std::get<Indices>(include_pools_)) == driver_ ?
                    std::addressof(std::get<Indices>(include_pools_)->value_at(position)) :
                    std::get<Indices>(include_pools_)->find(entity_index)
            ))...
        };
    }

    const detail::entity_manager* entities_;
    include_pools_tuple include_pools_;
    std::array<const pool_base*, sizeof...(With)> with_pools_;
    std::array<const pool_base*, sizeof...(Without)> without_pools_;
    const pool_base* driver_;
    std::size_t remaining_;
};

template <bool IsConst, typename... Components, typename... With, typename... Without>
auto view<IsConst, detail::type_list<Components...>, detail::type_list<With...>, detail::type_list<Without...>>::begin() const noexcept -> iterator
requires(sizeof...(Components) + sizeof...(With) > 0)
{
    if constexpr (has_conflicting_filter())
    {
        return iterator{};
    }
    else
    {
        [[maybe_unused]] const include_pools_tuple include_pools{components_->template find_pool<std::remove_const_t<Components>>()...};
        [[maybe_unused]] const std::array<const pool_base*, sizeof...(With)> with_pools{components_->template find_pool<With>()...};
        [[maybe_unused]] const std::array<const pool_base*, sizeof...(Without)> without_pools{components_->template find_pool<Without>()...};

        std::array<const pool_base*, sizeof...(Components) + sizeof...(With)> required_pools{};
        std::size_t write_index{0};
        if constexpr (sizeof...(Components) > 0)
        {
            std::apply([&required_pools, &write_index](const auto*... pool)
            {
                ((required_pools[write_index++] = pool), ...);
            }, include_pools);
        }
        if constexpr (sizeof...(With) > 0)
        {
            for (const pool_base* const pool : with_pools)
            {
                required_pools[write_index++] = pool;
            }
        }

        for (const pool_base* const pool : required_pools)
        {
            if (pool == nullptr || pool->size() == 0)
            {
                return iterator{};
            }
        }

        const pool_base* driver{required_pools[0]};
        for (std::size_t i{1}; i < required_pools.size(); ++i)
        {
            if (required_pools[i]->size() < driver->size())
            {
                driver = required_pools[i];
            }
        }

        return iterator{entities_, include_pools, with_pools, without_pools, driver};
    }
}
} // namespace nori::ecs
