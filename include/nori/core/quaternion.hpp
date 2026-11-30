#pragma once
#include <nori/core/matrix.hpp>
#include <nori/core/vector.hpp>

namespace nori::core
{
struct quat
{
    constexpr quat() noexcept;
    constexpr quat(float x, float y, float z, float w) noexcept;
    // axis must be a unit vector
    quat(vec3 axis, float radians) noexcept;
    // Extrinsic X, Y, Z rotations in radians
    explicit quat(vec3 euler_angles) noexcept;
    // from and to must be unit vectors; antiparallel directions use an arbitrary perpendicular axis
    quat(vec3 from, vec3 to) noexcept;

    constexpr bool operator==(const quat&) const noexcept = default;

    float x;
    float y;
    float z;
    float w;

    static const quat identity;
};

constexpr quat::quat() noexcept
    : quat{0.0f, 0.0f, 0.0f, 1.0f}
{
}

constexpr quat::quat(float x, float y, float z, float w) noexcept
    : x{x}, y{y}, z{z}, w{w}
{
}

inline constexpr quat quat::identity{};

[[nodiscard]] constexpr float dot(quat lhs, quat rhs) noexcept
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z + lhs.w * rhs.w;
}

[[nodiscard]] constexpr float length_squared(quat value) noexcept
{
    return dot(value, value);
}

[[nodiscard]] float length(quat value) noexcept;
// value must be nonzero
[[nodiscard]] quat normalize(quat value) noexcept;

[[nodiscard]] constexpr quat conjugate(quat value) noexcept
{
    return {-value.x, -value.y, -value.z, value.w};
}

// value must be nonzero
[[nodiscard]] quat inverse(quat value) noexcept;

[[nodiscard]] constexpr quat operator-(quat value) noexcept
{
    return {-value.x, -value.y, -value.z, -value.w};
}

// Hamilton product; for rotations, rhs is applied before lhs
[[nodiscard]] constexpr quat operator*(quat lhs, quat rhs) noexcept
{
    const vec3 a{lhs.x, lhs.y, lhs.z};
    const vec3 b{rhs.x, rhs.y, rhs.z};
    const vec3 v{a * rhs.w + b * lhs.w + cross(a, b)};
    return {v.x, v.y, v.z, lhs.w * rhs.w - dot(a, b)};
}

// rotation must be a unit quaternion
[[nodiscard]] vec3 rotate(quat rotation, vec3 value) noexcept;

// from and to must be unit quaternions, t in [0, 1]; shortest path
[[nodiscard]] quat nlerp(quat from, quat to, float t) noexcept;
[[nodiscard]] quat slerp(quat from, quat to, float t) noexcept;

// value must be a unit quaternion; the identity axis is +X
[[nodiscard]] vec3 axis(quat value) noexcept;
// value must be a unit quaternion; angle in [0, 2*pi]
[[nodiscard]] float angle(quat value) noexcept;

// value must be a unit quaternion
[[nodiscard]] mat4 to_mat4(quat value) noexcept;
// value must be a pure proper rotation matrix in the row-vector convention
[[nodiscard]] quat to_quat(const mat4& value) noexcept;
// value must be a unit quaternion; extrinsic X, Y, Z in radians; Z is zero at gimbal lock
[[nodiscard]] vec3 to_euler(quat value) noexcept;
} // namespace nori::core
