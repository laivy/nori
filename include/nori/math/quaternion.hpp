#pragma once
#include <nori/math/matrix.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
struct quat
{
    constexpr quat();
    constexpr quat(float x, float y, float z, float w);
    quat(vec3 axis, float radians);
    explicit quat(vec3 euler_angles);
    quat(vec3 from, vec3 to);

    constexpr bool operator==(const quat&) const = default;

    static const quat identity;

    float x;
    float y;
    float z;
    float w;
};

constexpr quat::quat() :
    quat{0.0f, 0.0f, 0.0f, 1.0f}
{
}

constexpr quat::quat(float x, float y, float z, float w) :
    x{x},
    y{y},
    z{z},
    w{w}
{
}

inline constexpr quat quat::identity{};

constexpr float dot(quat lhs, quat rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z + lhs.w * rhs.w;
}

constexpr float length_squared(quat value)
{
    return dot(value, value);
}

float length(quat value);
quat normalize(quat value);

constexpr quat conjugate(quat value)
{
    return quat{-value.x, -value.y, -value.z, value.w};
}

quat inverse(quat value);

constexpr quat operator-(quat value)
{
    return quat{-value.x, -value.y, -value.z, -value.w};
}

constexpr quat operator*(quat lhs, quat rhs)
{
    const vec3 a{lhs.x, lhs.y, lhs.z};
    const vec3 b{rhs.x, rhs.y, rhs.z};
    const vec3 v{a * rhs.w + b * lhs.w + cross(a, b)};
    return quat{v.x, v.y, v.z, lhs.w * rhs.w - dot(a, b)};
}

vec3 rotate(quat rotation, vec3 value);

quat nlerp(quat from, quat to, float t);
quat slerp(quat from, quat to, float t);

vec3 axis(quat value);
float angle(quat value);

mat4 to_mat4(quat value);
quat to_quat(const mat4& value);
vec3 to_euler(quat value);
} // namespace nori::math
