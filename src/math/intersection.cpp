#include <algorithm>
#include <cmath>
#include <limits>

#include <nori/math/intersection.hpp>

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

    for (int axis{0}; axis < 2; ++axis)
    {
        if (std::abs(dirs[axis]) < 1e-8f)
        {
            if (origins[axis] < mins[axis] || origins[axis] > maxs[axis])
            {
                return {false, false, 0.0f, {}};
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
            return {false, false, 0.0f, {}};
        }
    }

    return {true, !entered, t_min, hit_normal};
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

    for (int axis{0}; axis < 3; ++axis)
    {
        if (std::abs(dirs[axis]) < 1e-8f)
        {
            if (origins[axis] < mins[axis] || origins[axis] > maxs[axis])
            {
                return {false, false, 0.0f, {}};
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
            return {false, false, 0.0f, {}};
        }
    }

    return {true, !entered, t_min, hit_normal};
}
} // namespace

namespace nori::math
{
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

    const float discriminant{b * b - c_term};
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

    const float discriminant{b * b - c_term};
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
