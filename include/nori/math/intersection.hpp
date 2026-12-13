#pragma once
#include <algorithm>
#include <limits>
#include <optional>

#include <nori/math/geometry.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
constexpr bool contains(const aabb2& box, vec2 point)
{
    return box.min.x < box.max.x && box.min.y < box.max.y &&
        point.x >= box.min.x && point.x <= box.max.x &&
        point.y >= box.min.y && point.y <= box.max.y;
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
    return c.radius >= 0.0f && distance_squared(c.center, point) <= c.radius * c.radius;
}

constexpr bool contains(const sphere& s, vec3 point)
{
    return s.radius >= 0.0f && distance_squared(s.center, point) <= s.radius * s.radius;
}

constexpr vec2 closest_point(const aabb2& box, vec2 point)
{
    return {std::clamp(point.x, box.min.x, box.max.x), std::clamp(point.y, box.min.y, box.max.y)};
}

constexpr vec3 closest_point(const aabb3& box, vec3 point)
{
    return {std::clamp(point.x, box.min.x, box.max.x), std::clamp(point.y, box.min.y, box.max.y), std::clamp(point.z, box.min.z, box.max.z)};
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

constexpr vec3 closest_point(const plane& p, vec3 point)
{
    const float len_sq{length_squared(p.normal)};
    if (len_sq == 0.0f)
    {
        return point;
    }
    return point - p.normal * ((dot(p.normal, point) + p.distance) / len_sq);
}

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
    const float total_radius{lhs.radius + rhs.radius};
    return distance_squared(lhs.center, rhs.center) <= total_radius * total_radius;
}

constexpr bool intersects(const sphere& lhs, const sphere& rhs)
{
    if (lhs.radius < 0.0f || rhs.radius < 0.0f)
    {
        return false;
    }
    const float total_radius{lhs.radius + rhs.radius};
    return distance_squared(lhs.center, rhs.center) <= total_radius * total_radius;
}

constexpr bool intersects(const aabb2& box, const circle& c)
{
    return is_valid(box) && c.radius >= 0.0f && distance_squared(box, c.center) <= c.radius * c.radius;
}

constexpr bool intersects(const circle& c, const aabb2& box)
{
    return intersects(box, c);
}

constexpr bool intersects(const aabb3& box, const sphere& s)
{
    return is_valid(box) && s.radius >= 0.0f && distance_squared(box, s.center) <= s.radius * s.radius;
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

bool intersects(const segment2& seg, const aabb2& box);
bool intersects(const aabb2& box, const segment2& seg);
bool intersects(const frustum& volume, const aabb3& box);
bool intersects(const aabb3& box, const frustum& volume);
bool intersects(const frustum& volume, const sphere& s);
bool intersects(const sphere& s, const frustum& volume);

float distance(const aabb2& box, vec2 point);
float distance(const aabb3& box, vec3 point);
float distance(const segment2& seg, vec2 point);
float distance(const circle& c, vec2 point);
float distance(const sphere& s, vec3 point);
float distance(const plane& p, vec3 point);

std::optional<ray_hit2> raycast(const ray2& ray, const aabb2& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const circle& c, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit2> raycast(const ray2& ray, const segment2& seg, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const aabb3& box, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const sphere& s, float max_distance = std::numeric_limits<float>::infinity());
std::optional<ray_hit3> raycast(const ray3& ray, const plane& p, float max_distance = std::numeric_limits<float>::infinity());
} // namespace nori::math
