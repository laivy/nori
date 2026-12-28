#pragma once
#include <cstdint>

#include <nori/math/vector.hpp>

namespace nori::math
{
float perlin_noise(vec2 position, std::uint32_t seed = 0);
float perlin_noise(vec3 position, std::uint32_t seed = 0);
} // namespace nori::math
