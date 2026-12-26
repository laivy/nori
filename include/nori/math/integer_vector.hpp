#pragma once
#include <cstdint>

#include <nori/math/basic_vector.hpp>

namespace nori::math
{
using ivec2 = basic_vec<std::int32_t, 2>;
using ivec3 = basic_vec<std::int32_t, 3>;
using ivec4 = basic_vec<std::int32_t, 4>;

using uvec2 = basic_vec<std::uint32_t, 2>;
using uvec3 = basic_vec<std::uint32_t, 3>;
using uvec4 = basic_vec<std::uint32_t, 4>;
} // namespace nori::math
