#pragma once
#include <nori/core/matrix.hpp>
#include <nori/core/quaternion.hpp>
#include <nori/core/vector.hpp>

namespace nori::core
{
struct transform
{
    vec3 position;
    quat rotation;
    vec3 scale;

    static const transform identity;
};

inline constexpr transform transform::identity{
    .position = {0.0f, 0.0f, 0.0f},
    .rotation = quat::identity,
    .scale = {1.0f, 1.0f, 1.0f}
};

// TRS operations require unit quaternions. Composition does not represent shear
// produced by non-uniform scale combined with relative rotation.
[[nodiscard]] transform compose_transform(const transform& parent, const transform& relative);
// Parent scale components must be nonzero.
[[nodiscard]] transform relative_to(const transform& world, const transform& parent);
// pose.rotation must be a unit quaternion.
[[nodiscard]] mat4 to_mat4(const transform& pose);
} // namespace nori::core
