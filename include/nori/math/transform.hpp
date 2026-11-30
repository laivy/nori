#pragma once
#include <optional>

#include <nori/math/matrix.hpp>
#include <nori/math/quaternion.hpp>
#include <nori/math/vector.hpp>

namespace nori::math
{
struct transform
{
    vec3 position;
    quat rotation;
    vec3 scale;

    static const transform identity;
};

inline constexpr transform transform::identity{
    .position = {0.0f, 0.0f, 0.0f},
    .rotation = quat::identity,
    .scale = {1.0f, 1.0f, 1.0f}
};

// 단위 쿼터니언 입력, 비균일 스케일과 상대 회전으로 발생하는 전단 변환의 표현 불가
[[nodiscard]] transform compose_transform(const transform& parent, const transform& relative);
// 부모 스케일의 모든 성분이 0이 아닌 값
[[nodiscard]] transform relative_to(const transform& world, const transform& parent);
// 단위 쿼터니언인 회전 성분
[[nodiscard]] mat4 to_mat4(const transform& pose);

// 단위 쿼터니언과 [0, 1] 범위의 t 입력
[[nodiscard]] transform lerp(const transform& from, const transform& to, float t) noexcept;

// 단위 쿼터니언 입력
[[nodiscard]] vec3 transform_point(vec3 value, const transform& pose) noexcept;
[[nodiscard]] vec3 transform_direction(vec3 value, const transform& pose) noexcept;

// 유한한 affine TRS만 지원, 영 스케일, float 범위를 벗어나는 스케일 및 전단 거절
// 음의 determinant는 X축에 부호 배정
// 정규화한 회전 기저의 내적 절댓값 및 재구성한 회전 기저와의 성분별 절대 오차 1e-5 이하
[[nodiscard]] std::optional<transform> to_transform(const mat4& value) noexcept;
}
