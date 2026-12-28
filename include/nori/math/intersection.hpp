#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <type_traits>

#include <nori/math/geometry.hpp>
#include <nori/math/vector.hpp>

namespace nori::math::detail
{
template <std::size_t N>
requires(N == 2 || N == 3)
constexpr double collision_distance_squared(basic_vec<float, N> lhs, basic_vec<float, N> rhs)
{
    const double x{double{lhs.x} - rhs.x};
    const double y{double{lhs.y} - rhs.y};
    if constexpr (N == 3)
    {
        const double z{double{lhs.z} - rhs.z};
        return x * x + y * y + z * z;
    }
    else
    {
        return x * x + y * y;
    }
}

template <typename T>
concept collision_shape2 = std::same_as<T, circle> || std::same_as<T, aabb2> || std::same_as<T, obb2> || std::same_as<T, capsule2>;

template <typename T>
concept collision_shape3 = std::same_as<T, sphere> || std::same_as<T, aabb3> || std::same_as<T, obb3> || std::same_as<T, capsule3>;

template <typename T>
concept shape2 = collision_shape2<T> || std::same_as<T, segment2>;

template <typename T>
concept shape3 = collision_shape3<T> || std::same_as<T, segment3>;

template <typename T>
requires(shape2<T> || shape3<T>)
using point_type_t = std::conditional_t<shape2<T>, vec2, vec3>;

struct span_axis
{
    dvec3 direction;
    double half;
};

struct collision_shape
{
    dvec3 center;
    double radius;
    std::array<span_axis, 3> axes;
    std::size_t count;
    std::size_t dimension;
};

collision_shape make_shape(const circle& c);
collision_shape make_shape(const sphere& s);
collision_shape make_shape(const aabb2& box);
collision_shape make_shape(const aabb3& box);
collision_shape make_shape(const obb2& box);
collision_shape make_shape(const obb3& box);
collision_shape make_shape(const capsule2& cap);
collision_shape make_shape(const capsule3& cap);

contact2 contact_shapes2(const collision_shape& a, const collision_shape& b);
contact3 contact_shapes3(const collision_shape& a, const collision_shape& b);
std::optional<sweep_hit2> sweep_shapes2(const collision_shape& a, vec2 displacement, const collision_shape& b);
std::optional<sweep_hit3> sweep_shapes3(const collision_shape& a, vec3 displacement, const collision_shape& b);
} // namespace nori::math::detail

namespace nori::math
{
template <typename Box>
requires(std::same_as<Box, aabb2> || std::same_as<Box, aabb3>)
constexpr detail::point_type_t<Box> closest_point(const Box& box, detail::point_type_t<Box> point)
{
    return clamp(point, box.min, box.max);
}

template <typename Segment>
requires(std::same_as<Segment, segment2> || std::same_as<Segment, segment3>)
constexpr detail::point_type_t<Segment> closest_point(const Segment& seg, detail::point_type_t<Segment> point)
{
    const detail::point_type_t<Segment> ab{seg.end - seg.start};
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

template <typename Shape>
requires(std::same_as<Shape, aabb2> || std::same_as<Shape, aabb3> || std::same_as<Shape, segment2> || std::same_as<Shape, segment3>)
constexpr float distance_squared(const Shape& shape, detail::point_type_t<Shape> point)
{
    return distance_squared(closest_point(shape, point), point);
}

float distance_squared(const obb2& box, vec2 point);
float distance_squared(const obb3& box, vec3 point);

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

template <typename Round>
requires(std::same_as<Round, circle> || std::same_as<Round, sphere>)
constexpr bool contains(const Round& r, detail::point_type_t<Round> point)
{
    return r.radius >= 0.0f && detail::collision_distance_squared(r.center, point) <= double{r.radius} * r.radius;
}

template <typename Capsule>
requires(std::same_as<Capsule, capsule2> || std::same_as<Capsule, capsule3>)
constexpr bool contains(const Capsule& cap, detail::point_type_t<Capsule> point)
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

template <typename Round>
requires(std::same_as<Round, circle> || std::same_as<Round, sphere>)
constexpr bool intersects(const Round& lhs, const Round& rhs)
{
    if (lhs.radius < 0.0f || rhs.radius < 0.0f)
    {
        return false;
    }
    const double total_radius{double{lhs.radius} + rhs.radius};
    return detail::collision_distance_squared(lhs.center, rhs.center) <= total_radius * total_radius;
}

template <typename Box, typename Round>
requires((std::same_as<Box, aabb2> && std::same_as<Round, circle>) || (std::same_as<Box, aabb3> && std::same_as<Round, sphere>))
constexpr bool intersects(const Box& box, const Round& r)
{
    return is_valid(box) && r.radius >= 0.0f && detail::collision_distance_squared(closest_point(box, r.center), r.center) <= double{r.radius} * r.radius;
}

template <typename Round, typename Box>
requires((std::same_as<Round, circle> && std::same_as<Box, aabb2>) || (std::same_as<Round, sphere> && std::same_as<Box, aabb3>))
constexpr bool intersects(const Round& r, const Box& box)
{
    return intersects(box, r);
}

template <typename Segment, typename Round>
requires((std::same_as<Segment, segment2> && std::same_as<Round, circle>) || (std::same_as<Segment, segment3> && std::same_as<Round, sphere>))
constexpr bool intersects(const Segment& seg, const Round& r)
{
    return r.radius >= 0.0f && distance_squared(seg, r.center) <= r.radius * r.radius;
}

template <typename Round, typename Segment>
requires((std::same_as<Round, circle> && std::same_as<Segment, segment2>) || (std::same_as<Round, sphere> && std::same_as<Segment, segment3>))
constexpr bool intersects(const Round& r, const Segment& seg)
{
    return intersects(seg, r);
}

bool intersects(const segment2& seg, const aabb2& box);

inline bool intersects(const aabb2& box, const segment2& seg)
{
    return intersects(seg, box);
}

bool intersects(const segment3& seg, const aabb3& box);

inline bool intersects(const aabb3& box, const segment3& seg)
{
    return intersects(seg, box);
}

bool intersects(const obb2& box, const segment2& seg);

inline bool intersects(const segment2& seg, const obb2& box)
{
    return intersects(box, seg);
}

bool intersects(const obb2& box, const circle& c);

inline bool intersects(const circle& c, const obb2& box)
{
    return intersects(box, c);
}

bool intersects(const obb2& lhs, const aabb2& rhs);

inline bool intersects(const aabb2& rhs, const obb2& lhs)
{
    return intersects(lhs, rhs);
}

bool intersects(const obb2& lhs, const obb2& rhs);
bool intersects(const obb3& box, const segment3& seg);

inline bool intersects(const segment3& seg, const obb3& box)
{
    return intersects(box, seg);
}

bool intersects(const obb3& box, const sphere& s);

inline bool intersects(const sphere& s, const obb3& box)
{
    return intersects(box, s);
}

bool intersects(const obb3& lhs, const aabb3& rhs);

inline bool intersects(const aabb3& rhs, const obb3& lhs)
{
    return intersects(lhs, rhs);
}

bool intersects(const obb3& lhs, const obb3& rhs);
bool intersects(const capsule2& cap, const segment2& seg);

inline bool intersects(const segment2& seg, const capsule2& cap)
{
    return intersects(cap, seg);
}

bool intersects(const capsule2& cap, const circle& c);

inline bool intersects(const circle& c, const capsule2& cap)
{
    return intersects(cap, c);
}

bool intersects(const capsule2& cap, const aabb2& box);

inline bool intersects(const aabb2& box, const capsule2& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule2& cap, const obb2& box);

inline bool intersects(const obb2& box, const capsule2& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule2& lhs, const capsule2& rhs);
bool intersects(const capsule3& cap, const segment3& seg);

inline bool intersects(const segment3& seg, const capsule3& cap)
{
    return intersects(cap, seg);
}

bool intersects(const capsule3& cap, const sphere& s);

inline bool intersects(const sphere& s, const capsule3& cap)
{
    return intersects(cap, s);
}

bool intersects(const capsule3& cap, const aabb3& box);

inline bool intersects(const aabb3& box, const capsule3& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule3& cap, const obb3& box);

inline bool intersects(const obb3& box, const capsule3& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule3& lhs, const capsule3& rhs);
bool intersects(const frustum& volume, const aabb3& box);

inline bool intersects(const aabb3& box, const frustum& volume)
{
    return intersects(volume, box);
}

bool intersects(const frustum& volume, const sphere& s);

inline bool intersects(const sphere& s, const frustum& volume)
{
    return intersects(volume, s);
}

template <typename Shape>
requires(std::same_as<Shape, aabb2> || std::same_as<Shape, aabb3> || std::same_as<Shape, segment2> || std::same_as<Shape, segment3> || std::same_as<Shape, obb2> || std::same_as<Shape, obb3>)
inline float distance(const Shape& shape, detail::point_type_t<Shape> point)
{
    return std::sqrt(distance_squared(shape, point));
}

template <typename Capsule>
requires(std::same_as<Capsule, capsule2> || std::same_as<Capsule, capsule3>)
inline float distance(const Capsule& cap, detail::point_type_t<Capsule> point)
{
    return std::max(0.0f, distance(cap.axis, point) - cap.radius);
}

template <typename Round>
requires(std::same_as<Round, circle> || std::same_as<Round, sphere>)
inline float distance(const Round& r, detail::point_type_t<Round> point)
{
    return std::max(0.0f, distance(r.center, point) - r.radius);
}

float distance(const plane& p, vec3 point);

template <typename Capsule>
requires(std::same_as<Capsule, capsule2> || std::same_as<Capsule, capsule3>)
inline float distance_squared(const Capsule& cap, detail::point_type_t<Capsule> point)
{
    const float dist{distance(cap, point)};
    return dist * dist;
}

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

template <detail::collision_shape2 A, detail::collision_shape2 B>
std::optional<contact2> contact(const A& lhs, const B& rhs)
{
    if (!intersects(lhs, rhs))
    {
        return std::nullopt;
    }
    return detail::contact_shapes2(detail::make_shape(lhs), detail::make_shape(rhs));
}

template <detail::collision_shape3 A, detail::collision_shape3 B>
std::optional<contact3> contact(const A& lhs, const B& rhs)
{
    if (!intersects(lhs, rhs))
    {
        return std::nullopt;
    }
    return detail::contact_shapes3(detail::make_shape(lhs), detail::make_shape(rhs));
}

template <detail::collision_shape2 A, detail::collision_shape2 B>
std::optional<sweep_hit2> sweep(const A& moving, vec2 displacement, const B& target)
{
    if (const std::optional<contact2> initial{contact(moving, target)})
    {
        return sweep_hit2{0.0f, initial->point, initial->normal, initial->penetration};
    }
    if (displacement == vec2{})
    {
        return std::nullopt;
    }
    return detail::sweep_shapes2(detail::make_shape(moving), displacement, detail::make_shape(target));
}

template <detail::collision_shape3 A, detail::collision_shape3 B>
std::optional<sweep_hit3> sweep(const A& moving, vec3 displacement, const B& target)
{
    if (const std::optional<contact3> initial{contact(moving, target)})
    {
        return sweep_hit3{0.0f, initial->point, initial->normal, initial->penetration};
    }
    if (displacement == vec3{})
    {
        return std::nullopt;
    }
    return detail::sweep_shapes3(detail::make_shape(moving), displacement, detail::make_shape(target));
}
} // namespace nori::math
