#include <cmath>
#include <cstddef>
#include <utility>

#include <nori/math/matrix.hpp>

namespace nori::math
{
mat3x2 inverse(const mat3x2& value)
{
    const double divisor{static_cast<double>(value.m11) * value.m22 - static_cast<double>(value.m12) * value.m21};
    return mat3x2{
        static_cast<float>(value.m22 / divisor),
        static_cast<float>(-value.m12 / divisor),
        static_cast<float>(-value.m21 / divisor),
        static_cast<float>(value.m11 / divisor),
        static_cast<float>((static_cast<double>(value.m32) * value.m21 - static_cast<double>(value.m31) * value.m22) / divisor),
        static_cast<float>((static_cast<double>(value.m31) * value.m12 - static_cast<double>(value.m32) * value.m11) / divisor),
    };
}

mat3x2 rotation_matrix_2d(float radians, vec2 origin)
{
    const float c{std::cos(radians)};
    const float s{std::sin(radians)};
    return mat3x2{c, s, -s, c, origin.x * (1.0f - c) + origin.y * s, origin.y * (1.0f - c) - origin.x * s};
}

mat4 inverse(const mat4& value)
{
    float rows[4][8]{
        {value.m11, value.m12, value.m13, value.m14, 1.0f, 0.0f, 0.0f, 0.0f},
        {value.m21, value.m22, value.m23, value.m24, 0.0f, 1.0f, 0.0f, 0.0f},
        {value.m31, value.m32, value.m33, value.m34, 0.0f, 0.0f, 1.0f, 0.0f},
        {value.m41, value.m42, value.m43, value.m44, 0.0f, 0.0f, 0.0f, 1.0f}
    };
    for (std::size_t i{0}; i < 4; ++i)
    {
        std::size_t pivot{i};
        for (std::size_t j{i + 1}; j < 4; ++j)
        {
            if (std::abs(rows[j][i]) > std::abs(rows[pivot][i]))
            {
                pivot = j;
            }
        }
        std::swap(rows[i], rows[pivot]);
        const float divisor{rows[i][i]};
        for (float& component : rows[i])
        {
            component /= divisor;
        }
        for (std::size_t j{0}; j < 4; ++j)
        {
            if (j == i)
            {
                continue;
            }
            const float factor{rows[j][i]};
            for (std::size_t k{0}; k < 8; ++k)
            {
                rows[j][k] -= factor * rows[i][k];
            }
        }
    }
    return mat4{
        rows[0][4], rows[0][5], rows[0][6], rows[0][7],
        rows[1][4], rows[1][5], rows[1][6], rows[1][7],
        rows[2][4], rows[2][5], rows[2][6], rows[2][7],
        rows[3][4], rows[3][5], rows[3][6], rows[3][7]
    };
}

mat4 look_at(vec3 eye, vec3 target, vec3 up)
{
    return look_to(eye, target - eye, up);
}

mat4 look_to(vec3 eye, vec3 direction, vec3 up)
{
    const vec3 z{normalize(direction)};
    const vec3 x{normalize(cross(normalize(up), z))};
    const vec3 y{cross(z, x)};
    return mat4{
        x.x, y.x, z.x, 0.0f,
        x.y, y.y, z.y, 0.0f,
        x.z, y.z, z.z, 0.0f,
        -dot(x, eye), -dot(y, eye), -dot(z, eye), 1.0f
    };
}

mat4 perspective_fov(float fov_y, float aspect_ratio, float near_z, float far_z)
{
    const float y{1.0f / std::tan(fov_y * 0.5f)};
    const float depth{far_z / (far_z - near_z)};
    return mat4{
        y / aspect_ratio, 0.0f, 0.0f, 0.0f,
        0.0f, y, 0.0f, 0.0f,
        0.0f, 0.0f, depth, 1.0f,
        0.0f, 0.0f, -near_z * depth, 0.0f
    };
}

mat4 perspective(float width, float height, float near_z, float far_z)
{
    return perspective_off_center(-width * 0.5f, width * 0.5f, -height * 0.5f, height * 0.5f, near_z, far_z);
}

mat4 orthographic(float width, float height, float near_z, float far_z)
{
    return orthographic_off_center(-width * 0.5f, width * 0.5f, -height * 0.5f, height * 0.5f, near_z, far_z);
}

mat4 perspective_off_center(float left, float right, float bottom, float top, float near_z, float far_z)
{
    const float inv_width{1.0f / (right - left)};
    const float inv_height{1.0f / (top - bottom)};
    const float depth{far_z / (far_z - near_z)};
    return mat4{
        2.0f * near_z * inv_width, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f * near_z * inv_height, 0.0f, 0.0f,
        -(right + left) * inv_width, -(top + bottom) * inv_height, depth, 1.0f,
        0.0f, 0.0f, -near_z * depth, 0.0f
    };
}

mat4 orthographic_off_center(float left, float right, float bottom, float top, float near_z, float far_z)
{
    const float inv_width{1.0f / (right - left)};
    const float inv_height{1.0f / (top - bottom)};
    const float depth{1.0f / (far_z - near_z)};
    return mat4{
        2.0f * inv_width, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f * inv_height, 0.0f, 0.0f,
        0.0f, 0.0f, depth, 0.0f,
        -(right + left) * inv_width, -(top + bottom) * inv_height, -near_z * depth, 1.0f
    };
}

vec3 transform_normal(vec3 value, const mat4& matrix)
{
    const mat4 linear{
        matrix.m11, matrix.m12, matrix.m13, 0.0f,
        matrix.m21, matrix.m22, matrix.m23, 0.0f,
        matrix.m31, matrix.m32, matrix.m33, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    return transform_vector(value, transpose(inverse(linear)));
}
} // namespace nori::math
