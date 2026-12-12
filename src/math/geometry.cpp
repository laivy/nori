#include <cmath>

#include <nori/math/geometry.hpp>

namespace nori::math
{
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
    return {new_center - new_extents, new_center + new_extents};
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
