#pragma once
#include <algorithm>
#include <cmath>

namespace nori::math
{
struct vec2
{
    constexpr bool operator==(const vec2&) const noexcept = default;
    constexpr vec2& operator+=(vec2 rhs) noexcept;
    constexpr vec2& operator-=(vec2 rhs) noexcept;
    constexpr vec2& operator*=(float rhs) noexcept;
    constexpr vec2& operator*=(vec2 rhs) noexcept;
    constexpr vec2& operator/=(float rhs) noexcept;
    // 분모의 모든 성분이 0이 아닌 값
    constexpr vec2& operator/=(vec2 rhs) noexcept;

    float x;
    float y;
};

struct vec3
{
    constexpr bool operator==(const vec3&) const noexcept = default;
    constexpr vec3& operator+=(vec3 rhs) noexcept;
    constexpr vec3& operator-=(vec3 rhs) noexcept;
    constexpr vec3& operator*=(float rhs) noexcept;
    constexpr vec3& operator*=(vec3 rhs) noexcept;
    constexpr vec3& operator/=(float rhs) noexcept;
    // 분모의 모든 성분이 0이 아닌 값
    constexpr vec3& operator/=(vec3 rhs) noexcept;

    float x;
    float y;
    float z;
};

struct vec4
{
    constexpr bool operator==(const vec4&) const noexcept = default;
    constexpr vec4& operator+=(vec4 rhs) noexcept;
    constexpr vec4& operator-=(vec4 rhs) noexcept;
    constexpr vec4& operator*=(float rhs) noexcept;
    constexpr vec4& operator*=(vec4 rhs) noexcept;
    constexpr vec4& operator/=(float rhs) noexcept;
    // 분모의 모든 성분이 0이 아닌 값
    constexpr vec4& operator/=(vec4 rhs) noexcept;

    float x;
    float y;
    float z;
    float w;
};

[[nodiscard]] constexpr vec2 operator+(vec2 value) noexcept
{
    return value;
}

[[nodiscard]] constexpr vec3 operator+(vec3 value) noexcept
{
    return value;
}

[[nodiscard]] constexpr vec4 operator+(vec4 value) noexcept
{
    return value;
}

[[nodiscard]] constexpr vec2 operator-(vec2 value) noexcept
{
    return {-value.x, -value.y};
}

[[nodiscard]] constexpr vec3 operator-(vec3 value) noexcept
{
    return {-value.x, -value.y, -value.z};
}

[[nodiscard]] constexpr vec4 operator-(vec4 value) noexcept
{
    return {-value.x, -value.y, -value.z, -value.w};
}

constexpr vec2& vec2::operator+=(vec2 rhs) noexcept
{
    x += rhs.x;
    y += rhs.y;
    return *this;
}

constexpr vec3& vec3::operator+=(vec3 rhs) noexcept
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    return *this;
}

constexpr vec4& vec4::operator+=(vec4 rhs) noexcept
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    w += rhs.w;
    return *this;
}

constexpr vec2& vec2::operator-=(vec2 rhs) noexcept
{
    x -= rhs.x;
    y -= rhs.y;
    return *this;
}

constexpr vec3& vec3::operator-=(vec3 rhs) noexcept
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    return *this;
}

constexpr vec4& vec4::operator-=(vec4 rhs) noexcept
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    w -= rhs.w;
    return *this;
}

constexpr vec2& vec2::operator*=(float rhs) noexcept
{
    x *= rhs;
    y *= rhs;
    return *this;
}

constexpr vec3& vec3::operator*=(float rhs) noexcept
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    return *this;
}

constexpr vec4& vec4::operator*=(float rhs) noexcept
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    w *= rhs;
    return *this;
}

constexpr vec2& vec2::operator*=(vec2 rhs) noexcept
{
    x *= rhs.x;
    y *= rhs.y;
    return *this;
}

constexpr vec3& vec3::operator*=(vec3 rhs) noexcept
{
    x *= rhs.x;
    y *= rhs.y;
    z *= rhs.z;
    return *this;
}

constexpr vec4& vec4::operator*=(vec4 rhs) noexcept
{
    x *= rhs.x;
    y *= rhs.y;
    z *= rhs.z;
    w *= rhs.w;
    return *this;
}

constexpr vec2& vec2::operator/=(float rhs) noexcept
{
    x /= rhs;
    y /= rhs;
    return *this;
}

constexpr vec3& vec3::operator/=(float rhs) noexcept
{
    x /= rhs;
    y /= rhs;
    z /= rhs;
    return *this;
}

constexpr vec4& vec4::operator/=(float rhs) noexcept
{
    x /= rhs;
    y /= rhs;
    z /= rhs;
    w /= rhs;
    return *this;
}

constexpr vec2& vec2::operator/=(vec2 rhs) noexcept
{
    x /= rhs.x;
    y /= rhs.y;
    return *this;
}

constexpr vec3& vec3::operator/=(vec3 rhs) noexcept
{
    x /= rhs.x;
    y /= rhs.y;
    z /= rhs.z;
    return *this;
}

constexpr vec4& vec4::operator/=(vec4 rhs) noexcept
{
    x /= rhs.x;
    y /= rhs.y;
    z /= rhs.z;
    w /= rhs.w;
    return *this;
}

[[nodiscard]] constexpr vec2 operator+(vec2 lhs, vec2 rhs) noexcept
{
    return lhs += rhs;
}

[[nodiscard]] constexpr vec3 operator+(vec3 lhs, vec3 rhs) noexcept
{
    return lhs += rhs;
}

[[nodiscard]] constexpr vec4 operator+(vec4 lhs, vec4 rhs) noexcept
{
    return lhs += rhs;
}

[[nodiscard]] constexpr vec2 operator-(vec2 lhs, vec2 rhs) noexcept
{
    return lhs -= rhs;
}

[[nodiscard]] constexpr vec3 operator-(vec3 lhs, vec3 rhs) noexcept
{
    return lhs -= rhs;
}

[[nodiscard]] constexpr vec4 operator-(vec4 lhs, vec4 rhs) noexcept
{
    return lhs -= rhs;
}

[[nodiscard]] constexpr vec2 operator*(vec2 lhs, float rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec3 operator*(vec3 lhs, float rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec4 operator*(vec4 lhs, float rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec2 operator*(vec2 lhs, vec2 rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec3 operator*(vec3 lhs, vec3 rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec4 operator*(vec4 lhs, vec4 rhs) noexcept
{
    return lhs *= rhs;
}

[[nodiscard]] constexpr vec2 operator*(float lhs, vec2 rhs) noexcept
{
    return rhs *= lhs;
}

[[nodiscard]] constexpr vec3 operator*(float lhs, vec3 rhs) noexcept
{
    return rhs *= lhs;
}

[[nodiscard]] constexpr vec4 operator*(float lhs, vec4 rhs) noexcept
{
    return rhs *= lhs;
}

[[nodiscard]] constexpr vec2 operator/(vec2 lhs, float rhs) noexcept
{
    return lhs /= rhs;
}

[[nodiscard]] constexpr vec3 operator/(vec3 lhs, float rhs) noexcept
{
    return lhs /= rhs;
}

[[nodiscard]] constexpr vec4 operator/(vec4 lhs, float rhs) noexcept
{
    return lhs /= rhs;
}

// 분모의 모든 성분이 0이 아닌 값
[[nodiscard]] constexpr vec2 operator/(vec2 lhs, vec2 rhs) noexcept
{
    return lhs /= rhs;
}

[[nodiscard]] constexpr vec3 operator/(vec3 lhs, vec3 rhs) noexcept
{
    return lhs /= rhs;
}

[[nodiscard]] constexpr vec4 operator/(vec4 lhs, vec4 rhs) noexcept
{
    return lhs /= rhs;
}

[[nodiscard]] constexpr float dot(vec2 lhs, vec2 rhs) noexcept
{
    return lhs.x * rhs.x + lhs.y * rhs.y;
}

[[nodiscard]] constexpr float dot(vec3 lhs, vec3 rhs) noexcept
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

[[nodiscard]] constexpr float dot(vec4 lhs, vec4 rhs) noexcept
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z + lhs.w * rhs.w;
}

[[nodiscard]] constexpr vec3 cross(vec3 lhs, vec3 rhs) noexcept
{
    return {
        lhs.y * rhs.z - lhs.z * rhs.y,
        lhs.z * rhs.x - lhs.x * rhs.z,
        lhs.x * rhs.y - lhs.y * rhs.x,
    };
}

[[nodiscard]] constexpr float length_squared(vec2 value) noexcept
{
    return dot(value, value);
}

[[nodiscard]] constexpr float length_squared(vec3 value) noexcept
{
    return dot(value, value);
}

[[nodiscard]] constexpr float length_squared(vec4 value) noexcept
{
    return dot(value, value);
}

[[nodiscard]] float length(vec2 value) noexcept;
[[nodiscard]] float length(vec3 value) noexcept;
[[nodiscard]] float length(vec4 value) noexcept;

// 유한한 벡터 입력, 영 벡터 정규화 시 영 벡터 반환
[[nodiscard]] vec2 normalize(vec2 value) noexcept;
[[nodiscard]] vec3 normalize(vec3 value) noexcept;
[[nodiscard]] vec4 normalize(vec4 value) noexcept;

[[nodiscard]] constexpr float distance_squared(vec2 lhs, vec2 rhs) noexcept
{
    return length_squared(lhs - rhs);
}

[[nodiscard]] constexpr float distance_squared(vec3 lhs, vec3 rhs) noexcept
{
    return length_squared(lhs - rhs);
}

[[nodiscard]] constexpr float distance_squared(vec4 lhs, vec4 rhs) noexcept
{
    return length_squared(lhs - rhs);
}

[[nodiscard]] float distance(vec2 lhs, vec2 rhs) noexcept;
[[nodiscard]] float distance(vec3 lhs, vec3 rhs) noexcept;
[[nodiscard]] float distance(vec4 lhs, vec4 rhs) noexcept;

// 외삽 허용, t를 제한하지 않음
[[nodiscard]] constexpr vec2 lerp(vec2 from, vec2 to, float t) noexcept
{
    return {std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t)};
}

[[nodiscard]] constexpr vec3 lerp(vec3 from, vec3 to, float t) noexcept
{
    return {std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t), std::lerp(from.z, to.z, t)};
}

[[nodiscard]] constexpr vec4 lerp(vec4 from, vec4 to, float t) noexcept
{
    return {std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t), std::lerp(from.z, to.z, t), std::lerp(from.w, to.w, t)};
}

[[nodiscard]] constexpr vec2 min(vec2 lhs, vec2 rhs) noexcept
{
    return {std::min(lhs.x, rhs.x), std::min(lhs.y, rhs.y)};
}

[[nodiscard]] constexpr vec3 min(vec3 lhs, vec3 rhs) noexcept
{
    return {std::min(lhs.x, rhs.x), std::min(lhs.y, rhs.y), std::min(lhs.z, rhs.z)};
}

[[nodiscard]] constexpr vec4 min(vec4 lhs, vec4 rhs) noexcept
{
    return {std::min(lhs.x, rhs.x), std::min(lhs.y, rhs.y), std::min(lhs.z, rhs.z), std::min(lhs.w, rhs.w)};
}

[[nodiscard]] constexpr vec2 max(vec2 lhs, vec2 rhs) noexcept
{
    return {std::max(lhs.x, rhs.x), std::max(lhs.y, rhs.y)};
}

[[nodiscard]] constexpr vec3 max(vec3 lhs, vec3 rhs) noexcept
{
    return {std::max(lhs.x, rhs.x), std::max(lhs.y, rhs.y), std::max(lhs.z, rhs.z)};
}

[[nodiscard]] constexpr vec4 max(vec4 lhs, vec4 rhs) noexcept
{
    return {std::max(lhs.x, rhs.x), std::max(lhs.y, rhs.y), std::max(lhs.z, rhs.z), std::max(lhs.w, rhs.w)};
}

// 성분별 lower <= upper
[[nodiscard]] constexpr vec2 clamp(vec2 value, vec2 lower, vec2 upper) noexcept
{
    return {std::clamp(value.x, lower.x, upper.x), std::clamp(value.y, lower.y, upper.y)};
}

[[nodiscard]] constexpr vec3 clamp(vec3 value, vec3 lower, vec3 upper) noexcept
{
    return {std::clamp(value.x, lower.x, upper.x), std::clamp(value.y, lower.y, upper.y), std::clamp(value.z, lower.z, upper.z)};
}

[[nodiscard]] constexpr vec4 clamp(vec4 value, vec4 lower, vec4 upper) noexcept
{
    return {std::clamp(value.x, lower.x, upper.x), std::clamp(value.y, lower.y, upper.y), std::clamp(value.z, lower.z, upper.z), std::clamp(value.w, lower.w, upper.w)};
}

[[nodiscard]] constexpr vec2 abs(vec2 value) noexcept
{
    return {std::abs(value.x), std::abs(value.y)};
}

[[nodiscard]] constexpr vec3 abs(vec3 value) noexcept
{
    return {std::abs(value.x), std::abs(value.y), std::abs(value.z)};
}

[[nodiscard]] constexpr vec4 abs(vec4 value) noexcept
{
    return {std::abs(value.x), std::abs(value.y), std::abs(value.z), std::abs(value.w)};
}

// 단위 법선 입력
[[nodiscard]] constexpr vec2 reflect(vec2 incident, vec2 normal) noexcept
{
    return incident - normal * (2.0f * dot(incident, normal));
}

[[nodiscard]] constexpr vec3 reflect(vec3 incident, vec3 normal) noexcept
{
    return incident - normal * (2.0f * dot(incident, normal));
}

// 유한한 벡터 및 영 벡터가 아닌 방향 입력, 중간 연산과 결과는 float 표현 범위
[[nodiscard]] constexpr vec2 project(vec2 value, vec2 direction) noexcept
{
    const float magnitude{std::max(std::abs(direction.x), std::abs(direction.y))};
    const vec2 scaled{direction / magnitude};
    const float factor{dot(value, scaled / length_squared(scaled))};
    return scaled * factor;
}

[[nodiscard]] constexpr vec3 project(vec3 value, vec3 direction) noexcept
{
    const float magnitude{std::max({std::abs(direction.x), std::abs(direction.y), std::abs(direction.z)})};
    const vec3 scaled{direction / magnitude};
    const float factor{dot(value, scaled / length_squared(scaled))};
    return scaled * factor;
}
}
