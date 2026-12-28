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

separation minimum_separation(const nori::math::detail::collision_shape& a, const nori::math::detail::collision_shape& b)
{
    const nori::math::dvec3 delta{a.center - b.center};
    const nori::math::detail::separating_axes axes{nori::math::detail::candidate_axes(a, b)};
    separation best{{}, std::numeric_limits<double>::infinity()};
    for (std::size_t i{0}; i < axes.count; ++i)
    {
        const nori::math::dvec3 axis{axes.values[i]};
        const double offset{dot(delta, axis)};
        const double depth{nori::math::detail::extent(a, axis) + nori::math::detail::extent(b, axis) - std::abs(offset)};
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
        nori::math::detail::visit_features(a, b, [&](const nori::math::detail::feature& part)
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

template <typename Hit, typename Vec>
Hit compute_contact(const nori::math::detail::collision_shape& a, const nori::math::detail::collision_shape& b)
{
    const separation result{minimum_separation(a, b)};
    const nori::math::dvec3 point{nori::math::detail::contact_point(a, b, result.normal * result.depth, result.normal)};
    return Hit{nori::math::detail::narrow<Vec>(point), nori::math::detail::narrow<Vec>(result.normal), static_cast<float>(result.depth)};
}
} // namespace

namespace nori::math::detail
{
contact2 contact_shapes2(const collision_shape& a, const collision_shape& b)
{
    return compute_contact<contact2, vec2>(a, b);
}

contact3 contact_shapes3(const collision_shape& a, const collision_shape& b)
{
    return compute_contact<contact3, vec3>(a, b);
}
} // namespace nori::math::detail
