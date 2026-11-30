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

// 중간 연산과 결과가 float로 표현 가능한 범위의 유한한 행렬 입력
[[nodiscard]] constexpr float determinant(const mat4& value) noexcept
{
    const auto minor = [](float a, float b, float c, float d, float e, float f, float g, float h, float i)
    {
        return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    };
    return value.m11 * minor(value.m22, value.m23, value.m24, value.m32, value.m33, value.m34, value.m42, value.m43, value.m44)
        - value.m12 * minor(value.m21, value.m23, value.m24, value.m31, value.m33, value.m34, value.m41, value.m43, value.m44)
        + value.m13 * minor(value.m21, value.m22, value.m24, value.m31, value.m32, value.m34, value.m41, value.m42, value.m44)
        - value.m14 * minor(value.m21, value.m22, value.m23, value.m31, value.m32, value.m33, value.m41, value.m42, value.m43);
}

// 유한한 가역 행렬 입력, 중간 연산 및 역행렬 성분은 float 표현 범위
// 단정밀도에서 수치적으로 가역인 행렬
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

// Left-handed, 유한한 벡터 입력, eye와 target은 서로 다르며 차이는 float로 표현 가능한 범위
// 시선과 up은 영 벡터가 아니며 정규화한 벡터의 외적은 영 벡터가 아닌 값
[[nodiscard]] mat4 look_at(vec3 eye, vec3 target, vec3 up) noexcept;
// Left-handed, 유한하고 영 벡터가 아닌 direction 및 up 입력
// 정규화한 두 벡터의 외적은 영 벡터가 아닌 값
[[nodiscard]] mat4 look_to(vec3 eye, vec3 direction, vec3 up) noexcept;

// Left-handed, 깊이 [0, 1], near_z와 far_z는 서로 다른 유한한 값
// 모든 원근 투영 함수는 양수 near_z/far_z 입력, fov_y는 (0, pi), aspect_ratio는 유한한 양수
[[nodiscard]] mat4 perspective_fov(float fov_y, float aspect_ratio, float near_z, float far_z) noexcept;
// 유한한 양수 width/height 입력, 원근 투영의 크기는 near_z 평면 기준
[[nodiscard]] mat4 perspective(float width, float height, float near_z, float far_z) noexcept;
[[nodiscard]] mat4 orthographic(float width, float height, float near_z, float far_z) noexcept;
// 유한한 경계 입력, left < right, bottom < top, 원근 투영의 경계는 near_z 평면 기준
[[nodiscard]] mat4 perspective_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept;
[[nodiscard]] mat4 orthographic_off_center(float left, float right, float bottom, float top, float near_z, float far_z) noexcept;

// Affine 행렬 입력
[[nodiscard]] constexpr vec3 transform_point(vec3 value, const mat4& matrix) noexcept
{
    const vec4 result{vec4{value.x, value.y, value.z, 1.0f} * matrix};
    return {result.x, result.y, result.z};
}

// Affine 행렬 입력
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

// inverse의 사전 조건을 만족하는 affine 행렬의 역전치 선형 변환, 정규화하지 않음
[[nodiscard]] vec3 transform_normal(vec3 value, const mat4& matrix) noexcept;
}
