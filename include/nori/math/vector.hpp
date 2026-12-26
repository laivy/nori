#pragma once
#include <algorithm>
#include <cmath>

#include <nori/math/basic_vector.hpp>

namespace nori::math
{
using vec2 = basic_vec<float, 2>;
using vec3 = basic_vec<float, 3>;
using vec4 = basic_vec<float, 4>;

constexpr float dot(vec2 lhs, vec2 rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y;
}

constexpr float dot(vec3 lhs, vec3 rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

constexpr float dot(vec4 lhs, vec4 rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z + lhs.w * rhs.w;
}

constexpr vec3 cross(vec3 lhs, vec3 rhs)
{
    return vec3{
        lhs.y * rhs.z - lhs.z * rhs.y,
        lhs.z * rhs.x - lhs.x * rhs.z,
        lhs.x * rhs.y - lhs.y * rhs.x,
    };
}

constexpr float length_squared(vec2 value)
{
    return dot(value, value);
}

constexpr float length_squared(vec3 value)
{
    return dot(value, value);
}

constexpr float length_squared(vec4 value)
{
    return dot(value, value);
}

float length(vec2 value);
float length(vec3 value);
float length(vec4 value);

vec2 normalize(vec2 value);
vec3 normalize(vec3 value);
vec4 normalize(vec4 value);

constexpr float distance_squared(vec2 lhs, vec2 rhs)
{
    return length_squared(lhs - rhs);
}

constexpr float distance_squared(vec3 lhs, vec3 rhs)
{
    return length_squared(lhs - rhs);
}

constexpr float distance_squared(vec4 lhs, vec4 rhs)
{
    return length_squared(lhs - rhs);
}

float distance(vec2 lhs, vec2 rhs);
float distance(vec3 lhs, vec3 rhs);
float distance(vec4 lhs, vec4 rhs);

constexpr vec2 lerp(vec2 from, vec2 to, float t)
{
    return vec2{std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t)};
}

constexpr vec3 lerp(vec3 from, vec3 to, float t)
{
    return vec3{std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t), std::lerp(from.z, to.z, t)};
}

constexpr vec4 lerp(vec4 from, vec4 to, float t)
{
    return vec4{std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t), std::lerp(from.z, to.z, t), std::lerp(from.w, to.w, t)};
}

constexpr vec2 reflect(vec2 incident, vec2 normal)
{
    return incident - normal * (2.0f * dot(incident, normal));
}

constexpr vec3 reflect(vec3 incident, vec3 normal)
{
    return incident - normal * (2.0f * dot(incident, normal));
}

constexpr vec2 project(vec2 value, vec2 direction)
{
    const float magnitude{std::max(std::abs(direction.x), std::abs(direction.y))};
    const vec2 scaled{direction / magnitude};
    const float factor{dot(value, scaled / length_squared(scaled))};
    return scaled * factor;
}

constexpr vec3 project(vec3 value, vec3 direction)
{
    const float magnitude{std::max({std::abs(direction.x), std::abs(direction.y), std::abs(direction.z)})};
    const vec3 scaled{direction / magnitude};
    const float factor{dot(value, scaled / length_squared(scaled))};
    return scaled * factor;
}
} // namespace nori::math
