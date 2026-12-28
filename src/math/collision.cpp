#include <algorithm>

#include "collision.hpp"

namespace
{
constexpr std::array<nori::math::dvec3, 3> basis{{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}};

nori::math::dvec3 unit(nori::math::dvec3 v)
{
    return v * (1.0 / std::sqrt(dot(v, v)));
}

nori::math::dvec3 canonical(nori::math::dvec3 v)
{
    const double first{v.x != 0.0 ? v.x : (v.y != 0.0 ? v.y : v.z)};
    return first < 0.0 ? -v : v;
}

nori::math::detail::collision_shape capsule_shape(nori::math::dvec3 start, nori::math::dvec3 end, double radius, std::size_t dimension)
{
    const nori::math::dvec3 delta{end - start};
    nori::math::detail::collision_shape result{(start + end) * 0.5, radius, {}, 0, dimension};
    if (const double squared{dot(delta, delta)}; squared > 0.0)
    {
        result.axes[0] = nori::math::detail::span_axis{canonical(unit(delta)), std::sqrt(squared) * 0.5};
        result.count = 1;
    }
    return result;
}

struct contact_points
{
    void add(nori::math::dvec3 point)
    {
        for (std::size_t i{0}; i < count; ++i)
        {
            const nori::math::dvec3 delta{points[i] - point};
            if (dot(delta, delta) <= tolerance * tolerance)
            {
                return;
            }
        }
        if (count < points.size())
        {
            points[count++] = point;
        }
    }

    std::array<nori::math::dvec3, 16> points;
    std::size_t count;
    double tolerance;
};

void clip_segment(nori::math::dvec3 center, nori::math::detail::span_axis edge, const nori::math::detail::collision_shape& box, contact_points& out)
{
    double low{-edge.half};
    double high{edge.half};
    for (std::size_t i{0}; i < box.count; ++i)
    {
        const nori::math::detail::span_axis face{box.axes[i]};
        const double origin{dot(center - box.center, face.direction)};
        const double slope{dot(edge.direction, face.direction)};
        if (std::abs(slope) < 1e-14)
        {
            if (std::abs(origin) > face.half + out.tolerance)
            {
                return;
            }
            continue;
        }
        const double middle{-origin / slope};
        const double half{face.half / std::abs(slope)};
        low = std::max(low, middle - half);
        high = std::min(high, middle + half);
        if (low > high + out.tolerance)
        {
            return;
        }
    }
    out.add(center + edge.direction * low);
    out.add(center + edge.direction * high);
}

void clip_edges(const nori::math::detail::collision_shape& shape, const nori::math::detail::collision_shape& box, contact_points& out)
{
    for (std::size_t i{0}; i < shape.count; ++i)
    {
        const std::size_t edge_count{std::size_t{1} << (shape.count - 1)};
        for (std::size_t mask{0}; mask < edge_count; ++mask)
        {
            nori::math::dvec3 center{shape.center};
            for (std::size_t j{1}; j < shape.count; ++j)
            {
                const nori::math::detail::span_axis other{shape.axes[(i + j) % shape.count]};
                const bool positive{(mask & (std::size_t{1} << (j - 1))) != 0};
                center = center + other.direction * (positive ? other.half : -other.half);
            }
            clip_segment(center, shape.axes[i], box, out);
        }
    }
}

nori::math::dvec3 segment_contact(const nori::math::detail::collision_shape& a, const nori::math::detail::collision_shape& b)
{
    const nori::math::detail::span_axis u{a.axes[0]};
    const nori::math::detail::span_axis v{b.axes[0]};
    const nori::math::dvec3 delta{a.center - b.center};
    const nori::math::dvec3 normal{cross(v.direction, u.direction)};
    const double squared{dot(normal, normal)};
    if (squared > 0.0)
    {
        const double t{dot(cross(delta, u.direction), normal) / squared};
        return b.center + v.direction * std::clamp(t, -v.half, v.half);
    }
    const double center{dot(delta, v.direction)};
    const double low{std::max(-v.half, center - u.half)};
    const double high{std::min(v.half, center + u.half)};
    return b.center + v.direction * ((low + high) * 0.5);
}
} // namespace

namespace nori::math::detail
{
collision_shape make_shape(const circle& c)
{
    return collision_shape{widen(c.center), c.radius, {}, 0, 2};
}

collision_shape make_shape(const sphere& s)
{
    return collision_shape{widen(s.center), s.radius, {}, 0, 3};
}

collision_shape make_shape(const aabb2& box)
{
    const dvec3 half{(widen(box.max) - widen(box.min)) * 0.5};
    return collision_shape{widen(box.min) + half, 0.0, {{{basis[0], half.x}, {basis[1], half.y}}}, 2, 2};
}

collision_shape make_shape(const aabb3& box)
{
    const dvec3 half{(widen(box.max) - widen(box.min)) * 0.5};
    return collision_shape{widen(box.min) + half, 0.0, {{{basis[0], half.x}, {basis[1], half.y}, {basis[2], half.z}}}, 3, 3};
}

collision_shape make_shape(const obb2& box)
{
    const double angle{box.rotation};
    const double c{std::cos(angle)};
    const double s{std::sin(angle)};
    return collision_shape{widen(box.center), 0.0, {{{{c, s, 0.0}, box.extents.x}, {{-s, c, 0.0}, box.extents.y}}}, 2, 2};
}

collision_shape make_shape(const obb3& box)
{
    const dvec3 imaginary{box.rotation.x, box.rotation.y, box.rotation.z};
    const double w{box.rotation.w};
    const double scale{2.0 / (dot(imaginary, imaginary) + w * w)};
    const auto rotated = [&](dvec3 v)
    {
        const dvec3 offset{cross(imaginary, v) * scale};
        return v + offset * w + cross(imaginary, offset);
    };
    return collision_shape{widen(box.center), 0.0, {{{rotated(basis[0]), box.extents.x}, {rotated(basis[1]), box.extents.y}, {rotated(basis[2]), box.extents.z}}}, 3, 3};
}

collision_shape make_shape(const capsule2& cap)
{
    return capsule_shape(widen(cap.axis.start), widen(cap.axis.end), cap.radius, 2);
}

collision_shape make_shape(const capsule3& cap)
{
    return capsule_shape(widen(cap.axis.start), widen(cap.axis.end), cap.radius, 3);
}

separating_axes candidate_axes(const collision_shape& a, const collision_shape& b)
{
    separating_axes result{};
    const auto add = [&](dvec3 axis)
    {
        if (dot(axis, axis) > 0.0)
        {
            result.values[result.count++] = unit(axis);
        }
    };
    for (const collision_shape* shape : {&a, &b})
    {
        if (shape->count >= 2)
        {
            for (std::size_t i{0}; i < shape->count; ++i)
            {
                add(shape->axes[i].direction);
            }
        }
    }
    if (a.dimension == 3)
    {
        for (std::size_t i{0}; i < a.count; ++i)
        {
            for (std::size_t j{0}; j < b.count; ++j)
            {
                const dvec3 n{cross(a.axes[i].direction, b.axes[j].direction)};
                add(canonical(n));
            }
        }
    }
    else
    {
        for (const collision_shape* shape : {&a, &b})
        {
            if (shape->count == 1)
            {
                add(canonical(cross(basis[2], shape->axes[0].direction)));
            }
        }
    }

    if (a.count >= 2 || b.count >= 2)
    {
        return result;
    }
    if (a.count + b.count == 0)
    {
        for (std::size_t i{0}; i < a.dimension; ++i)
        {
            add(basis[i]);
        }
        return result;
    }
    const dvec3 u{a.count == 1 ? a.axes[0].direction : b.axes[0].direction};
    if (a.dimension == 3)
    {
        if (result.count == 1)
        {
            const dvec3 n{result.values[0]};
            add(canonical(cross(n, u)));
            add(canonical(cross(n, b.axes[0].direction)));
            return result;
        }
        const dvec3 v{cross(u, cross(basis[0], u))};
        add(dot(v, v) > 0.0 ? v : basis[1]);
        add(canonical(cross(u, result.values[0])));
    }
    add(u);
    return result;
}

double extent(const collision_shape& shape, dvec3 direction)
{
    double radius{0.0};
    for (std::size_t i{0}; i < shape.count; ++i)
    {
        const span_axis axis{shape.axes[i]};
        radius += std::abs(dot(direction, axis.direction)) * axis.half;
    }
    return radius;
}

dvec3 contact_point(const collision_shape& a, const collision_shape& b, dvec3 movement, dvec3 normal)
{
    if (b.count == 0)
    {
        return b.center + normal * b.radius;
    }
    if (a.count == 0)
    {
        return a.center + movement - normal * a.radius;
    }
    collision_shape shifted{a};
    shifted.center = a.center + movement - normal * (a.radius + b.radius);
    if (a.count == 1 && b.count == 1)
    {
        return segment_contact(shifted, b) + normal * b.radius;
    }

    double scale{std::max(a.radius, b.radius)};
    for (const collision_shape* shape : {&a, &b})
    {
        for (std::size_t i{0}; i < shape->count; ++i)
        {
            scale = std::max(scale, shape->axes[i].half);
        }
    }
    contact_points contacts{{}, 0, 1e-10 * scale};
    if (b.count >= 2)
    {
        clip_edges(shifted, b, contacts);
    }
    if (a.count >= 2)
    {
        clip_edges(b, shifted, contacts);
    }

    dvec3 point{};
    if (contacts.count > 0)
    {
        for (std::size_t i{0}; i < contacts.count; ++i)
        {
            point = point + contacts.points[i];
        }
        point = point * (1.0 / static_cast<double>(contacts.count));
    }
    else
    {
        point = b.center;
        for (std::size_t i{0}; i < b.count; ++i)
        {
            const span_axis axis{b.axes[i]};
            point = point + axis.direction * std::clamp(dot(shifted.center - b.center, axis.direction), -axis.half, axis.half);
        }
    }
    return point + normal * b.radius;
}

dvec3 feature::perpendicular(dvec3 v) const
{
    if (count == 0)
    {
        return v;
    }
    if (count == 1)
    {
        const dvec3 u{axes[0].direction};
        return cross(u, cross(v, u));
    }
    return normal * dot(normal, v);
}

bool feature::contains_projection(dvec3 v) const
{
    if (count == 0)
    {
        return true;
    }
    const dvec3 x{axes[0].direction};
    if (count == 1)
    {
        return std::abs(dot(v, x)) <= axes[0].half;
    }
    const dvec3 y{axes[1].direction};
    const double area{dot(cross(x, y), normal)};
    return std::abs(dot(cross(v, y), normal)) <= axes[0].half * area && std::abs(dot(cross(x, v), normal)) <= axes[1].half * area;
}
} // namespace nori::math::detail
