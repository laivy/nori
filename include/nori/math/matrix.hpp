#pragma once
#include <nori/math/vector.hpp>

namespace nori::math
{
struct mat4
{
    constexpr bool operator==(const mat4&) const noexcept = default;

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

    static const mat4 identity;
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

[[nodiscard]] constexpr mat4 transpose(const mat4& value) noexcept
{
    return {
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

[[nodiscard]] constexpr vec4 operator*(vec4 lhs, const mat4& rhs) noexcept
{
    return {
        lhs.x * rhs.m11 + lhs.y * rhs.m21 + lhs.z * rhs.m31 + lhs.w * rhs.m41,
        lhs.x * rhs.m12 + lhs.y * rhs.m22 + lhs.z * rhs.m32 + lhs.w * rhs.m42,
        lhs.x * rhs.m13 + lhs.y * rhs.m23 + lhs.z * rhs.m33 + lhs.w * rhs.m43,
        lhs.x * rhs.m14 + lhs.y * rhs.m24 + lhs.z * rhs.m34 + lhs.w * rhs.m44,
    };
}

[[nodiscard]] constexpr mat4 operator*(const mat4& lhs, const mat4& rhs) noexcept
{
    return {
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

[[nodiscard]] constexpr float determinant(const mat4& value) noexcept
{
    const auto minor = [](double a, double b, double c, double d, double e, double f, double g, double h, double i)
    {
        return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    };
    return static_cast<float>(value.m11 * minor(value.m22, value.m23, value.m24, value.m32, value.m33, value.m34, value.m42, value.m43, value.m44)
        - value.m12 * minor(value.m21, value.m23, value.m24, value.m31, value.m33, value.m34, value.m41, value.m43, value.m44)
        + value.m13 * minor(value.m21, value.m22, value.m24, value.m31, value.m32, value.m34, value.m41, value.m42, value.m44)
        - value.m14 * minor(value.m21, value.m22, value.m23, value.m31, value.m32, value.m33, value.m41, value.m42, value.m43));
}

// 가역 행렬 입력, 역행렬의 각 성분은 float로 표현 가능한 범위
[[nodiscard]] mat4 inverse(const mat4& value) noexcept;

[[nodiscard]] constexpr mat4 translation_matrix(vec3 position) noexcept
{
    return {1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            position.x, position.y, position.z, 1.0f};
}

[[nodiscard]] constexpr mat4 scale_matrix(vec3 scale) noexcept
{
    return {scale.x, 0.0f, 0.0f, 0.0f,
            0.0f, scale.y, 0.0f, 0.0f,
            0.0f, 0.0f, scale.z, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f};
}

// Left-handed, 영 벡터가 아닌 비평행 시선 및 up 입력
[[nodiscard]] mat4 look_at(vec3 eye, vec3 target, vec3 up) noexcept;
[[nodiscard]] mat4 look_to(vec3 eye, vec3 direction, vec3 up) noexcept;

// Left-handed, 깊이 [0, 1], near_z와 far_z는 서로 다른 유한한 값
// 원근 투영은 양수 near_z/far_z, 0 < fov_y < pi, 양수 aspect_ratio 입력
[[nodiscard]] mat4 perspective_fov(float fov_y, float aspect_ratio, float near_z, float far_z) noexcept;
// 양수 width/height 입력, 원근 투영의 크기는 near_z 평면 기준
[[nodiscard]] mat4 perspective(float width, float height, float near_z, float far_z) noexcept;
[[nodiscard]] mat4 orthographic(float width, float height, float near_z, float far_z) noexcept;
// left < right, bottom < top, 원근 투영의 경계는 near_z 평면 기준
[[nodiscard]] mat4 perspective_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept;
[[nodiscard]] mat4 orthographic_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept;

// Affine 행렬 입력
[[nodiscard]] constexpr vec3 transform_point(vec3 value, const mat4& matrix) noexcept
{
    const vec4 result{vec4{value.x, value.y, value.z, 1.0f} * matrix};
    return {result.x, result.y, result.z};
}

[[nodiscard]] constexpr vec3 transform_direction(vec3 value, const mat4& matrix) noexcept
{
    const vec4 result{vec4{value.x, value.y, value.z, 0.0f} * matrix};
    return {result.x, result.y, result.z};
}

// 동차 좌표 변환 결과의 w가 0이 아닌 입력
[[nodiscard]] constexpr vec3 project_point(vec3 value, const mat4& matrix) noexcept
{
    const vec4 result{vec4{value.x, value.y, value.z, 1.0f} * matrix};
    return vec3{result.x, result.y, result.z} / result.w;
}

// 가역 affine 행렬의 역전치 선형 변환, 정규화하지 않음
[[nodiscard]] vec3 transform_normal(vec3 value, const mat4& matrix) noexcept;
}
