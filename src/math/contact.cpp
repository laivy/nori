#include <algorithm>
#include <limits>

#include <nori/math/intersection.hpp>

#include "collision.hpp"

namespace
{
struct separation
{
    nori::math::dvec3 normal;
    double depth;
};

separation minimum_separation(const nori::math::collision_shape& a, const nori::math::collision_shape& b)
{
    const nori::math::dvec3 delta{a.center - b.center};
    const nori::math::separating_axes axes{candidate_axes(a, b)};
    separation best{{}, std::numeric_limits<double>::infinity()};
    for (std::size_t i{0}; i < axes.count; ++i)
    {
        const nori::math::dvec3 axis{axes.values[i]};
        const double offset{dot(delta, axis)};
        const double depth{extent(a, axis) + extent(b, axis) - std::abs(offset)};
        if (depth < best.depth)
        {
            best = separation{offset < 0.0 ? -axis : axis, depth};
        }
    }

    const double radius{a.radius + b.radius};
    if (best.depth < 0.0 && radius > 0.0)
    {
        double closest_sq{std::numeric_limits<double>::infinity()};
        nori::math::dvec3 closest{};
        visit_features(a, b, [&](const nori::math::feature& part)
        {
            const nori::math::dvec3 v{delta - part.center};
            const nori::math::dvec3 offset{part.perpendicular(v)};
            const double squared{dot(offset, offset)};
            if (squared < closest_sq && part.contains_projection(v))
            {
                closest_sq = squared;
                closest = offset;
            }
        });
        if (closest_sq > 0.0)
        {
            const double distance{std::sqrt(closest_sq)};
            best = separation{closest * (1.0 / distance), -distance};
        }
    }
    best.depth = std::max(0.0, best.depth + radius);
    return best;
}

template <typename Hit, typename Vec, typename A, typename B>
std::optional<Hit> contact_query(const A& lhs, const B& rhs)
{
    if (!intersects(lhs, rhs))
    {
        return std::nullopt;
    }
    const nori::math::collision_shape a{nori::math::make_shape(lhs)};
    const nori::math::collision_shape b{nori::math::make_shape(rhs)};
    const separation result{minimum_separation(a, b)};
    const nori::math::dvec3 point{contact_point(a, b, result.normal * result.depth, result.normal)};
    return Hit{nori::math::narrow<Vec>(point), nori::math::narrow<Vec>(result.normal), static_cast<float>(result.depth)};
}
} // namespace

namespace nori::math
{
std::optional<contact2> contact(const circle& lhs, const circle& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const circle& lhs, const aabb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const aabb2& lhs, const circle& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const circle& lhs, const obb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const obb2& lhs, const circle& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const circle& lhs, const capsule2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const capsule2& lhs, const circle& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const aabb2& lhs, const aabb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const aabb2& lhs, const obb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const obb2& lhs, const aabb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const aabb2& lhs, const capsule2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const capsule2& lhs, const aabb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const obb2& lhs, const obb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const obb2& lhs, const capsule2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const capsule2& lhs, const obb2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact2> contact(const capsule2& lhs, const capsule2& rhs)
{
    return contact_query<contact2, vec2>(lhs, rhs);
}

std::optional<contact3> contact(const sphere& lhs, const sphere& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const sphere& lhs, const aabb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const aabb3& lhs, const sphere& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const sphere& lhs, const obb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const obb3& lhs, const sphere& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const sphere& lhs, const capsule3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const capsule3& lhs, const sphere& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const aabb3& lhs, const aabb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const aabb3& lhs, const obb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const obb3& lhs, const aabb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const aabb3& lhs, const capsule3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const capsule3& lhs, const aabb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const obb3& lhs, const obb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const obb3& lhs, const capsule3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const capsule3& lhs, const obb3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}

std::optional<contact3> contact(const capsule3& lhs, const capsule3& rhs)
{
    return contact_query<contact3, vec3>(lhs, rhs);
}
} // namespace nori::math
