#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include <nori/math/intersection.hpp>

#include "collision.hpp"

namespace
{
constexpr float epsilon{1e-6f};

template <typename Vec>
struct slab_result
{
    bool hit;
    bool inside;
    float t_min;
    Vec normal;
};

slab_result<nori::math::vec2> intersect_slab_2d(nori::math::vec2 origin, nori::math::vec2 direction, const nori::math::aabb2& box, float max_t)
{
    float t_min{0.0f};
    float t_max{max_t};
    nori::math::vec2 hit_normal{};
    bool entered{false};

    const float origins[2]{origin.x, origin.y};
    const float dirs[2]{direction.x, direction.y};
    const float mins[2]{box.min.x, box.min.y};
    const float maxs[2]{box.max.x, box.max.y};

    for (std::size_t axis{0}; axis < 2; ++axis)
    {
        if (std::abs(dirs[axis]) < 1e-8f)
        {
            if (origins[axis] < mins[axis] || origins[axis] > maxs[axis])
            {
                return slab_result<nori::math::vec2>{false, false, 0.0f, {}};
            }
            continue;
        }

        const float inv_dir{1.0f / dirs[axis]};
        float t1{(mins[axis] - origins[axis]) * inv_dir};
        float t2{(maxs[axis] - origins[axis]) * inv_dir};
        float sign{-1.0f};
        if (t1 > t2)
        {
            std::swap(t1, t2);
            sign = 1.0f;
        }

        if (t1 > t_min)
        {
            t_min = t1;
            hit_normal = axis == 0 ? nori::math::vec2{sign, 0.0f} : nori::math::vec2{0.0f, sign};
            entered = true;
        }
        t_max = std::min(t_max, t2);
        if (t_min > t_max)
        {
            return slab_result<nori::math::vec2>{false, false, 0.0f, {}};
        }
    }

    return slab_result<nori::math::vec2>{true, !entered, t_min, hit_normal};
}

slab_result<nori::math::vec3> intersect_slab_3d(nori::math::vec3 origin, nori::math::vec3 direction, const nori::math::aabb3& box, float max_t)
{
    float t_min{0.0f};
    float t_max{max_t};
    nori::math::vec3 hit_normal{};
    bool entered{false};

    const float origins[3]{origin.x, origin.y, origin.z};
    const float dirs[3]{direction.x, direction.y, direction.z};
    const float mins[3]{box.min.x, box.min.y, box.min.z};
    const float maxs[3]{box.max.x, box.max.y, box.max.z};

    for (std::size_t axis{0}; axis < 3; ++axis)
    {
        if (std::abs(dirs[axis]) < 1e-8f)
        {
            if (origins[axis] < mins[axis] || origins[axis] > maxs[axis])
            {
                return slab_result<nori::math::vec3>{false, false, 0.0f, {}};
            }
            continue;
        }

        const float inv_dir{1.0f / dirs[axis]};
        float t1{(mins[axis] - origins[axis]) * inv_dir};
        float t2{(maxs[axis] - origins[axis]) * inv_dir};
        float sign{-1.0f};
        if (t1 > t2)
        {
            std::swap(t1, t2);
            sign = 1.0f;
        }

        if (t1 > t_min)
        {
            t_min = t1;
            if (axis == 0)
            {
                hit_normal = {sign, 0.0f, 0.0f};
            }
            else if (axis == 1)
            {
                hit_normal = {0.0f, sign, 0.0f};
            }
            else
            {
                hit_normal = {0.0f, 0.0f, sign};
            }
            entered = true;
        }
        t_max = std::min(t_max, t2);
        if (t_min > t_max)
        {
            return slab_result<nori::math::vec3>{false, false, 0.0f, {}};
        }
    }

    return slab_result<nori::math::vec3>{true, !entered, t_min, hit_normal};
}

nori::math::aabb2 local_box(const nori::math::obb2& box)
{
    return nori::math::aabb2{-box.extents, box.extents};
}

nori::math::aabb3 local_box(const nori::math::obb3& box)
{
    return nori::math::aabb3{-box.extents, box.extents};
}

nori::math::vec2 local_vector(const nori::math::obb2& box, nori::math::vec2 v)
{
    return transform_vector(v, nori::math::rotation_matrix_2d(-box.rotation));
}

nori::math::vec3 local_vector(const nori::math::obb3& box, nori::math::vec3 v)
{
    return rotate(conjugate(box.rotation), v);
}

template <typename Box, typename Vec>
Vec local_point(const Box& box, Vec point)
{
    return local_vector(box, point - box.center);
}

nori::math::vec2 world_vector(const nori::math::obb2& box, nori::math::vec2 v)
{
    return transform_vector(v, nori::math::rotation_matrix_2d(box.rotation));
}

nori::math::vec3 world_vector(const nori::math::obb3& box, nori::math::vec3 v)
{
    return rotate(box.rotation, v);
}

nori::math::dvec3 box_local_point(const nori::math::collision_shape& box, nori::math::dvec3 point)
{
    const nori::math::dvec3 delta{point - box.center};
    return nori::math::dvec3{dot(delta, box.axes[0].direction), dot(delta, box.axes[1].direction), dot(delta, box.axes[2].direction)};
}

bool boxes_overlap(const nori::math::collision_shape& a, const nori::math::collision_shape& b)
{
    const nori::math::dvec3 delta{b.center - a.center};
    const nori::math::separating_axes axes{candidate_axes(a, b)};
    for (std::size_t i{0}; i < axes.count; ++i)
    {
        const nori::math::dvec3 axis{axes.values[i]};
        if (std::abs(dot(delta, axis)) > extent(a, axis) + extent(b, axis))
        {
            return false;
        }
    }
    return true;
}

template <typename Hit, typename Ray, typename Box>
std::optional<Hit> raycast_box(const Ray& ray, const Box& box, float max_distance)
{
    const Ray local{local_point(box, ray.origin), local_vector(box, ray.direction)};
    std::optional<Hit> hit{raycast(local, local_box(box), max_distance)};
    if (hit)
    {
        hit->point = ray.origin + normalize(ray.direction) * hit->distance;
        hit->normal = world_vector(box, hit->normal);
    }
    return hit;
}

template <typename Capsule, typename Vec>
Vec closest_on_capsule(const Capsule& cap, Vec point)
{
    const Vec center{closest_point(cap.axis, point)};
    const Vec offset{point - center};
    const float len_sq{length_squared(offset)};
    if (len_sq <= cap.radius * cap.radius)
    {
        return point;
    }
    return center + offset * (cap.radius / std::sqrt(len_sq));
}

nori::math::vec3 spatial(nori::math::vec2 v)
{
    return nori::math::vec3{v.x, v.y, 0.0f};
}

nori::math::vec3 spatial(nori::math::vec3 v)
{
    return v;
}

double segment_distance_squared(nori::math::dvec3 start, nori::math::dvec3 end, nori::math::dvec3 point)
{
    const nori::math::dvec3 axis{end - start};
    const nori::math::dvec3 delta{point - start};
    const double length_sq{dot(axis, axis)};
    const double projection{dot(delta, axis)};
    if (projection <= 0.0)
    {
        return dot(delta, delta);
    }
    if (projection >= length_sq)
    {
        const nori::math::dvec3 offset{point - end};
        return dot(offset, offset);
    }
    const nori::math::dvec3 area{cross(axis, delta)};
    return dot(area, area) / length_sq;
}

template <typename Segment>
double segment_distance_squared(const Segment& lhs, const Segment& rhs)
{
    const nori::math::dvec3 a{nori::math::widen(lhs.start)};
    const nori::math::dvec3 b{nori::math::widen(lhs.end)};
    const nori::math::dvec3 c{nori::math::widen(rhs.start)};
    const nori::math::dvec3 d{nori::math::widen(rhs.end)};
    const nori::math::dvec3 u{b - a};
    const nori::math::dvec3 v{d - c};
    const nori::math::dvec3 normal{cross(u, v)};
    const double denom{dot(normal, normal)};
    if (denom > 0.0)
    {
        const nori::math::dvec3 delta{c - a};
        const double s{dot(cross(delta, v), normal)};
        const double t{dot(cross(delta, u), normal)};
        if (s >= 0.0 && s <= denom && t >= 0.0 && t <= denom)
        {
            const double offset{dot(delta, normal)};
            return offset * offset / denom;
        }
    }
    return std::min({segment_distance_squared(a, b, c), segment_distance_squared(a, b, d), segment_distance_squared(c, d, a), segment_distance_squared(c, d, b)});
}

nori::math::dvec3 box_offset(nori::math::dvec3 point, nori::math::dvec3 min, nori::math::dvec3 max)
{
    return nori::math::dvec3{
        point.x - std::clamp(point.x, min.x, max.x),
        point.y - std::clamp(point.y, min.y, max.y),
        point.z - std::clamp(point.z, min.z, max.z)
    };
}

template <typename Round>
bool intersects_round_box(const Round& round, const nori::math::collision_shape& box)
{
    const nori::math::dvec3 half{box.axes[0].half, box.axes[1].half, box.axes[2].half};
    const nori::math::dvec3 local{box_local_point(box, nori::math::widen(round.center))};
    const nori::math::dvec3 offset{box_offset(local, -half, half)};
    return dot(offset, offset) <= double{round.radius} * round.radius;
}

double segment_box_distance_squared(nori::math::dvec3 start, nori::math::dvec3 end, nori::math::dvec3 min, nori::math::dvec3 max)
{
    const nori::math::dvec3 delta{end - start};
    const auto distance_at = [&](nori::math::dvec3 point)
    {
        const nori::math::dvec3 offset{box_offset(point, min, max)};
        return dot(offset, offset);
    };
    double best{std::min(distance_at(start), distance_at(end))};
    if (best == 0.0 || dot(delta, delta) == 0.0)
    {
        return best;
    }

    std::array<double, 8> cuts{0.0, 1.0};
    std::size_t count{2};
    double entry{0.0};
    double exit{1.0};
    const auto add_cuts = [&](double origin, double direction, double low, double high)
    {
        if (direction == 0.0)
        {
            if (origin < low || origin > high)
            {
                exit = -1.0;
            }
            return;
        }
        const double first{(low - origin) / direction};
        const double second{(high - origin) / direction};
        entry = std::max(entry, std::min(first, second));
        exit = std::min(exit, std::max(first, second));
        for (const double t : {first, second})
        {
            if (count < cuts.size() && t > 0.0 && t < 1.0)
            {
                cuts[count++] = t;
            }
        }
    };
    add_cuts(start.x, delta.x, min.x, max.x);
    add_cuts(start.y, delta.y, min.y, max.y);
    add_cuts(start.z, delta.z, min.z, max.z);
    if (entry <= exit)
    {
        return 0.0;
    }
    for (std::size_t i{1}; i < count; ++i)
    {
        const double value{cuts[i]};
        std::size_t j{i};
        while (j > 0 && cuts[j - 1] > value)
        {
            cuts[j] = cuts[j - 1];
            --j;
        }
        cuts[j] = value;
    }

    for (std::size_t i{1}; i < count; ++i)
    {
        const double low{cuts[i - 1]};
        const double high{cuts[i]};
        const double mid{(low + high) * 0.5};
        const nori::math::dvec3 offset{box_offset(start + delta * mid, min, max)};
        const nori::math::dvec3 slope{offset.x == 0.0 ? 0.0 : delta.x, offset.y == 0.0 ? 0.0 : delta.y, offset.z == 0.0 ? 0.0 : delta.z};
        const double rate{dot(slope, slope)};
        if (rate == 0.0)
        {
            best = std::min(best, dot(offset, offset));
            continue;
        }
        const double t{std::clamp(mid - dot(offset, slope) / rate, low, high)};
        best = std::min(best, distance_at(start + delta * t));
    }
    return best;
}

template <typename Capsule>
bool intersects_capsule_box(const Capsule& cap, const nori::math::collision_shape& box)
{
    const nori::math::dvec3 half{box.axes[0].half, box.axes[1].half, box.axes[2].half};
    const nori::math::dvec3 start{box_local_point(box, nori::math::widen(cap.axis.start))};
    const nori::math::dvec3 end{box_local_point(box, nori::math::widen(cap.axis.end))};
    return segment_box_distance_squared(start, end, -half, half) <= double{cap.radius} * cap.radius;
}

template <typename Round, typename Hit, typename Ray, typename Capsule>
std::optional<Hit> raycast_capsule(const Ray& ray, const Capsule& cap, float max_distance)
{
    const auto axis{cap.axis.end - cap.axis.start};
    const float axis_sq{length_squared(axis)};
    if (axis_sq == 0.0f)
    {
        return raycast(ray, Round{cap.axis.start, cap.radius}, max_distance);
    }
    if (cap.radius < 0.0f || max_distance < 0.0f || std::isnan(max_distance) || length_squared(ray.direction) == 0.0f)
    {
        return std::nullopt;
    }

    const auto dir{normalize(ray.direction)};
    const auto offset{ray.origin - closest_point(cap.axis, ray.origin)};
    if (length_squared(offset) <= cap.radius * cap.radius)
    {
        return Hit{0.0f, ray.origin, length_squared(offset) > 0.0f ? normalize(offset) : -dir};
    }

    const auto delta{ray.origin - cap.axis.start};
    const nori::math::vec3 normal{cross(spatial(dir), spatial(axis))};
    const float denom{length_squared(normal)};
    if (denom > 0.0f)
    {
        const float height{dot(spatial(delta), normal)};
        const float discriminant{cap.radius * cap.radius * denom - height * height};
        if (discriminant >= 0.0f)
        {
            const float projection{dot(cross(spatial(delta), spatial(axis)), normal)};
            const float t{(-projection - std::sqrt(discriminant * axis_sq)) / denom};
            if (t >= 0.0f && t <= max_distance)
            {
                const auto point{ray.origin + dir * t};
                const float along{dot(point - cap.axis.start, axis)};
                if (along >= 0.0f && along <= axis_sq)
                {
                    const auto radial{point - closest_point(cap.axis, point)};
                    return Hit{t, point, cap.radius > 0.0f && length_squared(radial) > 0.0f ? normalize(radial) : -dir};
                }
            }
        }
    }

    const std::optional<Hit> first{raycast(ray, Round{cap.axis.start, cap.radius}, max_distance)};
    const std::optional<Hit> second{raycast(ray, Round{cap.axis.end, cap.radius}, first ? first->distance : max_distance)};
    return second ? second : first;
}
} // namespace

namespace nori::math
{
vec2 closest_point(const obb2& box, vec2 point)
{
    const vec2 local{local_point(box, point)};
    const vec2 nearest{closest_point(local_box(box), local)};
    return nearest == local ? point : box.center + world_vector(box, nearest);
}

vec3 closest_point(const obb3& box, vec3 point)
{
    const vec3 local{local_point(box, point)};
    const vec3 nearest{closest_point(local_box(box), local)};
    return nearest == local ? point : box.center + world_vector(box, nearest);
}

vec2 closest_point(const capsule2& cap, vec2 point)
{
    return closest_on_capsule(cap, point);
}

vec3 closest_point(const capsule3& cap, vec3 point)
{
    return closest_on_capsule(cap, point);
}

float distance_squared(const obb2& box, vec2 point)
{
    return distance_squared(local_box(box), local_point(box, point));
}

float distance_squared(const obb3& box, vec3 point)
{
    return distance_squared(local_box(box), local_point(box, point));
}

float distance_squared(const capsule2& cap, vec2 point)
{
    const float dist{distance(cap, point)};
    return dist * dist;
}

float distance_squared(const capsule3& cap, vec3 point)
{
    const float dist{distance(cap, point)};
    return dist * dist;
}

bool contains(const obb2& box, vec2 point)
{
    return contains(local_box(box), local_point(box, point));
}

bool contains(const obb3& box, vec3 point)
{
    return contains(local_box(box), local_point(box, point));
}

bool intersects(const segment2& seg, const aabb2& box)
{
    if (!is_valid(box))
    {
        return false;
    }
    const vec2 delta{seg.end - seg.start};
    if (length_squared(delta) == 0.0f)
    {
        return contains(box, aabb2{seg.start, seg.start});
    }
    return intersect_slab_2d(seg.start, delta, box, 1.0f).hit;
}

bool intersects(const aabb2& box, const segment2& seg)
{
    return intersects(seg, box);
}

bool intersects(const segment3& seg, const aabb3& box)
{
    return is_valid(box) && intersect_slab_3d(seg.start, seg.end - seg.start, box, 1.0f).hit;
}

bool intersects(const aabb3& box, const segment3& seg)
{
    return intersects(seg, box);
}

bool intersects(const obb2& box, const segment2& seg)
{
    return intersects(segment2{local_point(box, seg.start), local_point(box, seg.end)}, local_box(box));
}

bool intersects(const segment2& seg, const obb2& box)
{
    return intersects(box, seg);
}

bool intersects(const obb2& box, const circle& c)
{
    return is_valid(local_box(box)) && c.radius >= 0.0f && intersects_round_box(c, make_shape(box));
}

bool intersects(const circle& c, const obb2& box)
{
    return intersects(box, c);
}

bool intersects(const obb2& lhs, const aabb2& rhs)
{
    return is_valid(local_box(lhs)) && is_valid(rhs) && boxes_overlap(make_shape(lhs), make_shape(rhs));
}

bool intersects(const aabb2& rhs, const obb2& lhs)
{
    return intersects(lhs, rhs);
}

bool intersects(const obb2& lhs, const obb2& rhs)
{
    return is_valid(local_box(lhs)) && is_valid(local_box(rhs)) && boxes_overlap(make_shape(lhs), make_shape(rhs));
}

bool intersects(const obb3& box, const segment3& seg)
{
    return intersects(segment3{local_point(box, seg.start), local_point(box, seg.end)}, local_box(box));
}

bool intersects(const segment3& seg, const obb3& box)
{
    return intersects(box, seg);
}

bool intersects(const obb3& box, const sphere& s)
{
    return is_valid(local_box(box)) && s.radius >= 0.0f && intersects_round_box(s, make_shape(box));
}

bool intersects(const sphere& s, const obb3& box)
{
    return intersects(box, s);
}

bool intersects(const obb3& lhs, const aabb3& rhs)
{
    return is_valid(local_box(lhs)) && is_valid(rhs) && boxes_overlap(make_shape(lhs), make_shape(rhs));
}

bool intersects(const aabb3& rhs, const obb3& lhs)
{
    return intersects(lhs, rhs);
}

bool intersects(const obb3& lhs, const obb3& rhs)
{
    return is_valid(local_box(lhs)) && is_valid(local_box(rhs)) && boxes_overlap(make_shape(lhs), make_shape(rhs));
}

bool intersects(const capsule2& cap, const segment2& seg)
{
    return cap.radius >= 0.0f && segment_distance_squared(cap.axis, seg) <= double{cap.radius} * cap.radius;
}

bool intersects(const segment2& seg, const capsule2& cap)
{
    return intersects(cap, seg);
}

bool intersects(const capsule2& cap, const circle& c)
{
    const double radius{double{cap.radius} + c.radius};
    return cap.radius >= 0.0f && c.radius >= 0.0f && segment_distance_squared(widen(cap.axis.start), widen(cap.axis.end), widen(c.center)) <= radius * radius;
}

bool intersects(const circle& c, const capsule2& cap)
{
    return intersects(cap, c);
}

bool intersects(const capsule2& cap, const aabb2& box)
{
    return cap.radius >= 0.0f && is_valid(box) && segment_box_distance_squared(widen(cap.axis.start), widen(cap.axis.end), widen(box.min), widen(box.max)) <= double{cap.radius} * cap.radius;
}

bool intersects(const aabb2& box, const capsule2& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule2& cap, const obb2& box)
{
    return cap.radius >= 0.0f && is_valid(local_box(box)) && intersects_capsule_box(cap, make_shape(box));
}

bool intersects(const obb2& box, const capsule2& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule2& lhs, const capsule2& rhs)
{
    const double radius{double{lhs.radius} + rhs.radius};
    return lhs.radius >= 0.0f && rhs.radius >= 0.0f && segment_distance_squared(lhs.axis, rhs.axis) <= radius * radius;
}

bool intersects(const capsule3& cap, const segment3& seg)
{
    return cap.radius >= 0.0f && segment_distance_squared(cap.axis, seg) <= double{cap.radius} * cap.radius;
}

bool intersects(const segment3& seg, const capsule3& cap)
{
    return intersects(cap, seg);
}

bool intersects(const capsule3& cap, const sphere& s)
{
    const double radius{double{cap.radius} + s.radius};
    return cap.radius >= 0.0f && s.radius >= 0.0f && segment_distance_squared(widen(cap.axis.start), widen(cap.axis.end), widen(s.center)) <= radius * radius;
}

bool intersects(const sphere& s, const capsule3& cap)
{
    return intersects(cap, s);
}

bool intersects(const capsule3& cap, const aabb3& box)
{
    return cap.radius >= 0.0f && is_valid(box) && segment_box_distance_squared(widen(cap.axis.start), widen(cap.axis.end), widen(box.min), widen(box.max)) <= double{cap.radius} * cap.radius;
}

bool intersects(const aabb3& box, const capsule3& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule3& cap, const obb3& box)
{
    return cap.radius >= 0.0f && is_valid(local_box(box)) && intersects_capsule_box(cap, make_shape(box));
}

bool intersects(const obb3& box, const capsule3& cap)
{
    return intersects(cap, box);
}

bool intersects(const capsule3& lhs, const capsule3& rhs)
{
    const double radius{double{lhs.radius} + rhs.radius};
    return lhs.radius >= 0.0f && rhs.radius >= 0.0f && segment_distance_squared(lhs.axis, rhs.axis) <= radius * radius;
}

bool intersects(const frustum& volume, const aabb3& box)
{
    if (!is_valid(box))
    {
        return false;
    }

    for (const plane& face : volume.planes)
    {
        const vec3 positive{
            face.normal.x >= 0.0f ? box.max.x : box.min.x,
            face.normal.y >= 0.0f ? box.max.y : box.min.y,
            face.normal.z >= 0.0f ? box.max.z : box.min.z
        };
        if (dot(face.normal, positive) + face.distance < 0.0f)
        {
            return false;
        }
    }
    return true;
}

bool intersects(const aabb3& box, const frustum& volume)
{
    return intersects(volume, box);
}

bool intersects(const frustum& volume, const sphere& s)
{
    if (s.radius < 0.0f)
    {
        return false;
    }

    for (const plane& face : volume.planes)
    {
        if (dot(face.normal, s.center) + face.distance < -s.radius)
        {
            return false;
        }
    }
    return true;
}

bool intersects(const sphere& s, const frustum& volume)
{
    return intersects(volume, s);
}

float distance(const aabb2& box, vec2 point)
{
    return std::sqrt(distance_squared(box, point));
}

float distance(const aabb3& box, vec3 point)
{
    return std::sqrt(distance_squared(box, point));
}

float distance(const segment2& seg, vec2 point)
{
    return std::sqrt(distance_squared(seg, point));
}

float distance(const segment3& seg, vec3 point)
{
    return std::sqrt(distance_squared(seg, point));
}

float distance(const obb2& box, vec2 point)
{
    return std::sqrt(distance_squared(box, point));
}

float distance(const obb3& box, vec3 point)
{
    return std::sqrt(distance_squared(box, point));
}

float distance(const capsule2& cap, vec2 point)
{
    return std::max(0.0f, distance(cap.axis, point) - cap.radius);
}

float distance(const capsule3& cap, vec3 point)
{
    return std::max(0.0f, distance(cap.axis, point) - cap.radius);
}

float distance(const circle& c, vec2 point)
{
    return std::max(0.0f, distance(c.center, point) - c.radius);
}

float distance(const sphere& s, vec3 point)
{
    return std::max(0.0f, distance(s.center, point) - s.radius);
}

float distance(const plane& p, vec3 point)
{
    const float len{length(p.normal)};
    if (len == 0.0f)
    {
        return 0.0f;
    }
    return std::abs(dot(p.normal, point) + p.distance) / len;
}

std::optional<ray_hit2> raycast(const ray2& ray, const aabb2& box, float max_distance)
{
    if (!is_valid(box) || max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    if (dir_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec2 dir{ray.direction / dir_len};
    const slab_result<vec2> slab{intersect_slab_2d(ray.origin, dir, box, max_distance)};
    if (!slab.hit)
    {
        return std::nullopt;
    }

    const float hit_distance{slab.inside ? 0.0f : slab.t_min};
    const vec2 hit_normal{slab.inside ? -dir : slab.normal};
    return ray_hit2{hit_distance, ray.origin + dir * hit_distance, hit_normal};
}

std::optional<ray_hit2> raycast(const ray2& ray, const obb2& box, float max_distance)
{
    return raycast_box<ray_hit2>(ray, box, max_distance);
}

std::optional<ray_hit2> raycast(const ray2& ray, const capsule2& cap, float max_distance)
{
    if (cap.radius == 0.0f && cap.axis.start != cap.axis.end)
    {
        return raycast(ray, cap.axis, max_distance);
    }
    return raycast_capsule<circle, ray_hit2>(ray, cap, max_distance);
}

std::optional<ray_hit2> raycast(const ray2& ray, const circle& c, float max_distance)
{
    if (c.radius < 0.0f || max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    if (dir_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec2 dir{ray.direction / dir_len};
    const vec2 m{ray.origin - c.center};
    const float b{dot(m, dir)};
    const float c_term{dot(m, m) - c.radius * c.radius};

    if (c_term <= 0.0f)
    {
        const vec2 hit_normal{length_squared(m) > 0.0f ? normalize(m) : -dir};
        return ray_hit2{0.0f, ray.origin, hit_normal};
    }
    if (b > 0.0f)
    {
        return std::nullopt;
    }

    const float perpendicular{m.x * dir.y - m.y * dir.x};
    const float discriminant{c.radius * c.radius - perpendicular * perpendicular};
    if (discriminant < 0.0f)
    {
        return std::nullopt;
    }

    const float t{std::max(0.0f, -b - std::sqrt(discriminant))};
    if (t > max_distance)
    {
        return std::nullopt;
    }

    const vec2 point{ray.origin + dir * t};
    const vec2 offset{point - c.center};
    const vec2 hit_normal{length_squared(offset) > 0.0f ? normalize(offset) : -dir};
    return ray_hit2{t, point, hit_normal};
}

std::optional<ray_hit2> raycast(const ray2& ray, const segment2& seg, float max_distance)
{
    if (max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    if (dir_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec2 dir{ray.direction / dir_len};
    const vec2 s_vec{seg.end - seg.start};
    const float seg_len_sq{length_squared(s_vec)};
    const vec2 diff{seg.start - ray.origin};

    if (seg_len_sq == 0.0f)
    {
        const float proj{dot(diff, dir)};
        if (proj < 0.0f || proj > max_distance)
        {
            return std::nullopt;
        }
        const vec2 closest{ray.origin + dir * proj};
        if (distance_squared(closest, seg.start) > epsilon * epsilon)
        {
            return std::nullopt;
        }
        return ray_hit2{proj, seg.start, -dir};
    }

    const auto cross2 = [](vec2 lhs, vec2 rhs)
    {
        return lhs.x * rhs.y - lhs.y * rhs.x;
    };

    const float denom{cross2(dir, s_vec)};
    if (std::abs(denom) < 1e-8f)
    {
        // 평행 또는 공선
        if (std::abs(cross2(diff, dir)) > epsilon)
        {
            return std::nullopt;
        }
        float t0{dot(seg.start - ray.origin, dir)};
        float t1{dot(seg.end - ray.origin, dir)};
        if (t0 > t1)
        {
            std::swap(t0, t1);
        }
        if (t1 < 0.0f || t0 > max_distance)
        {
            return std::nullopt;
        }
        const float hit_distance{std::max(0.0f, t0)};
        return ray_hit2{hit_distance, ray.origin + dir * hit_distance, -dir};
    }

    const float t{cross2(diff, s_vec) / denom};
    const float u{cross2(diff, dir) / denom};
    if (t < 0.0f || t > max_distance || u < -epsilon || u > 1.0f + epsilon)
    {
        return std::nullopt;
    }

    vec2 seg_normal{normalize(vec2{-s_vec.y, s_vec.x})};
    if (dot(seg_normal, dir) > 0.0f)
    {
        seg_normal = -seg_normal;
    }
    return ray_hit2{t, ray.origin + dir * t, seg_normal};
}

std::optional<ray_hit3> raycast(const ray3& ray, const aabb3& box, float max_distance)
{
    if (!is_valid(box) || max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    if (dir_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec3 dir{ray.direction / dir_len};
    const slab_result<vec3> slab{intersect_slab_3d(ray.origin, dir, box, max_distance)};
    if (!slab.hit)
    {
        return std::nullopt;
    }

    const float hit_distance{slab.inside ? 0.0f : slab.t_min};
    const vec3 hit_normal{slab.inside ? -dir : slab.normal};
    return ray_hit3{hit_distance, ray.origin + dir * hit_distance, hit_normal};
}

std::optional<ray_hit3> raycast(const ray3& ray, const obb3& box, float max_distance)
{
    return raycast_box<ray_hit3>(ray, box, max_distance);
}

std::optional<ray_hit3> raycast(const ray3& ray, const capsule3& cap, float max_distance)
{
    return raycast_capsule<sphere, ray_hit3>(ray, cap, max_distance);
}

std::optional<ray_hit3> raycast(const ray3& ray, const sphere& s, float max_distance)
{
    if (s.radius < 0.0f || max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    if (dir_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec3 dir{ray.direction / dir_len};
    const vec3 m{ray.origin - s.center};
    const float b{dot(m, dir)};
    const float c_term{dot(m, m) - s.radius * s.radius};

    if (c_term <= 0.0f)
    {
        const vec3 hit_normal{length_squared(m) > 0.0f ? normalize(m) : -dir};
        return ray_hit3{0.0f, ray.origin, hit_normal};
    }
    if (b > 0.0f)
    {
        return std::nullopt;
    }

    const float discriminant{s.radius * s.radius - length_squared(cross(m, dir))};
    if (discriminant < 0.0f)
    {
        return std::nullopt;
    }

    const float t{std::max(0.0f, -b - std::sqrt(discriminant))};
    if (t > max_distance)
    {
        return std::nullopt;
    }

    const vec3 point{ray.origin + dir * t};
    const vec3 offset{point - s.center};
    const vec3 hit_normal{length_squared(offset) > 0.0f ? normalize(offset) : -dir};
    return ray_hit3{t, point, hit_normal};
}

std::optional<ray_hit3> raycast(const ray3& ray, const plane& p, float max_distance)
{
    if (max_distance < 0.0f || std::isnan(max_distance))
    {
        return std::nullopt;
    }
    const float dir_len{length(ray.direction)};
    const float normal_len{length(p.normal)};
    if (dir_len == 0.0f || normal_len == 0.0f)
    {
        return std::nullopt;
    }

    const vec3 dir{ray.direction / dir_len};
    const vec3 n{p.normal / normal_len};
    const float d{p.distance / normal_len};
    const float signed_dist{dot(n, ray.origin) + d};
    const float denom{dot(n, dir)};

    if (std::abs(denom) < 1e-8f)
    {
        if (std::abs(signed_dist) <= epsilon)
        {
            return ray_hit3{0.0f, ray.origin, -dir};
        }
        return std::nullopt;
    }

    const float t{-signed_dist / denom};
    if (t < 0.0f || t > max_distance)
    {
        return std::nullopt;
    }

    const vec3 hit_normal{denom <= 0.0f ? n : -n};
    return ray_hit3{t, ray.origin + dir * t, hit_normal};
}
} // namespace nori::math
