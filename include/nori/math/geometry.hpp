#pragma once
#include <algorithm>
#include <array>
#include <concepts>
#include <type_traits>

#include <nori/math/matrix.hpp>
#include <nori/math/quaternion.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
struct aabb2
{
    constexpr bool operator==(const aabb2&) const = default;

    vec2 min;
    vec2 max;
};

struct aabb3
{
    constexpr bool operator==(const aabb3&) const = default;

    vec3 min;
    vec3 max;
};

struct obb2
{
    constexpr bool operator==(const obb2&) const = default;

    vec2 center;
    vec2 extents;
    float rotation;
};

struct obb3
{
    constexpr bool operator==(const obb3&) const = default;

    vec3 center;
    vec3 extents;
    quat rotation;
};

struct circle
{
    constexpr bool operator==(const circle&) const = default;

    vec2 center;
    float radius;
};

struct sphere
{
    constexpr bool operator==(const sphere&) const = default;

    vec3 center;
    float radius;
};

struct segment2
{
    constexpr bool operator==(const segment2&) const = default;

    vec2 start;
    vec2 end;
};

struct segment3
{
    constexpr bool operator==(const segment3&) const = default;

    vec3 start;
    vec3 end;
};

struct capsule2
{
    constexpr bool operator==(const capsule2&) const = default;

    segment2 axis;
    float radius;
};

struct capsule3
{
    constexpr bool operator==(const capsule3&) const = default;

    segment3 axis;
    float radius;
};

struct ray2
{
    constexpr bool operator==(const ray2&) const = default;

    vec2 origin;
    vec2 direction;
};

struct ray3
{
    constexpr bool operator==(const ray3&) const = default;

    vec3 origin;
    vec3 direction;
};

struct plane
{
    constexpr bool operator==(const plane&) const = default;

    vec3 normal;
    float distance;
};

struct frustum
{
    constexpr bool operator==(const frustum&) const = default;

    std::array<plane, 6> planes;
};

struct ray_hit2
{
    constexpr bool operator==(const ray_hit2&) const = default;

    float distance;
    vec2 point;
    vec2 normal;
};

struct ray_hit3
{
    constexpr bool operator==(const ray_hit3&) const = default;

    float distance;
    vec3 point;
    vec3 normal;
};

struct contact2
{
    constexpr bool operator==(const contact2&) const = default;

    vec2 point;
    vec2 normal;
    float penetration;
};

struct contact3
{
    constexpr bool operator==(const contact3&) const = default;

    vec3 point;
    vec3 normal;
    float penetration;
};

struct sweep_hit2
{
    constexpr bool operator==(const sweep_hit2&) const = default;

    float fraction;
    vec2 point;
    vec2 normal;
    float penetration;
};

struct sweep_hit3
{
    constexpr bool operator==(const sweep_hit3&) const = default;

    float fraction;
    vec3 point;
    vec3 normal;
    float penetration;
};

constexpr bool is_valid(const aabb2& box)
{
    return box.min.x <= box.max.x && box.min.y <= box.max.y;
}

constexpr bool is_valid(const aabb3& box)
{
    return box.min.x <= box.max.x && box.min.y <= box.max.y && box.min.z <= box.max.z;
}

template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr decltype(Box::min) center(const Box& box)
{
    return (box.min + box.max) * 0.5f;
}

template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr decltype(Box::min) size(const Box& box)
{
    return box.max - box.min;
}

template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr decltype(Box::min) extents(const Box& box)
{
    return (box.max - box.min) * 0.5f;
}

template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr Box merge(const Box& lhs, const std::type_identity_t<Box>& rhs)
{
    if (!is_valid(lhs))
    {
        return rhs;
    }
    if (!is_valid(rhs))
    {
        return lhs;
    }
    return Box{min(lhs.min, rhs.min), max(lhs.max, rhs.max)};
}

template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr Box expand(const Box& box, std::type_identity_t<decltype(Box::min)> point)
{
    if (!is_valid(box))
    {
        return Box{point, point};
    }
    return Box{min(box.min, point), max(box.max, point)};
}

constexpr aabb2 inflate(const aabb2& box, float margin)
{
    const vec2 offset{margin, margin};
    return aabb2{box.min - offset, box.max + offset};
}

constexpr aabb3 inflate(const aabb3& box, float margin)
{
    const vec3 offset{margin, margin, margin};
    return aabb3{box.min - offset, box.max + offset};
}

template <typename Segment>
requires(std::same_as<Segment, segment2> || std::same_as<Segment, segment3>)
constexpr std::conditional_t<std::same_as<Segment, segment2>, aabb2, aabb3> bounds(const Segment& seg)
{
    using box_type = std::conditional_t<std::same_as<Segment, segment2>, aabb2, aabb3>;
    return box_type{min(seg.start, seg.end), max(seg.start, seg.end)};
}

template <typename Capsule>
requires(std::same_as<Capsule, capsule2> || std::same_as<Capsule, capsule3>)
constexpr auto bounds(const Capsule& cap)
{
    return inflate(bounds(cap.axis), cap.radius);
}

aabb2 bounds(const obb2& box);
aabb3 bounds(const obb3& box);

template <typename Ray>
requires(std::same_as<Ray, ray2> || std::same_as<Ray, ray3>)
constexpr decltype(Ray::origin) point_at(const Ray& ray, float distance)
{
    return ray.origin + ray.direction * distance;
}

aabb3 transform_aabb(const aabb3& box, const mat4& matrix);
frustum extract_frustum(const mat4& view_projection);
} // namespace nori::math
