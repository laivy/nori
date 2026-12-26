#include <cmath>

#include <nori/math/geometry.hpp>

namespace nori::math
{
aabb2 bounds(const obb2& box)
{
    const float c{std::abs(std::cos(box.rotation))};
    const float s{std::abs(std::sin(box.rotation))};
    const vec2 half{c * box.extents.x + s * box.extents.y, s * box.extents.x + c * box.extents.y};
    return aabb2{box.center - half, box.center + half};
}

aabb3 bounds(const obb3& box)
{
    const vec3 half{
        abs(rotate(box.rotation, {1.0f, 0.0f, 0.0f})) * box.extents.x +
        abs(rotate(box.rotation, {0.0f, 1.0f, 0.0f})) * box.extents.y +
        abs(rotate(box.rotation, {0.0f, 0.0f, 1.0f})) * box.extents.z
    };
    return aabb3{box.center - half, box.center + half};
}

aabb3 transform_aabb(const aabb3& box, const mat4& matrix)
{
    if (!is_valid(box))
    {
        return box;
    }

    const vec3 new_center{transform_point(center(box), matrix)};
    const vec3 half{extents(box)};
    const vec3 new_extents{
        std::abs(matrix.m11) * half.x + std::abs(matrix.m21) * half.y + std::abs(matrix.m31) * half.z,
        std::abs(matrix.m12) * half.x + std::abs(matrix.m22) * half.y + std::abs(matrix.m32) * half.z,
        std::abs(matrix.m13) * half.x + std::abs(matrix.m23) * half.y + std::abs(matrix.m33) * half.z
    };
    return aabb3{new_center - new_extents, new_center + new_extents};
}

frustum extract_frustum(const mat4& view_projection)
{
    frustum result{{plane{{view_projection.m14 + view_projection.m11, view_projection.m24 + view_projection.m21, view_projection.m34 + view_projection.m31}, view_projection.m44 + view_projection.m41}, plane{{view_projection.m14 - view_projection.m11, view_projection.m24 - view_projection.m21, view_projection.m34 - view_projection.m31}, view_projection.m44 - view_projection.m41}, plane{{view_projection.m14 + view_projection.m12, view_projection.m24 + view_projection.m22, view_projection.m34 + view_projection.m32}, view_projection.m44 + view_projection.m42}, plane{{view_projection.m14 - view_projection.m12, view_projection.m24 - view_projection.m22, view_projection.m34 - view_projection.m32}, view_projection.m44 - view_projection.m42}, plane{{view_projection.m13, view_projection.m23, view_projection.m33}, view_projection.m43}, plane{{view_projection.m14 - view_projection.m13, view_projection.m24 - view_projection.m23, view_projection.m34 - view_projection.m33}, view_projection.m44 - view_projection.m43}}};

    for (plane& face : result.planes)
    {
        const float magnitude{length(face.normal)};
        if (magnitude > 0.0f)
        {
            face.normal /= magnitude;
            face.distance /= magnitude;
        }
    }

    return result;
}
} // namespace nori::math
