#pragma once
#include <concepts>

#include <nori/math/vector.hpp>

namespace nori::math
{
struct mat3x2
{
    constexpr bool operator==(const mat3x2&) const = default;

    static const mat3x2 identity;

    float m11;
    float m12;
    float m21;
    float m22;
    float m31;
    float m32;
};

inline constexpr mat3x2 mat3x2::identity{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};

constexpr mat3x2 operator*(const mat3x2& lhs, const mat3x2& rhs)
{
    return mat3x2{
        lhs.m11 * rhs.m11 + lhs.m12 * rhs.m21,
        lhs.m11 * rhs.m12 + lhs.m12 * rhs.m22,
        lhs.m21 * rhs.m11 + lhs.m22 * rhs.m21,
        lhs.m21 * rhs.m12 + lhs.m22 * rhs.m22,
        lhs.m31 * rhs.m11 + lhs.m32 * rhs.m21 + rhs.m31,
        lhs.m31 * rhs.m12 + lhs.m32 * rhs.m22 + rhs.m32,
    };
}

constexpr float determinant(const mat3x2& value)
{
    return value.m11 * value.m22 - value.m12 * value.m21;
}

mat3x2 inverse(const mat3x2& value);

constexpr mat3x2 translation_matrix_2d(vec2 position)
{
    return mat3x2{1.0f, 0.0f, 0.0f, 1.0f, position.x, position.y};
}

constexpr mat3x2 scale_matrix_2d(vec2 scale, vec2 origin = {})
{
    return mat3x2{scale.x, 0.0f, 0.0f, scale.y, origin.x * (1.0f - scale.x), origin.y * (1.0f - scale.y)};
}

mat3x2 rotation_matrix_2d(float radians, vec2 origin = {});

constexpr vec2 transform_vector(vec2 value, const mat3x2& matrix)
{
    return vec2{value.x * matrix.m11 + value.y * matrix.m21, value.x * matrix.m12 + value.y * matrix.m22};
}

constexpr vec2 transform_point(vec2 value, const mat3x2& matrix)
{
    return transform_vector(value, matrix) + vec2{matrix.m31, matrix.m32};
}

struct mat4
{
    constexpr bool operator==(const mat4&) const = default;

    static const mat4 identity;

    float m11;
    float m12;
    float m13;
    float m14;
    float m21;
    float m22;
    float m23;
    float m24;
    float m31;
    float m32;
    float m33;
    float m34;
    float m41;
    float m42;
    float m43;
    float m44;
};

inline constexpr mat4 mat4::identity{
    1.0f,
    0.0f,
    0.0f,
    0.0f,
    0.0f,
    1.0f,
    0.0f,
    0.0f,
    0.0f,
    0.0f,
    1.0f,
    0.0f,
    0.0f,
    0.0f,
    0.0f,
    1.0f,
};

constexpr mat4 transpose(const mat4& value)
{
    return mat4{
        value.m11,
        value.m21,
        value.m31,
        value.m41,
        value.m12,
        value.m22,
        value.m32,
        value.m42,
        value.m13,
        value.m23,
        value.m33,
        value.m43,
        value.m14,
        value.m24,
        value.m34,
        value.m44,
    };
}

constexpr vec4 operator*(vec4 lhs, const mat4& rhs)
{
    return vec4{
        lhs.x * rhs.m11 + lhs.y * rhs.m21 + lhs.z * rhs.m31 + lhs.w * rhs.m41,
        lhs.x * rhs.m12 + lhs.y * rhs.m22 + lhs.z * rhs.m32 + lhs.w * rhs.m42,
        lhs.x * rhs.m13 + lhs.y * rhs.m23 + lhs.z * rhs.m33 + lhs.w * rhs.m43,
        lhs.x * rhs.m14 + lhs.y * rhs.m24 + lhs.z * rhs.m34 + lhs.w * rhs.m44,
    };
}

constexpr mat4 operator*(const mat4& lhs, const mat4& rhs)
{
    return mat4{
        lhs.m11 * rhs.m11 + lhs.m12 * rhs.m21 + lhs.m13 * rhs.m31 + lhs.m14 * rhs.m41,
        lhs.m11 * rhs.m12 + lhs.m12 * rhs.m22 + lhs.m13 * rhs.m32 + lhs.m14 * rhs.m42,
        lhs.m11 * rhs.m13 + lhs.m12 * rhs.m23 + lhs.m13 * rhs.m33 + lhs.m14 * rhs.m43,
        lhs.m11 * rhs.m14 + lhs.m12 * rhs.m24 + lhs.m13 * rhs.m34 + lhs.m14 * rhs.m44,
        lhs.m21 * rhs.m11 + lhs.m22 * rhs.m21 + lhs.m23 * rhs.m31 + lhs.m24 * rhs.m41,
        lhs.m21 * rhs.m12 + lhs.m22 * rhs.m22 + lhs.m23 * rhs.m32 + lhs.m24 * rhs.m42,
        lhs.m21 * rhs.m13 + lhs.m22 * rhs.m23 + lhs.m23 * rhs.m33 + lhs.m24 * rhs.m43,
        lhs.m21 * rhs.m14 + lhs.m22 * rhs.m24 + lhs.m23 * rhs.m34 + lhs.m24 * rhs.m44,
        lhs.m31 * rhs.m11 + lhs.m32 * rhs.m21 + lhs.m33 * rhs.m31 + lhs.m34 * rhs.m41,
        lhs.m31 * rhs.m12 + lhs.m32 * rhs.m22 + lhs.m33 * rhs.m32 + lhs.m34 * rhs.m42,
        lhs.m31 * rhs.m13 + lhs.m32 * rhs.m23 + lhs.m33 * rhs.m33 + lhs.m34 * rhs.m43,
        lhs.m31 * rhs.m14 + lhs.m32 * rhs.m24 + lhs.m33 * rhs.m34 + lhs.m34 * rhs.m44,
        lhs.m41 * rhs.m11 + lhs.m42 * rhs.m21 + lhs.m43 * rhs.m31 + lhs.m44 * rhs.m41,
        lhs.m41 * rhs.m12 + lhs.m42 * rhs.m22 + lhs.m43 * rhs.m32 + lhs.m44 * rhs.m42,
        lhs.m41 * rhs.m13 + lhs.m42 * rhs.m23 + lhs.m43 * rhs.m33 + lhs.m44 * rhs.m43,
        lhs.m41 * rhs.m14 + lhs.m42 * rhs.m24 + lhs.m43 * rhs.m34 + lhs.m44 * rhs.m44,
    };
}

constexpr float determinant(const mat4& value)
{
    const auto minor = [](float a, float b, float c, float d, float e, float f, float g, float h, float i)
    {
        return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    };
    return value.m11 * minor(value.m22, value.m23, value.m24, value.m32, value.m33, value.m34, value.m42, value.m43, value.m44) - value.m12 * minor(value.m21, value.m23, value.m24, value.m31, value.m33, value.m34, value.m41, value.m43, value.m44) + value.m13 * minor(value.m21, value.m22, value.m24, value.m31, value.m32, value.m34, value.m41, value.m42, value.m44) - value.m14 * minor(value.m21, value.m22, value.m23, value.m31, value.m32, value.m33, value.m41, value.m42, value.m43);
}

mat4 inverse(const mat4& value);

constexpr mat4 translation_matrix(vec3 position)
{
    return mat4{1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, position.x, position.y, position.z, 1.0f};
}

constexpr mat4 scale_matrix(vec3 scale)
{
    return mat4{scale.x, 0.0f, 0.0f, 0.0f, 0.0f, scale.y, 0.0f, 0.0f, 0.0f, 0.0f, scale.z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
}

mat4 look_at(vec3 eye, vec3 target, vec3 up);
mat4 look_to(vec3 eye, vec3 direction, vec3 up);

mat4 perspective_fov(float fov_y, float aspect_ratio, float near_z, float far_z);
mat4 perspective(float width, float height, float near_z, float far_z);
mat4 orthographic(float width, float height, float near_z, float far_z);
mat4 perspective_off_center(float left, float right, float bottom, float top, float near_z, float far_z);
mat4 orthographic_off_center(float left, float right, float bottom, float top, float near_z, float far_z);

constexpr vec3 transform_point(vec3 value, const mat4& matrix)
{
    const vec4 result{vec4{value.x, value.y, value.z, 1.0f} * matrix};
    return vec3{result.x, result.y, result.z};
}

constexpr vec3 transform_vector(vec3 value, const mat4& matrix)
{
    const vec4 result{vec4{value.x, value.y, value.z, 0.0f} * matrix};
    return vec3{result.x, result.y, result.z};
}

constexpr vec3 project(vec3 value, const std::same_as<mat4> auto& matrix)
{
    const vec4 result{vec4{value.x, value.y, value.z, 1.0f} * matrix};
    return vec3{result.x, result.y, result.z} / result.w;
}

vec3 transform_normal(vec3 value, const mat4& matrix);
} // namespace nori::math
