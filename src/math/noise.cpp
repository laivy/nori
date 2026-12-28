#include <array>
#include <bit>
#include <cmath>
#include <numbers>

#include <nori/math/noise.hpp>

namespace
{
constexpr float diagonal{std::numbers::sqrt2_v<float> * 0.5f};
constexpr std::array<nori::math::vec2, 8> gradients2{{
    {1, 0},
    {-1, 0},
    {0, 1},
    {0, -1},
    {diagonal, diagonal},
    {-diagonal, diagonal},
    {diagonal, -diagonal},
    {-diagonal, -diagonal},
}};
constexpr std::array<nori::math::vec3, 12> gradients3{{
    {diagonal, diagonal, 0},
    {-diagonal, diagonal, 0},
    {diagonal, -diagonal, 0},
    {-diagonal, -diagonal, 0},
    {diagonal, 0, diagonal},
    {-diagonal, 0, diagonal},
    {diagonal, 0, -diagonal},
    {-diagonal, 0, -diagonal},
    {0, diagonal, diagonal},
    {0, -diagonal, diagonal},
    {0, diagonal, -diagonal},
    {0, -diagonal, -diagonal},
}};

struct lattice_axis
{
    float base;
    float offset;
    float weight;
};

lattice_axis split_axis(float value)
{
    const float base{std::floor(value)};
    const float offset{value - base};
    const float t{offset < 0.5f ? offset : 1.0f - offset};
    const float fade{t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f)};
    return lattice_axis{base, offset, offset < 0.5f ? fade : 1.0f - fade};
}

std::uint32_t hash_coordinate(std::uint32_t seed, float coordinate)
{
    std::uint32_t value{seed ^ std::bit_cast<std::uint32_t>(coordinate == 0.0f ? 0.0f : coordinate)};
    value ^= value >> 16;
    value *= 0x85EBCA6Bu;
    value ^= value >> 13;
    value *= 0xC2B2AE35u;
    return value ^ (value >> 16);
}

template <typename Gradient>
float sample_plane(const lattice_axis& x, const lattice_axis& y, std::uint32_t seed, const Gradient& gradient)
{
    const auto sample_row = [&](float row, float dy)
    {
        const std::uint32_t hash{hash_coordinate(seed, row)};
        const float left{gradient(hash_coordinate(hash, x.base), x.offset, dy)};
        const float right{gradient(hash_coordinate(hash, x.base + 1.0f), x.offset - 1.0f, dy)};
        return std::lerp(left, right, x.weight);
    };
    return std::lerp(sample_row(y.base, y.offset), sample_row(y.base + 1.0f, y.offset - 1.0f), y.weight);
}
} // namespace

namespace nori::math
{
float perlin_noise(vec2 position, std::uint32_t seed)
{
    return sample_plane(split_axis(position.x), split_axis(position.y), seed, [](std::uint32_t hash, float dx, float dy)
    {
        return dot(gradients2[hash % gradients2.size()], vec2{dx, dy});
    });
}

float perlin_noise(vec3 position, std::uint32_t seed)
{
    const lattice_axis x{split_axis(position.x)};
    const lattice_axis y{split_axis(position.y)};
    const lattice_axis z{split_axis(position.z)};
    const auto sample_layer = [&](float layer, float dz)
    {
        return sample_plane(x, y, hash_coordinate(seed, layer), [&](std::uint32_t hash, float dx, float dy)
        {
            return dot(gradients3[hash % gradients3.size()], vec3{dx, dy, dz});
        });
    };
    return std::lerp(sample_layer(z.base, z.offset), sample_layer(z.base + 1.0f, z.offset - 1.0f), z.weight);
}
} // namespace nori::math
