#pragma once
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <type_traits>

#include <nori/math/basic_vector.hpp>

namespace nori::math::detail
{
template <std::floating_point T, std::size_t N>
constexpr T max_abs_component(basic_vec<T, N> value)
{
    const basic_vec<T, N> magnitudes{abs(value)};
    T largest{std::max(magnitudes.x, magnitudes.y)};
    if constexpr (N >= 3)
    {
        largest = std::max(largest, magnitudes.z);
    }
    if constexpr (N == 4)
    {
        largest = std::max(largest, magnitudes.w);
    }
    return largest;
}
} // namespace nori::math::detail

namespace nori::math
{
using vec2 = basic_vec<float, 2>;
using vec3 = basic_vec<float, 3>;
using vec4 = basic_vec<float, 4>;

using dvec2 = basic_vec<double, 2>;
using dvec3 = basic_vec<double, 3>;
using dvec4 = basic_vec<double, 4>;

template <std::floating_point T, std::size_t N>
constexpr T dot(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    T sum{lhs.x * rhs.x + lhs.y * rhs.y};
    if constexpr (N >= 3)
    {
        sum += lhs.z * rhs.z;
    }
    if constexpr (N == 4)
    {
        sum += lhs.w * rhs.w;
    }
    return sum;
}

template <std::floating_point T>
constexpr basic_vec<T, 3> cross(basic_vec<T, 3> lhs, basic_vec<T, 3> rhs)
{
    return basic_vec<T, 3>{
        lhs.y * rhs.z - lhs.z * rhs.y,
        lhs.z * rhs.x - lhs.x * rhs.z,
        lhs.x * rhs.y - lhs.y * rhs.x,
    };
}

template <std::floating_point T, std::size_t N>
constexpr T length_squared(basic_vec<T, N> value)
{
    return dot(value, value);
}

template <std::floating_point T, std::size_t N>
T length(basic_vec<T, N> value)
{
    return std::sqrt(length_squared(value));
}

template <std::floating_point T, std::size_t N>
basic_vec<T, N> normalize(basic_vec<T, N> value)
{
    const T magnitude{detail::max_abs_component(value)};
    if (magnitude == T{0})
    {
        return {};
    }
    const basic_vec<T, N> scaled{value / magnitude};
    return scaled / length(scaled);
}

template <std::floating_point T, std::size_t N>
constexpr T distance_squared(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return length_squared(lhs - rhs);
}

template <std::floating_point T, std::size_t N>
T distance(basic_vec<T, N> lhs, basic_vec<T, N> rhs)
{
    return length(lhs - rhs);
}

template <std::floating_point T, std::size_t N>
constexpr basic_vec<T, N> lerp(basic_vec<T, N> from, basic_vec<T, N> to, std::type_identity_t<T> t)
{
    return detail::map_components([&](T a, T b)
    {
        return std::lerp(a, b, t);
    }, from, to);
}

template <std::floating_point T, std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<T, N> reflect(basic_vec<T, N> incident, basic_vec<T, N> normal)
{
    return incident - normal * (T{2} * dot(incident, normal));
}

template <std::floating_point T, std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<T, N> project(basic_vec<T, N> value, basic_vec<T, N> direction)
{
    const basic_vec<T, N> scaled{direction / detail::max_abs_component(direction)};
    const T factor{dot(value, scaled / length_squared(scaled))};
    return scaled * factor;
}
} // namespace nori::math
