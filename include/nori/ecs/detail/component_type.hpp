#pragma once
#include <concepts>
#include <type_traits>

namespace nori::ecs::detail
{
template <typename T>
concept singleton_type =
    std::same_as<T, std::remove_cvref_t<T>> &&
    std::is_nothrow_destructible_v<T>;

template <typename T>
concept component_type =
    std::same_as<T, std::remove_cvref_t<T>> &&
    std::is_nothrow_move_constructible_v<T> &&
    std::is_nothrow_move_assignable_v<T> &&
    std::is_nothrow_destructible_v<T>;
} // namespace nori::ecs::detail
