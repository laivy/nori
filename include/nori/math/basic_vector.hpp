#pragma once
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace nori::math::detail
{
template <typename T>
concept vector_component = std::same_as<T, float> || std::same_as<T, double> || std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>;

template <typename S, typename T>
concept vector_scalar = (std::floating_point<T> && std::convertible_to<S, T>) || (std::integral<T> && std::integral<S>);

template <typename V, typename Operation, typename... Args>
constexpr V map_components(Operation operation, V value, const Args&... args)
{
    value.x = operation(value.x, args.x...);
    value.y = operation(value.y, args.y...);
    if constexpr (requires { value.z; })
    {
        value.z = operation(value.z, args.z...);
    }
    if constexpr (requires { value.w; })
    {
        value.w = operation(value.w, args.w...);
    }
    return value;
}
} // namespace nori::math::detail

namespace nori::math
{
template <detail::vector_component T, std::size_t N>
requires(N == 2 || N == 3 || N == 4)
struct basic_vec;

template <detail::vector_component T>
struct basic_vec<T, 2>
{
    constexpr bool operator==(const basic_vec&) const = default;

    T x;
    T y;
};

template <detail::vector_component T>
struct basic_vec<T, 3>
{
    constexpr bool operator==(const basic_vec&) const = default;

    T x;
    T y;
    T z;
};

template <detail::vector_component T>
struct basic_vec<T, 4>
{
    constexpr bool operator==(const basic_vec&) const = default;

    T x;
    T y;
    T z;
    T w;
};

template <typename T, std::size_t N>
constexpr basic_vec<T, N> operator+(basic_vec<T, N> value)
{
    return value;
}

template <typename T, std::size_t N>
requires(!std::unsigned_integral<T>)
constexpr basic_vec<T, N> operator-(basic_vec<T, N> value)
{
    return detail::map_components(std::negate<>{}, value);
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N>& operator+=(basic_vec<T, N>& lhs, basic_vec<T, N> rhs)
{
    lhs = detail::map_components(std::plus<>{}, lhs, rhs);
    return lhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N>& operator-=(basic_vec<T, N>& lhs, basic_vec<T, N> rhs)
{
    lhs = detail::map_components(std::minus<>{}, lhs, rhs);
    return lhs;
}

template <typename T, std::size_t N, detail::vector_scalar<T> S = T>
constexpr basic_vec<T, N>& operator*=(basic_vec<T, N>& lhs, S rhs)
{
    lhs = detail::map_components(std::bind_back(std::multiplies<>{}, static_cast<T>(rhs)), lhs);
    return lhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N>& operator*=(basic_vec<T, N>& lhs, basic_vec<T, N> rhs)
{
    lhs = detail::map_components(std::multiplies<>{}, lhs, rhs);
    return lhs;
}

template <typename T, std::size_t N, detail::vector_scalar<T> S = T>
constexpr basic_vec<T, N>& operator/=(basic_vec<T, N>& lhs, S rhs)
{
    lhs = detail::map_components(std::bind_back(std::divides<>{}, static_cast<T>(rhs)), lhs);
    return lhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N>& operator/=(basic_vec<T, N>& lhs, basic_vec<T, N> rhs)
{
    lhs = detail::map_components(std::divides<>{}, lhs, rhs);
    return lhs;
}

template <std::integral T, std::size_t N, std::integral S = T>
constexpr basic_vec<T, N>& operator%=(basic_vec<T, N>& lhs, S rhs)
{
    lhs = detail::map_components(std::bind_back(std::modulus<>{}, static_cast<T>(rhs)), lhs);
    return lhs;
}

template <std::integral T, std::size_t N>
constexpr basic_vec<T, N>& operator%=(basic_vec<T, N>& lhs, basic_vec<T, N> rhs)
{
    lhs = detail::map_components(std::modulus<>{}, lhs, rhs);
    return lhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> operator+(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return lhs += rhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> operator-(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return lhs -= rhs;
}

template <typename T, std::size_t N, detail::vector_scalar<T> S = T>
constexpr basic_vec<T, N> operator*(basic_vec<T, N> lhs, S rhs)
{
    return lhs *= rhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> operator*(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return lhs *= rhs;
}

template <typename T, std::size_t N, detail::vector_scalar<T> S = T>
constexpr basic_vec<T, N> operator*(S lhs, basic_vec<T, N> rhs)
{
    return rhs *= lhs;
}

template <typename T, std::size_t N, detail::vector_scalar<T> S = T>
constexpr basic_vec<T, N> operator/(basic_vec<T, N> lhs, S rhs)
{
    return lhs /= rhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> operator/(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return lhs /= rhs;
}

template <std::integral T, std::size_t N, std::integral S = T>
constexpr basic_vec<T, N> operator%(basic_vec<T, N> lhs, S rhs)
{
    return lhs %= rhs;
}

template <std::integral T, std::size_t N>
constexpr basic_vec<T, N> operator%(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return lhs %= rhs;
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> min(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return detail::map_components([](T left, T right)
    {
        return std::min(left, right);
    }, lhs, rhs);
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> max(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return detail::map_components([](T left, T right)
    {
        return std::max(left, right);
    }, lhs, rhs);
}

template <typename T, std::size_t N>
constexpr basic_vec<T, N> clamp(basic_vec<T, N> value, basic_vec<T, N> lower, basic_vec<T, N> upper)
{
    return detail::map_components([](T component, T low, T high)
    {
        return std::clamp(component, low, high);
    }, value, lower, upper);
}

template <typename T, std::size_t N>
requires(!std::unsigned_integral<T>)
constexpr basic_vec<T, N> abs(basic_vec<T, N> value)
{
    return detail::map_components([](T component)
    {
        if constexpr (std::floating_point<T>)
        {
            return std::abs(component);
        }
        else
        {
            return component < 0 ? -component : component;
        }
    }, value);
}
} // namespace nori::math
