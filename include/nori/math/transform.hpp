#pragma once
#include <optional>

#include <nori/math/matrix.hpp>
#include <nori/math/quaternion.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
struct transform
{
    constexpr bool operator==(const transform&) const = default;

    static const transform identity;

    vec3 position;
    quat rotation;
    vec3 scale;
};

inline constexpr transform transform::identity{
    .position = {0.0f, 0.0f, 0.0f},
    .rotation = quat::identity,
    .scale = {1.0f, 1.0f, 1.0f}
};

transform compose_transform(const transform& parent, const transform& relative);
transform relative_to(const transform& world, const transform& parent);
mat4 to_mat4(const transform& pose);

transform lerp(const transform& from, const transform& to, float t);

vec3 transform_point(vec3 value, const transform& pose);
vec3 transform_direction(vec3 value, const transform& pose);

std::optional<transform> to_transform(const mat4& value);
} // namespace nori::math
