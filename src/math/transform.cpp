#include <cmath>
#include <limits>

#include <nori/math/transform.hpp>

namespace nori::math
{
transform compose_transform(const transform& parent, const transform& relative)
{
    return {
        parent.position + rotate(parent.rotation, parent.scale * relative.position),
        parent.rotation * relative.rotation,
        parent.scale * relative.scale
    };
}

transform relative_to(const transform& world, const transform& parent)
{
    const quat inverse_rotation{conjugate(parent.rotation)};
    return {
        rotate(inverse_rotation, world.position - parent.position) / parent.scale,
        inverse_rotation * world.rotation,
        world.scale / parent.scale
    };
}

mat4 to_mat4(const transform& pose)
{
    const auto x{rotate(pose.rotation, {pose.scale.x, 0.0f, 0.0f})};
    const auto y{rotate(pose.rotation, {0.0f, pose.scale.y, 0.0f})};
    const auto z{rotate(pose.rotation, {0.0f, 0.0f, pose.scale.z})};
    return {
        x.x, x.y, x.z, 0.0f,
        y.x, y.y, y.z, 0.0f,
        z.x, z.y, z.z, 0.0f,
        pose.position.x, pose.position.y, pose.position.z, 1.0f
    };
}

transform lerp(const transform& from, const transform& to, float t) noexcept
{
    return {lerp(from.position, to.position, t), slerp(from.rotation, to.rotation, t), lerp(from.scale, to.scale, t)};
}

vec3 transform_point(vec3 value, const transform& pose) noexcept
{
    return transform_direction(value, pose) + pose.position;
}

vec3 transform_direction(vec3 value, const transform& pose) noexcept
{
    return rotate(pose.rotation, value * pose.scale);
}

std::optional<transform> to_transform(const mat4& value) noexcept
{
    if (value.m14 != 0.0f || value.m24 != 0.0f || value.m34 != 0.0f || value.m44 != 1.0f ||
        !std::isfinite(value.m41) || !std::isfinite(value.m42) || !std::isfinite(value.m43))
    {
        return std::nullopt;
    }
    const double sx{std::hypot(static_cast<double>(value.m11), static_cast<double>(value.m12), static_cast<double>(value.m13))};
    const double sy{std::hypot(static_cast<double>(value.m21), static_cast<double>(value.m22), static_cast<double>(value.m23))};
    const double sz{std::hypot(static_cast<double>(value.m31), static_cast<double>(value.m32), static_cast<double>(value.m33))};
    const auto valid_scale = [](double component)
    {
        return component > 0.0 && component <= std::numeric_limits<float>::max();
    };
    if (!valid_scale(sx) || !valid_scale(sy) || !valid_scale(sz))
    {
        return std::nullopt;
    }
    vec3 scale{static_cast<float>(sx), static_cast<float>(sy), static_cast<float>(sz)};
    vec3 x{static_cast<float>(value.m11 / sx), static_cast<float>(value.m12 / sx), static_cast<float>(value.m13 / sx)};
    const vec3 y{static_cast<float>(value.m21 / sy), static_cast<float>(value.m22 / sy), static_cast<float>(value.m23 / sy)};
    const vec3 z{static_cast<float>(value.m31 / sz), static_cast<float>(value.m32 / sz), static_cast<float>(value.m33 / sz)};
    constexpr float tolerance{1.0e-5f};
    if (std::abs(dot(x, y)) > tolerance || std::abs(dot(y, z)) > tolerance || std::abs(dot(z, x)) > tolerance)
    {
        return std::nullopt;
    }
    if (dot(cross(x, y), z) < 0.0f)
    {
        scale.x = -scale.x;
        x = -x;
    }
    const mat4 rotation_matrix{
        x.x, x.y, x.z, 0.0f,
        y.x, y.y, y.z, 0.0f,
        z.x, z.y, z.z, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    const quat rotation{to_quat(rotation_matrix)};
    const mat4 reconstructed{to_mat4(rotation)};
    const auto matches = [](vec3 lhs, vec3 rhs)
    {
        const vec3 error{abs(lhs - rhs)};
        return error.x <= tolerance && error.y <= tolerance && error.z <= tolerance;
    };
    if (!matches(x, {reconstructed.m11, reconstructed.m12, reconstructed.m13}) ||
        !matches(y, {reconstructed.m21, reconstructed.m22, reconstructed.m23}) ||
        !matches(z, {reconstructed.m31, reconstructed.m32, reconstructed.m33}))
    {
        return std::nullopt;
    }
    return transform{{value.m41, value.m42, value.m43}, rotation, scale};
}
}
