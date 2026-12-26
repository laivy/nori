#pragma once
#include <algorithm>
#include <array>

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

constexpr vec2 center(const aabb2& box)
{
    return (box.min + box.max) * 0.5f;
}

constexpr vec3 center(const aabb3& box)
{
    return (box.min + box.max) * 0.5f;
}

constexpr vec2 size(const aabb2& box)
{
    return box.max - box.min;
}

constexpr vec3 size(const aabb3& box)
{
    return box.max - box.min;
}

constexpr vec2 extents(const aabb2& box)
{
    return (box.max - box.min) * 0.5f;
}

constexpr vec3 extents(const aabb3& box)
{
    return (box.max - box.min) * 0.5f;
}

constexpr aabb2 merge(const aabb2& lhs, const aabb2& rhs)
{
    if (!is_valid(lhs))
    {
        return rhs;
    }
    if (!is_valid(rhs))
    {
        return lhs;
    }
    return aabb2{
        {std::min(lhs.min.x, rhs.min.x), std::min(lhs.min.y, rhs.min.y)},
        {std::max(lhs.max.x, rhs.max.x), std::max(lhs.max.y, rhs.max.y)}
    };
}

constexpr aabb3 merge(const aabb3& lhs, const aabb3& rhs)
{
    if (!is_valid(lhs))
    {
        return rhs;
    }
    if (!is_valid(rhs))
    {
        return lhs;
    }
    return aabb3{
        {std::min(lhs.min.x, rhs.min.x), std::min(lhs.min.y, rhs.min.y), std::min(lhs.min.z, rhs.min.z)},
        {std::max(lhs.max.x, rhs.max.x), std::max(lhs.max.y, rhs.max.y), std::max(lhs.max.z, rhs.max.z)}
    };
}

constexpr aabb2 expand(const aabb2& box, vec2 point)
{
    if (!is_valid(box))
    {
        return aabb2{point, point};
    }
    return aabb2{
        {std::min(box.min.x, point.x), std::min(box.min.y, point.y)},
        {std::max(box.max.x, point.x), std::max(box.max.y, point.y)}
    };
}

constexpr aabb3 expand(const aabb3& box, vec3 point)
{
    if (!is_valid(box))
    {
        return aabb3{point, point};
    }
    return aabb3{
        {std::min(box.min.x, point.x), std::min(box.min.y, point.y), std::min(box.min.z, point.z)},
        {std::max(box.max.x, point.x), std::max(box.max.y, point.y), std::max(box.max.z, point.z)}
    };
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

constexpr aabb2 bounds(const segment2& seg)
{
    return aabb2{min(seg.start, seg.end), max(seg.start, seg.end)};
}

constexpr aabb3 bounds(const segment3& seg)
{
    return aabb3{min(seg.start, seg.end), max(seg.start, seg.end)};
}

constexpr aabb2 bounds(const capsule2& cap)
{
    return inflate(bounds(cap.axis), cap.radius);
}

constexpr aabb3 bounds(const capsule3& cap)
{
    return inflate(bounds(cap.axis), cap.radius);
}

aabb2 bounds(const obb2& box);
aabb3 bounds(const obb3& box);

constexpr vec2 point_at(const ray2& ray, float distance)
{
    return ray.origin + ray.direction * distance;
}

constexpr vec3 point_at(const ray3& ray, float distance)
{
    return ray.origin + ray.direction * distance;
}

aabb3 transform_aabb(const aabb3& box, const mat4& matrix);
frustum extract_frustum(const mat4& view_projection);
} // namespace nori::math
