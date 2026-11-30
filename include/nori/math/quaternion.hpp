#pragma once
#include <nori/math/matrix.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
struct quat
{
    constexpr quat() noexcept;
    constexpr quat(float x, float y, float z, float w) noexcept;
    // 단위 벡터인 회전축 입력
    quat(vec3 axis, float radians) noexcept;
    // 라디안 단위의 고정축 X → Y → Z 회전
    explicit quat(vec3 euler_angles) noexcept;
    // 단위 방향 벡터 입력, 반대 방향인 경우 임의의 수직축 사용
    quat(vec3 from, vec3 to) noexcept;

    constexpr bool operator==(const quat&) const noexcept = default;

    float x;
    float y;
    float z;
    float w;

    static const quat identity;
};

constexpr quat::quat() noexcept
    : quat{0.0f, 0.0f, 0.0f, 1.0f}
{
}

constexpr quat::quat(float x, float y, float z, float w) noexcept
    : x{x}, y{y}, z{z}, w{w}
{
}

inline constexpr quat quat::identity{};

[[nodiscard]] constexpr float dot(quat lhs, quat rhs) noexcept
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z + lhs.w * rhs.w;
}

[[nodiscard]] constexpr float length_squared(quat value) noexcept
{
    return dot(value, value);
}

[[nodiscard]] float length(quat value) noexcept;
// 영 쿼터니언이 아닌 값 입력
[[nodiscard]] quat normalize(quat value) noexcept;

[[nodiscard]] constexpr quat conjugate(quat value) noexcept
{
    return {-value.x, -value.y, -value.z, value.w};
}

// 영 쿼터니언이 아닌 값 입력
[[nodiscard]] quat inverse(quat value) noexcept;

[[nodiscard]] constexpr quat operator-(quat value) noexcept
{
    return {-value.x, -value.y, -value.z, -value.w};
}

// 해밀턴 곱, 회전 합성 시 우측 회전 우선 적용
[[nodiscard]] constexpr quat operator*(quat lhs, quat rhs) noexcept
{
    const vec3 a{lhs.x, lhs.y, lhs.z};
    const vec3 b{rhs.x, rhs.y, rhs.z};
    const vec3 v{a * rhs.w + b * lhs.w + cross(a, b)};
    return {v.x, v.y, v.z, lhs.w * rhs.w - dot(a, b)};
}

// 단위 쿼터니언 입력
[[nodiscard]] vec3 rotate(quat rotation, vec3 value) noexcept;

// 단위 쿼터니언과 [0, 1] 범위의 t 입력, 최단 경로 보간
[[nodiscard]] quat nlerp(quat from, quat to, float t) noexcept;
[[nodiscard]] quat slerp(quat from, quat to, float t) noexcept;

// 단위 쿼터니언 입력, 허수부가 0인 경우 +X축 반환
[[nodiscard]] vec3 axis(quat value) noexcept;
// 단위 쿼터니언 입력, [0, 2π] 범위의 라디안 각도 반환
[[nodiscard]] float angle(quat value) noexcept;

// 단위 쿼터니언 입력
[[nodiscard]] mat4 to_mat4(quat value) noexcept;
// 행 벡터 규약의 순수 회전 행렬 입력
[[nodiscard]] quat to_quat(const mat4& value) noexcept;
// 단위 쿼터니언 입력, 라디안 단위의 고정축 X → Y → Z 회전, 짐벌 락에서 Z축 각도 0으로 고정
[[nodiscard]] vec3 to_euler(quat value) noexcept;
}
