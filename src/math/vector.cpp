#include <algorithm>
#include <cmath>

#include <nori/math/vector.hpp>

namespace nori::math
{
float length(vec2 value) noexcept
{
    return std::sqrt(length_squared(value));
}

float length(vec3 value) noexcept
{
    return std::sqrt(length_squared(value));
}

float length(vec4 value) noexcept
{
    return std::sqrt(length_squared(value));
}

vec2 normalize(vec2 value) noexcept
{
    const float magnitude{std::max(std::abs(value.x), std::abs(value.y))};
    if (magnitude == 0.0f)
    {
        return {};
    }
    const vec2 scaled{value / magnitude};
    return scaled / length(scaled);
}

vec3 normalize(vec3 value) noexcept
{
    const float magnitude{std::max({std::abs(value.x), std::abs(value.y), std::abs(value.z)})};
    if (magnitude == 0.0f)
    {
        return {};
    }
    const vec3 scaled{value / magnitude};
    return scaled / length(scaled);
}

vec4 normalize(vec4 value) noexcept
{
    const float magnitude{std::max({std::abs(value.x), std::abs(value.y), std::abs(value.z), std::abs(value.w)})};
    if (magnitude == 0.0f)
    {
        return {};
    }
    const vec4 scaled{value / magnitude};
    return scaled / length(scaled);
}

float distance(vec2 lhs, vec2 rhs) noexcept
{
    return length(lhs - rhs);
}

float distance(vec3 lhs, vec3 rhs) noexcept
{
    return length(lhs - rhs);
}

float distance(vec4 lhs, vec4 rhs) noexcept
{
    return length(lhs - rhs);
}
}
