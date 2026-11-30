#include <nori/core/transform.hpp>

namespace
{
nori::core::vec3 product(nori::core::vec3 a, nori::core::vec3 b)
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

nori::core::vec3 quotient(nori::core::vec3 a, nori::core::vec3 b)
{
    return {a.x / b.x, a.y / b.y, a.z / b.z};
}
} // namespace

namespace nori::core
{
transform compose_transform(const transform& parent, const transform& relative)
{
    return {
        parent.position + rotate(parent.rotation, product(parent.scale, relative.position)),
        parent.rotation * relative.rotation,
        product(parent.scale, relative.scale)
    };
}

transform relative_to(const transform& world, const transform& parent)
{
    const quat inverse_rotation{conjugate(parent.rotation)};
    return {
        quotient(rotate(inverse_rotation, world.position - parent.position), parent.scale),
        inverse_rotation * world.rotation,
        quotient(world.scale, parent.scale)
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
} // namespace nori::core
