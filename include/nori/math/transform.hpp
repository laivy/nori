#pragma once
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
}
