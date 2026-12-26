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

bool is_valid_shape(const nori::math::collision_shape& shape)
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

std::optional<impact> sweep_intervals(const nori::math::collision_shape& a, nori::math::dvec3 movement, const nori::math::collision_shape& b)
{
    const nori::math::separating_axes axes{candidate_axes(a, b)};
    impact entry{-std::numeric_limits<double>::infinity(), {}};
    double exit{1.0};
    for (std::size_t i{0}; i < axes.count; ++i)
    {
        const nori::math::dvec3 axis{axes.values[i]};
        const double center{dot(a.center - b.center, axis)};
        const double half{extent(a, axis) + extent(b, axis)};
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

std::optional<impact> sweep_rounded(const nori::math::collision_shape& a, nori::math::dvec3 movement, const nori::math::collision_shape& b)
{
    const double radius{a.radius + b.radius};
    std::optional<impact> best;
    visit_features(a, b, [&](const nori::math::feature& part)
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

template <typename Hit, typename Vec, typename A, typename B>
std::optional<Hit> sweep_query(const A& moving, Vec displacement, const B& target)
{
    if (const auto initial = contact(moving, target))
    {
        return Hit{0.0f, initial->point, initial->normal, initial->penetration};
    }
    if (displacement == Vec{})
    {
        return std::nullopt;
    }

    const nori::math::collision_shape a{nori::math::make_shape(moving)};
    const nori::math::collision_shape b{nori::math::make_shape(target)};
    if (!is_valid_shape(a) || !is_valid_shape(b))
    {
        return std::nullopt;
    }

    const nori::math::dvec3 movement{nori::math::widen(displacement)};
    const std::optional<impact> hit{a.radius + b.radius > 0.0 ? sweep_rounded(a, movement, b) : sweep_intervals(a, movement, b)};
    if (!hit)
    {
        return std::nullopt;
    }
    const nori::math::dvec3 point{contact_point(a, b, movement * hit->fraction, hit->normal)};
    return Hit{static_cast<float>(hit->fraction), nori::math::narrow<Vec>(point), nori::math::narrow<Vec>(hit->normal), 0.0f};
}
} // namespace

namespace nori::math
{
std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const circle& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const aabb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const circle& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const obb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const circle& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const capsule2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const circle& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const aabb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const obb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const aabb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const capsule2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const aabb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const obb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const capsule2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const obb2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const capsule2& target)
{
    return sweep_query<sweep_hit2, vec2>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const sphere& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const aabb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const sphere& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const obb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const sphere& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const capsule3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const sphere& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const aabb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const obb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const aabb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const capsule3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const aabb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const obb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const capsule3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const obb3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}

std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const capsule3& target)
{
    return sweep_query<sweep_hit3, vec3>(moving, displacement, target);
}
} // namespace nori::math
