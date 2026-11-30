#include <algorithm>
#include <cmath>

#include <nori/core/quaternion.hpp>

namespace
{
nori::core::quat blend(nori::core::quat from, nori::core::quat to, float a, float b) noexcept
{
    return {
        a * from.x + b * to.x,
        a * from.y + b * to.y,
        a * from.z + b * to.z,
        a * from.w + b * to.w
    };
}
} // namespace

namespace nori::core
{
quat::quat(vec3 axis, float radians) noexcept
    : x{axis.x * std::sin(radians * 0.5f)}, y{axis.y * std::sin(radians * 0.5f)}, z{axis.z * std::sin(radians * 0.5f)}, w{std::cos(radians * 0.5f)}
{
}

quat::quat(vec3 euler_angles) noexcept
    : quat{quat{{0.0f, 0.0f, 1.0f}, euler_angles.z} * quat{{0.0f, 1.0f, 0.0f}, euler_angles.y} * quat{{1.0f, 0.0f, 0.0f}, euler_angles.x}}
{
}

quat::quat(vec3 from, vec3 to) noexcept
    : quat{}
{
    const vec3 normal{cross(from, to)};
    const float sine{length(normal)};
    const float cosine{dot(from, to)};
    if (sine != 0.0f)
    {
        *this = quat{normal / sine, std::atan2(sine, cosine)};
        return;
    }
    if (cosine < 0.0f)
    {
        const vec3 basis{std::abs(from.x) <= std::abs(from.y) && std::abs(from.x) <= std::abs(from.z) ? vec3{1.0f, 0.0f, 0.0f} :
            (std::abs(from.y) <= std::abs(from.z) ? vec3{0.0f, 1.0f, 0.0f} : vec3{0.0f, 0.0f, 1.0f})};
        const vec3 perpendicular{normalize(cross(from, basis))};
        *this = quat{perpendicular.x, perpendicular.y, perpendicular.z, 0.0f};
    }
}

float length(quat value) noexcept
{
    return std::sqrt(length_squared(value));
}

quat normalize(quat value) noexcept
{
    const float len{length(value)};
    return {value.x / len, value.y / len, value.z / len, value.w / len};
}

quat inverse(quat value) noexcept
{
    const float squared{length_squared(value)};
    return {-value.x / squared, -value.y / squared, -value.z / squared, value.w / squared};
}

vec3 rotate(quat rotation, vec3 value) noexcept
{
    const vec3 imaginary{rotation.x, rotation.y, rotation.z};
    const vec3 offset{cross(imaginary, value) * 2.0f};
    return value + offset * rotation.w + cross(imaginary, offset);
}

quat nlerp(quat from, quat to, float t) noexcept
{
    if (dot(from, to) < 0.0f)
    {
        to = -to;
    }
    return normalize(blend(from, to, 1.0f - t, t));
}

quat slerp(quat from, quat to, float t) noexcept
{
    float cosine{dot(from, to)};
    if (cosine < 0.0f)
    {
        to = -to;
        cosine = -cosine;
    }
    if (cosine > 0.9995f)
    {
        return nlerp(from, to, t);
    }
    const float theta{std::acos(std::clamp(cosine, 0.0f, 1.0f))};
    const float sine{std::sin(theta)};
    return normalize(blend(from, to, std::sin((1.0f - t) * theta) / sine, std::sin(t * theta) / sine));
}

vec3 axis(quat value) noexcept
{
    const vec3 imaginary{value.x, value.y, value.z};
    const float len{length(imaginary)};
    return len == 0.0f ? vec3{1.0f, 0.0f, 0.0f} : imaginary / len;
}

float angle(quat value) noexcept
{
    return 2.0f * std::atan2(length(vec3{value.x, value.y, value.z}), value.w);
}

mat4 to_mat4(quat value) noexcept
{
    const vec3 x{rotate(value, {1.0f, 0.0f, 0.0f})};
    const vec3 y{rotate(value, {0.0f, 1.0f, 0.0f})};
    const vec3 z{rotate(value, {0.0f, 0.0f, 1.0f})};
    return {
        x.x, x.y, x.z, 0.0f,
        y.x, y.y, y.z, 0.0f,
        z.x, z.y, z.z, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
}

quat to_quat(const mat4& value) noexcept
{
    const float trace{value.m11 + value.m22 + value.m33};
    if (trace > 0.0f)
    {
        const float s{2.0f * std::sqrt(1.0f + trace)};
        return normalize(quat{(value.m23 - value.m32) / s, (value.m31 - value.m13) / s, (value.m12 - value.m21) / s, s * 0.25f});
    }
    if (value.m11 >= value.m22 && value.m11 >= value.m33)
    {
        const float s{2.0f * std::sqrt(1.0f + value.m11 - value.m22 - value.m33)};
        return normalize(quat{s * 0.25f, (value.m12 + value.m21) / s, (value.m13 + value.m31) / s, (value.m23 - value.m32) / s});
    }
    if (value.m22 >= value.m33)
    {
        const float s{2.0f * std::sqrt(1.0f + value.m22 - value.m11 - value.m33)};
        return normalize(quat{(value.m12 + value.m21) / s, s * 0.25f, (value.m23 + value.m32) / s, (value.m31 - value.m13) / s});
    }
    const float s{2.0f * std::sqrt(1.0f + value.m33 - value.m11 - value.m22)};
    return normalize(quat{(value.m13 + value.m31) / s, (value.m23 + value.m32) / s, s * 0.25f, (value.m12 - value.m21) / s});
}

vec3 to_euler(quat value) noexcept
{
    const mat4 rotation{to_mat4(value)};
    const float cosine_y{std::hypot(rotation.m11, rotation.m12)};
    const float y{std::atan2(-rotation.m13, cosine_y)};
    if (cosine_y <= 1.0e-6f)
    {
        return {std::atan2(-rotation.m32, rotation.m22), y, 0.0f};
    }
    return {std::atan2(rotation.m23, rotation.m33), y, std::atan2(rotation.m12, rotation.m11)};
}
} // namespace nori::core
