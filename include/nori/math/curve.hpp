#pragma once
#include <cstddef>
#include <type_traits>

#include <nori/math/vector.hpp>

namespace nori::math
{
template <std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<float, N> bezier(basic_vec<float, N> start, std::type_identity_t<basic_vec<float, N>> control, std::type_identity_t<basic_vec<float, N>> end, float t)
{
    return lerp(lerp(start, control, t), lerp(control, end, t), t);
}

template <std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<float, N> bezier(basic_vec<float, N> start, std::type_identity_t<basic_vec<float, N>> control0, std::type_identity_t<basic_vec<float, N>> control1, std::type_identity_t<basic_vec<float, N>> end, float t)
{
    return bezier(lerp(start, control0, t), lerp(control0, control1, t), lerp(control1, end, t), t);
}

template <std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<float, N> hermite(basic_vec<float, N> start, std::type_identity_t<basic_vec<float, N>> tangent0, std::type_identity_t<basic_vec<float, N>> end, std::type_identity_t<basic_vec<float, N>> tangent1, float t)
{
    const float weight{t * t * (3.0f - 2.0f * t)};
    return lerp(start, end, weight) + lerp(tangent0, -tangent1, t) * (t * (1.0f - t));
}

template <std::size_t N>
requires(N == 2 || N == 3)
constexpr basic_vec<float, N> catmull_rom(basic_vec<float, N> previous, std::type_identity_t<basic_vec<float, N>> start, std::type_identity_t<basic_vec<float, N>> end, std::type_identity_t<basic_vec<float, N>> next, float t)
{
    return hermite(start, end * 0.5f - previous * 0.5f, end, next * 0.5f - start * 0.5f, t);
}
} // namespace nori::math
