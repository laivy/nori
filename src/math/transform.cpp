#include <cmath>

#include <nori/math/transform.hpp>

namespace nori::math
{
transform compose_transform(const transform& parent, const transform& relative)
{
    return transform{
        transform_point(relative.position, parent),
        parent.rotation * relative.rotation,
        parent.scale * relative.scale
    };
}

transform relative_to(const transform& world, const transform& parent)
{
    const quat inverse_rotation{conjugate(parent.rotation)};
    return transform{
        rotate(inverse_rotation, world.position - parent.position) / parent.scale,
        inverse_rotation * world.rotation,
        world.scale / parent.scale
    };
}

mat4 to_mat4(const transform& pose)
{
    const vec3 x{rotate(pose.rotation, {pose.scale.x, 0.0f, 0.0f})};
    const vec3 y{rotate(pose.rotation, {0.0f, pose.scale.y, 0.0f})};
    const vec3 z{rotate(pose.rotation, {0.0f, 0.0f, pose.scale.z})};
    return mat4{
        x.x, x.y, x.z, 0.0f,
        y.x, y.y, y.z, 0.0f,
        z.x, z.y, z.z, 0.0f,
        pose.position.x, pose.position.y, pose.position.z, 1.0f
    };
}

transform lerp(const transform& from, const transform& to, float t)
{
    return transform{lerp(from.position, to.position, t), slerp(from.rotation, to.rotation, t), lerp(from.scale, to.scale, t)};
}

vec3 transform_point(vec3 value, const transform& pose)
{
    return transform_vector(value, pose) + pose.position;
}

vec3 transform_vector(vec3 value, const transform& pose)
{
    return rotate(pose.rotation, value * pose.scale);
}

std::optional<transform> to_transform(const mat4& value)
{
    if (value.m14 != 0.0f || value.m24 != 0.0f || value.m34 != 0.0f || value.m44 != 1.0f || !std::isfinite(value.m41) || !std::isfinite(value.m42) || !std::isfinite(value.m43))
    {
        return std::nullopt;
    }
    const vec3 row_x{value.m11, value.m12, value.m13};
    const vec3 row_y{value.m21, value.m22, value.m23};
    const vec3 row_z{value.m31, value.m32, value.m33};
    vec3 scale{std::hypot(row_x.x, row_x.y, row_x.z), std::hypot(row_y.x, row_y.y, row_y.z), std::hypot(row_z.x, row_z.y, row_z.z)};
    const auto is_valid_scale = [](float component)
    {
        return component > 0.0f && std::isfinite(component);
    };
    if (!is_valid_scale(scale.x) || !is_valid_scale(scale.y) || !is_valid_scale(scale.z))
    {
        return std::nullopt;
    }
    vec3 x{normalize(row_x)};
    const vec3 y{normalize(row_y)};
    const vec3 z{normalize(row_z)};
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
} // namespace nori::math
