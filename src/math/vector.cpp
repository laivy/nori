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
    const float len{length(value)};
    return len == 0.0f ? vec2{} : value / len;
}

vec3 normalize(vec3 value) noexcept
{
    const float len{length(value)};
    return len == 0.0f ? vec3{} : value / len;
}

vec4 normalize(vec4 value) noexcept
{
    const float len{length(value)};
    return len == 0.0f ? vec4{} : value / len;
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
