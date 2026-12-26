#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <type_traits>

#include <nori/math/geometry.hpp>

namespace nori::math
{
struct dvec3
{
    double x;
    double y;
    double z;
};

constexpr dvec3 operator+(dvec3 a, dvec3 b)
{
    return dvec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

constexpr dvec3 operator-(dvec3 a, dvec3 b)
{
    return dvec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

constexpr dvec3 operator-(dvec3 v)
{
    return dvec3{-v.x, -v.y, -v.z};
}

constexpr dvec3 operator*(dvec3 v, double scale)
{
    return dvec3{v.x * scale, v.y * scale, v.z * scale};
}

constexpr double dot(dvec3 a, dvec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr dvec3 cross(dvec3 a, dvec3 b)
{
    return dvec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

constexpr dvec3 widen(vec2 v)
{
    return dvec3{v.x, v.y, 0.0};
}

constexpr dvec3 widen(vec3 v)
{
    return dvec3{v.x, v.y, v.z};
}

template <typename Vec>
Vec narrow(dvec3 v)
{
    if constexpr (std::is_same_v<Vec, vec2>)
    {
        return vec2{static_cast<float>(v.x), static_cast<float>(v.y)};
    }
    else
    {
        return vec3{static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
    }
}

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

struct separating_axes
{
    std::array<dvec3, 15> values;
    std::size_t count;
};

separating_axes candidate_axes(const collision_shape& a, const collision_shape& b);
double extent(const collision_shape& shape, dvec3 direction);
dvec3 contact_point(const collision_shape& a, const collision_shape& b, dvec3 movement, dvec3 normal);

struct feature
{
    dvec3 perpendicular(dvec3 v) const;
    bool contains_projection(dvec3 v) const;

    dvec3 center;
    std::array<span_axis, 2> axes;
    std::size_t count;
    dvec3 normal;
};

template <typename Callback>
void visit_features(const collision_shape& a, const collision_shape& b, Callback callback)
{
    const auto visit = [&](const auto& self, std::size_t index, feature part) -> void
    {
        if (index == a.count + b.count)
        {
            if (part.count == 2)
            {
                const dvec3 n{cross(part.axes[0].direction, part.axes[1].direction)};
                const double squared{dot(n, n)};
                if (squared == 0.0)
                {
                    return;
                }
                part.normal = n * (1.0 / std::sqrt(squared));
            }
            callback(part);
            return;
        }
        const span_axis axis{index < a.count ? a.axes[index] : b.axes[index - a.count]};
        if (axis.half == 0.0)
        {
            self(self, index + 1, part);
            return;
        }

        const dvec3 offset{axis.direction * axis.half};
        const dvec3 center{part.center};
        part.center = center - offset;
        self(self, index + 1, part);
        part.center = center + offset;
        self(self, index + 1, part);
        if (part.count + 1 < a.dimension)
        {
            part.center = center;
            part.axes[part.count++] = axis;
            self(self, index + 1, part);
        }
    };
    visit(visit, 0, feature{});
}
} // namespace nori::math
