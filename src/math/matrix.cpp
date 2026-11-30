#include <algorithm>
#include <cmath>

#include <nori/math/matrix.hpp>

namespace nori::math
{
mat4 inverse(const mat4& value) noexcept
{
    double rows[4][8]{
        {value.m11, value.m12, value.m13, value.m14, 1.0, 0.0, 0.0, 0.0},
        {value.m21, value.m22, value.m23, value.m24, 0.0, 1.0, 0.0, 0.0},
        {value.m31, value.m32, value.m33, value.m34, 0.0, 0.0, 1.0, 0.0},
        {value.m41, value.m42, value.m43, value.m44, 0.0, 0.0, 0.0, 1.0}
    };
    for (int i{0}; i < 4; ++i)
    {
        int pivot{i};
        for (int j{i + 1}; j < 4; ++j)
        {
            if (std::abs(rows[j][i]) > std::abs(rows[pivot][i]))
            {
                pivot = j;
            }
        }
        std::swap(rows[i], rows[pivot]);
        const double divisor{rows[i][i]};
        for (double& component : rows[i])
        {
            component /= divisor;
        }
        for (int j{0}; j < 4; ++j)
        {
            if (j == i)
            {
                continue;
            }
            const double factor{rows[j][i]};
            for (int k{0}; k < 8; ++k)
            {
                rows[j][k] -= factor * rows[i][k];
            }
        }
    }
    return {
        static_cast<float>(rows[0][4]), static_cast<float>(rows[0][5]), static_cast<float>(rows[0][6]), static_cast<float>(rows[0][7]),
        static_cast<float>(rows[1][4]), static_cast<float>(rows[1][5]), static_cast<float>(rows[1][6]), static_cast<float>(rows[1][7]),
        static_cast<float>(rows[2][4]), static_cast<float>(rows[2][5]), static_cast<float>(rows[2][6]), static_cast<float>(rows[2][7]),
        static_cast<float>(rows[3][4]), static_cast<float>(rows[3][5]), static_cast<float>(rows[3][6]), static_cast<float>(rows[3][7])
    };
}

mat4 look_at(vec3 eye, vec3 target, vec3 up) noexcept
{
    return look_to(eye, target - eye, up);
}

mat4 look_to(vec3 eye, vec3 direction, vec3 up) noexcept
{
    const vec3 z{normalize(direction)};
    const vec3 x{normalize(cross(up, z))};
    const vec3 y{cross(z, x)};
    return {
        x.x, y.x, z.x, 0.0f,
        x.y, y.y, z.y, 0.0f,
        x.z, y.z, z.z, 0.0f,
        -dot(x, eye), -dot(y, eye), -dot(z, eye), 1.0f
    };
}

mat4 perspective_fov(float fov_y, float aspect_ratio, float near_z, float far_z) noexcept
{
    const float y{1.0f / std::tan(fov_y * 0.5f)};
    const float depth{far_z / (far_z - near_z)};
    return {
        y / aspect_ratio, 0.0f, 0.0f, 0.0f,
        0.0f, y, 0.0f, 0.0f,
        0.0f, 0.0f, depth, 1.0f,
        0.0f, 0.0f, -near_z * depth, 0.0f
    };
}

mat4 perspective(float width, float height, float near_z, float far_z) noexcept
{
    return perspective_off_center(-width * 0.5f, width * 0.5f, -height * 0.5f, height * 0.5f, near_z, far_z);
}

mat4 orthographic(float width, float height, float near_z, float far_z) noexcept
{
    return orthographic_off_center(-width * 0.5f, width * 0.5f, -height * 0.5f, height * 0.5f, near_z, far_z);
}

mat4 perspective_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept
{
    const float inv_width{1.0f / (right - left)};
    const float inv_height{1.0f / (top - bottom)};
    const float depth{far_z / (far_z - near_z)};
    return {
        2.0f * near_z * inv_width, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f * near_z * inv_height, 0.0f, 0.0f,
        -(right + left) * inv_width, -(top + bottom) * inv_height, depth, 1.0f,
        0.0f, 0.0f, -near_z * depth, 0.0f
    };
}

mat4 orthographic_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept
{
    const float inv_width{1.0f / (right - left)};
    const float inv_height{1.0f / (top - bottom)};
    const float depth{1.0f / (far_z - near_z)};
    return {
        2.0f * inv_width, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f * inv_height, 0.0f, 0.0f,
        0.0f, 0.0f, depth, 0.0f,
        -(right + left) * inv_width, -(top + bottom) * inv_height, -near_z * depth, 1.0f
    };
}

vec3 transform_normal(vec3 value, const mat4& matrix) noexcept
{
    // 평행 이동과 무관한 선형 성분만 역전치 변환
    const mat4 linear{
        matrix.m11, matrix.m12, matrix.m13, 0.0f,
        matrix.m21, matrix.m22, matrix.m23, 0.0f,
        matrix.m31, matrix.m32, matrix.m33, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    return transform_direction(value, transpose(inverse(linear)));
}
}
