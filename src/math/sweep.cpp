#include <algorithm>
#include <limits>

#include <nori/math/intersection.hpp>

#include "collision.hpp"

namespace
{
struct impact
{
    double fraction;
    nori::math::dvec3 normal;
};

bool is_valid_shape(const nori::math::detail::collision_shape& shape)
{
    for (std::size_t i{0}; i < shape.count; ++i)
    {
        if (shape.axes[i].half < 0.0)
        {
            return false;
        }
    }
    return shape.radius >= 0.0;
}

std::optional<impact> sweep_intervals(const nori::math::detail::collision_shape& a, nori::math::dvec3 movement, const nori::math::detail::collision_shape& b)
{
    const nori::math::detail::separating_axes axes{nori::math::detail::candidate_axes(a, b)};
    impact entry{-std::numeric_limits<double>::infinity(), {}};
    double exit{1.0};
    for (std::size_t i{0}; i < axes.count; ++i)
    {
        const nori::math::dvec3 axis{axes.values[i]};
        const double center{dot(a.center - b.center, axis)};
        const double half{nori::math::detail::extent(a, axis) + nori::math::detail::extent(b, axis)};
        const double speed{dot(movement, axis)};
        if (speed == 0.0)
        {
            if (std::abs(center) > half)
            {
                return std::nullopt;
            }
            continue;
        }
        const double t1{(-half - center) / speed};
        const double t2{(half - center) / speed};
        const double first{std::min(t1, t2)};
        if (first > entry.fraction)
        {
            entry = impact{first, speed < 0.0 ? axis : -axis};
        }
        exit = std::min(exit, std::max(t1, t2));
        if (entry.fraction > exit || exit < 0.0)
        {
            return std::nullopt;
        }
    }
    if (entry.fraction < 0.0)
    {
        return std::nullopt;
    }
    return entry;
}

std::optional<impact> sweep_rounded(const nori::math::detail::collision_shape& a, nori::math::dvec3 movement, const nori::math::detail::collision_shape& b)
{
    const double radius{a.radius + b.radius};
    std::optional<impact> best;
    nori::math::detail::visit_features(a, b, [&](const nori::math::detail::feature& part)
    {
        const nori::math::dvec3 delta{a.center - b.center - part.center};
        const nori::math::dvec3 offset{part.perpendicular(delta)};
        const nori::math::dvec3 velocity{part.perpendicular(movement)};
        const double speed_sq{dot(velocity, velocity)};
        const double projection{dot(offset, velocity)};
        if (speed_sq == 0.0 || projection >= 0.0)
        {
            return;
        }

        const nori::math::dvec3 area{cross(offset, velocity)};
        const double discriminant{radius * radius * speed_sq - dot(area, area)};
        if (discriminant < 0.0)
        {
            return;
        }
        const double root{std::sqrt(discriminant)};
        const double t{(-projection - root) / speed_sq};
        if (t < 0.0 || t > 1.0 || (best && t >= best->fraction) || !part.contains_projection(delta + movement * t))
        {
            return;
        }
        const nori::math::dvec3 radial{cross(velocity, area) - velocity * root};
        best = impact{t, radial * (1.0 / (speed_sq * radius))};
    });
    return best;
}

template <typename Hit, typename Vec>
std::optional<Hit> compute_sweep(const nori::math::detail::collision_shape& a, Vec displacement, const nori::math::detail::collision_shape& b)
{
    if (!is_valid_shape(a) || !is_valid_shape(b))
    {
        return std::nullopt;
    }

    const nori::math::dvec3 movement{nori::math::detail::widen(displacement)};
    const std::optional<impact> hit{a.radius + b.radius > 0.0 ? sweep_rounded(a, movement, b) : sweep_intervals(a, movement, b)};
    if (!hit)
    {
        return std::nullopt;
    }
    const nori::math::dvec3 point{nori::math::detail::contact_point(a, b, movement * hit->fraction, hit->normal)};
    return Hit{static_cast<float>(hit->fraction), nori::math::detail::narrow<Vec>(point), nori::math::detail::narrow<Vec>(hit->normal), 0.0f};
}
} // namespace

namespace nori::math::detail
{
std::optional<sweep_hit2> sweep_shapes2(const collision_shape& a, vec2 displacement, const collision_shape& b)
{
    return compute_sweep<sweep_hit2>(a, displacement, b);
}

std::optional<sweep_hit3> sweep_shapes3(const collision_shape& a, vec3 displacement, const collision_shape& b)
{
    return compute_sweep<sweep_hit3>(a, displacement, b);
}
} // namespace nori::math::detail
