#pragma once
#include <algorithm>
#include <limits>
#include <optional>

#include <nori/math/geometry.hpp>
#include <nori/math/vector.hpp>

namespace nori::math::detail
{
constexpr double collision_distance_squared(vec2 lhs, vec2 rhs)
{
    const double x{double{lhs.x} - rhs.x};
    const double y{double{lhs.y} - rhs.y};
    return x * x + y * y;
}

constexpr double collision_distance_squared(vec3 lhs, vec3 rhs)
{
    const double x{double{lhs.x} - rhs.x};
    const double y{double{lhs.y} - rhs.y};
    const double z{double{lhs.z} - rhs.z};
    return x * x + y * y + z * z;
}
} // namespace nori::math::detail

namespace nori::math
{
constexpr vec2 closest_point(const aabb2& box, vec2 point)
{
    return vec2{std::clamp(point.x, box.min.x, box.max.x), std::clamp(point.y, box.min.y, box.max.y)};
}

constexpr vec3 closest_point(const aabb3& box, vec3 point)
{
    return vec3{std::clamp(point.x, box.min.x, box.max.x), std::clamp(point.y, box.min.y, box.max.y), std::clamp(point.z, box.min.z, box.max.z)};
}

constexpr vec2 closest_point(const segment2& seg, vec2 point)
{
    const vec2 ab{seg.end - seg.start};
    const float len_sq{length_squared(ab)};
    if (len_sq == 0.0f)
    {
        return seg.start;
    }
    const float t{std::clamp(dot(point - seg.start, ab) / len_sq, 0.0f, 1.0f)};
    return seg.start + ab * t;
}

constexpr vec3 closest_point(const segment3& seg, vec3 point)
{
    const vec3 ab{seg.end - seg.start};
    const float len_sq{length_squared(ab)};
    if (len_sq == 0.0f)
    {
        return seg.start;
    }
    const float t{std::clamp(dot(point - seg.start, ab) / len_sq, 0.0f, 1.0f)};
    return seg.start + ab * t;
}

constexpr vec3 closest_point(const plane& p, vec3 point)
{
    const float len_sq{length_squared(p.normal)};
    if (len_sq == 0.0f)
    {
        return point;
    }
    return point - p.normal * ((dot(p.normal, point) + p.distance) / len_sq);
}

vec2 closest_point(const obb2& box, vec2 point);
vec3 closest_point(const obb3& box, vec3 point);
vec2 closest_point(const capsule2& cap, vec2 point);
vec3 closest_point(const capsule3& cap, vec3 point);

constexpr float distance_squared(const aabb2& box, vec2 point)
{
    return distance_squared(closest_point(box, point), point);
}

constexpr float distance_squared(const aabb3& box, vec3 point)
{
    return distance_squared(closest_point(box, point), point);
}

constexpr float distance_squared(const segment2& seg, vec2 point)
{
    return distance_squared(closest_point(seg, point), point);
}

constexpr float distance_squared(const segment3& seg, vec3 point)
{
    return distance_squared(closest_point(seg, point), point);
}

float distance_squared(const obb2& box, vec2 point);
float distance_squared(const obb3& box, vec3 point);
float distance_squared(const capsule2& cap, vec2 point);
float distance_squared(const capsule3& cap, vec3 point);

constexpr bool contains(const aabb2& box, vec2 point)
{
    return box.min.x < box.max.x && box.min.y < box.max.y && point.x >= box.min.x && point.x <= box.max.x && point.y >= box.min.y && point.y <= box.max.y;
}

constexpr bool contains(const aabb3& box, vec3 point)
{
    return is_valid(box) && point.x >= box.min.x && point.x <= box.max.x && point.y >= box.min.y && point.y <= box.max.y && point.z >= box.min.z && point.z <= box.max.z;
}

constexpr bool contains(const aabb2& outer, const aabb2& inner)
{
    return is_valid(outer) && is_valid(inner) && inner.min.x >= outer.min.x && inner.max.x <= outer.max.x && inner.min.y >= outer.min.y && inner.max.y <= outer.max.y;
}

constexpr bool contains(const aabb3& outer, const aabb3& inner)
{
    return is_valid(outer) && is_valid(inner) && inner.min.x >= outer.min.x && inner.max.x <= outer.max.x && inner.min.y >= outer.min.y && inner.max.y <= outer.max.y && inner.min.z >= outer.min.z && inner.max.z <= outer.max.z;
}

constexpr bool contains(const circle& c, vec2 point)
{
    return c.radius >= 0.0f && detail::collision_distance_squared(c.center, point) <= double{c.radius} * c.radius;
}

constexpr bool contains(const sphere& s, vec3 point)
{
    return s.radius >= 0.0f && detail::collision_distance_squared(s.center, point) <= double{s.radius} * s.radius;
}

constexpr bool contains(const capsule2& cap, vec2 point)
{
    return cap.radius >= 0.0f && distance_squared(cap.axis, point) <= cap.radius * cap.radius;
}

constexpr bool contains(const capsule3& cap, vec3 point)
{
    return cap.radius >= 0.0f && distance_squared(cap.axis, point) <= cap.radius * cap.radius;
}

bool contains(const obb2& box, vec2 point);
bool contains(const obb3& box, vec3 point);

constexpr bool intersects(const aabb2& lhs, const aabb2& rhs)
{
    return is_valid(lhs) && is_valid(rhs) && lhs.min.x <= rhs.max.x && lhs.max.x >= rhs.min.x && lhs.min.y <= rhs.max.y && lhs.max.y >= rhs.min.y;
}

constexpr bool intersects(const aabb3& lhs, const aabb3& rhs)
{
    return is_valid(lhs) && is_valid(rhs) && lhs.min.x <= rhs.max.x && lhs.max.x >= rhs.min.x && lhs.min.y <= rhs.max.y && lhs.max.y >= rhs.min.y && lhs.min.z <= rhs.max.z && lhs.max.z >= rhs.min.z;
}

constexpr bool intersects(const circle& lhs, const circle& rhs)
{
    if (lhs.radius < 0.0f || rhs.radius < 0.0f)
    {
        return false;
    }
    const double total_radius{double{lhs.radius} + rhs.radius};
    return detail::collision_distance_squared(lhs.center, rhs.center) <= total_radius * total_radius;
}

constexpr bool intersects(const sphere& lhs, const sphere& rhs)
{
    if (lhs.radius < 0.0f || rhs.radius < 0.0f)
    {
        return false;
    }
    const double total_radius{double{lhs.radius} + rhs.radius};
    return detail::collision_distance_squared(lhs.center, rhs.center) <= total_radius * total_radius;
}

constexpr bool intersects(const aabb2& box, const circle& c)
{
    return is_valid(box) && c.radius >= 0.0f && detail::collision_distance_squared(closest_point(box, c.center), c.center) <= double{c.radius} * c.radius;
}

constexpr bool intersects(const circle& c, const aabb2& box)
{
    return intersects(box, c);
}

constexpr bool intersects(const aabb3& box, const sphere& s)
{
    return is_valid(box) && s.radius >= 0.0f && detail::collision_distance_squared(closest_point(box, s.center), s.center) <= double{s.radius} * s.radius;
}

constexpr bool intersects(const sphere& s, const aabb3& box)
{
    return intersects(box, s);
}

constexpr bool intersects(const segment2& seg, const circle& c)
{
    return c.radius >= 0.0f && distance_squared(seg, c.center) <= c.radius * c.radius;
}

constexpr bool intersects(const circle& c, const segment2& seg)
{
    return intersects(seg, c);
}

constexpr bool intersects(const segment3& seg, const sphere& s)
{
    return s.radius >= 0.0f && distance_squared(seg, s.center) <= s.radius * s.radius;
}

constexpr bool intersects(const sphere& s, const segment3& seg)
{
    return intersects(seg, s);
}

bool intersects(const segment2& seg, const aabb2& box);
bool intersects(const aabb2& box, const segment2& seg);
bool intersects(const segment3& seg, const aabb3& box);
bool intersects(const aabb3& box, const segment3& seg);
bool intersects(const obb2& box, const segment2& seg);
bool intersects(const segment2& seg, const obb2& box);
bool intersects(const obb2& box, const circle& c);
bool intersects(const circle& c, const obb2& box);
bool intersects(const obb2& lhs, const aabb2& rhs);
bool intersects(const aabb2& rhs, const obb2& lhs);
bool intersects(const obb2& lhs, const obb2& rhs);
bool intersects(const obb3& box, const segment3& seg);
bool intersects(const segment3& seg, const obb3& box);
bool intersects(const obb3& box, const sphere& s);
bool intersects(const sphere& s, const obb3& box);
bool intersects(const obb3& lhs, const aabb3& rhs);
bool intersects(const aabb3& rhs, const obb3& lhs);
bool intersects(const obb3& lhs, const obb3& rhs);
bool intersects(const capsule2& cap, const segment2& seg);
bool intersects(const segment2& seg, const capsule2& cap);
bool intersects(const capsule2& cap, const circle& c);
bool intersects(const circle& c, const capsule2& cap);
bool intersects(const capsule2& cap, const aabb2& box);
bool intersects(const aabb2& box, const capsule2& cap);
bool intersects(const capsule2& cap, const obb2& box);
bool intersects(const obb2& box, const capsule2& cap);
bool intersects(const capsule2& lhs, const capsule2& rhs);
bool intersects(const capsule3& cap, const segment3& seg);
bool intersects(const segment3& seg, const capsule3& cap);
bool intersects(const capsule3& cap, const sphere& s);
bool intersects(const sphere& s, const capsule3& cap);
bool intersects(const capsule3& cap, const aabb3& box);
bool intersects(const aabb3& box, const capsule3& cap);
bool intersects(const capsule3& cap, const obb3& box);
bool intersects(const obb3& box, const capsule3& cap);
bool intersects(const capsule3& lhs, const capsule3& rhs);
bool intersects(const frustum& volume, const aabb3& box);
bool intersects(const aabb3& box, const frustum& volume);
bool intersects(const frustum& volume, const sphere& s);
bool intersects(const sphere& s, const frustum& volume);

float distance(const aabb2& box, vec2 point);
float distance(const aabb3& box, vec3 point);
float distance(const segment2& seg, vec2 point);
float distance(const segment3& seg, vec3 point);
float distance(const obb2& box, vec2 point);
float distance(const obb3& box, vec3 point);
float distance(const capsule2& cap, vec2 point);
float distance(const capsule3& cap, vec3 point);
float distance(const circle& c, vec2 point);
float distance(const sphere& s, vec3 point);
float distance(const plane& p, vec3 point);

std::optional<ray_hit2> raycast(const ray2& ray, const aabb2& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const obb2& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const capsule2& cap, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const circle& c, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const segment2& seg, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const aabb3& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const obb3& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const capsule3& cap, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const sphere& s, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const plane& p, float max_distance = std::numeric_limits<float>::infinity());

std::optional<contact2> contact(const circle& lhs, const circle& rhs);
std::optional<contact2> contact(const circle& lhs, const aabb2& rhs);
std::optional<contact2> contact(const aabb2& lhs, const circle& rhs);
std::optional<contact2> contact(const circle& lhs, const obb2& rhs);
std::optional<contact2> contact(const obb2& lhs, const circle& rhs);
std::optional<contact2> contact(const circle& lhs, const capsule2& rhs);
std::optional<contact2> contact(const capsule2& lhs, const circle& rhs);
std::optional<contact2> contact(const aabb2& lhs, const aabb2& rhs);
std::optional<contact2> contact(const aabb2& lhs, const obb2& rhs);
std::optional<contact2> contact(const obb2& lhs, const aabb2& rhs);
std::optional<contact2> contact(const aabb2& lhs, const capsule2& rhs);
std::optional<contact2> contact(const capsule2& lhs, const aabb2& rhs);
std::optional<contact2> contact(const obb2& lhs, const obb2& rhs);
std::optional<contact2> contact(const obb2& lhs, const capsule2& rhs);
std::optional<contact2> contact(const capsule2& lhs, const obb2& rhs);
std::optional<contact2> contact(const capsule2& lhs, const capsule2& rhs);
std::optional<contact3> contact(const sphere& lhs, const sphere& rhs);
std::optional<contact3> contact(const sphere& lhs, const aabb3& rhs);
std::optional<contact3> contact(const aabb3& lhs, const sphere& rhs);
std::optional<contact3> contact(const sphere& lhs, const obb3& rhs);
std::optional<contact3> contact(const obb3& lhs, const sphere& rhs);
std::optional<contact3> contact(const sphere& lhs, const capsule3& rhs);
std::optional<contact3> contact(const capsule3& lhs, const sphere& rhs);
std::optional<contact3> contact(const aabb3& lhs, const aabb3& rhs);
std::optional<contact3> contact(const aabb3& lhs, const obb3& rhs);
std::optional<contact3> contact(const obb3& lhs, const aabb3& rhs);
std::optional<contact3> contact(const aabb3& lhs, const capsule3& rhs);
std::optional<contact3> contact(const capsule3& lhs, const aabb3& rhs);
std::optional<contact3> contact(const obb3& lhs, const obb3& rhs);
std::optional<contact3> contact(const obb3& lhs, const capsule3& rhs);
std::optional<contact3> contact(const capsule3& lhs, const obb3& rhs);
std::optional<contact3> contact(const capsule3& lhs, const capsule3& rhs);

std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const circle& target);
std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const aabb2& target);
std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const circle& target);
std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const obb2& target);
std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const circle& target);
std::optional<sweep_hit2> sweep(const circle& moving, vec2 displacement, const capsule2& target);
std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const circle& target);
std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const aabb2& target);
std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const obb2& target);
std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const aabb2& target);
std::optional<sweep_hit2> sweep(const aabb2& moving, vec2 displacement, const capsule2& target);
std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const aabb2& target);
std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const obb2& target);
std::optional<sweep_hit2> sweep(const obb2& moving, vec2 displacement, const capsule2& target);
std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const obb2& target);
std::optional<sweep_hit2> sweep(const capsule2& moving, vec2 displacement, const capsule2& target);
std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const sphere& target);
std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const aabb3& target);
std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const sphere& target);
std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const obb3& target);
std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const sphere& target);
std::optional<sweep_hit3> sweep(const sphere& moving, vec3 displacement, const capsule3& target);
std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const sphere& target);
std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const aabb3& target);
std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const obb3& target);
std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const aabb3& target);
std::optional<sweep_hit3> sweep(const aabb3& moving, vec3 displacement, const capsule3& target);
std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const aabb3& target);
std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const obb3& target);
std::optional<sweep_hit3> sweep(const obb3& moving, vec3 displacement, const capsule3& target);
std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const obb3& target);
std::optional<sweep_hit3> sweep(const capsule3& moving, vec3 displacement, const capsule3& target);
} // namespace nori::math
