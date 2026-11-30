#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
TEST(vector_test, vec2)
{
    constexpr nori::math::vec2 lhs{3.0f, 4.0f};
    constexpr nori::math::vec2 rhs{1.0f, 2.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec2{-3.0f, -4.0f});
    static_assert(lhs + rhs == nori::math::vec2{4.0f, 6.0f});
    static_assert(lhs - rhs == nori::math::vec2{2.0f, 2.0f});
    static_assert(lhs * 2.0f == nori::math::vec2{6.0f, 8.0f});
    static_assert(2.0f * lhs == nori::math::vec2{6.0f, 8.0f});
    static_assert(lhs / 2.0f == nori::math::vec2{1.5f, 2.0f});
    static_assert(nori::math::dot(lhs, rhs) == 11.0f);
    static_assert(nori::math::length_squared(lhs) == 25.0f);

    EXPECT_FLOAT_EQ(nori::math::length(lhs), 5.0f);
    constexpr nori::math::vec2 expected{0.6f, 0.8f};
    EXPECT_EQ(nori::math::normalize(lhs), expected);
}

TEST(vector_test, vec3)
{
    constexpr nori::math::vec3 lhs{1.0f, 2.0f, 3.0f};
    constexpr nori::math::vec3 rhs{4.0f, 5.0f, 6.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec3{-1.0f, -2.0f, -3.0f});
    static_assert(lhs + rhs == nori::math::vec3{5.0f, 7.0f, 9.0f});
    static_assert(rhs - lhs == nori::math::vec3{3.0f, 3.0f, 3.0f});
    static_assert(lhs * 2.0f == nori::math::vec3{2.0f, 4.0f, 6.0f});
    static_assert(lhs / 2.0f == nori::math::vec3{0.5f, 1.0f, 1.5f});
    static_assert(nori::math::dot(lhs, rhs) == 32.0f);
    static_assert(nori::math::cross(lhs, rhs) == nori::math::vec3{-3.0f, 6.0f, -3.0f});
    constexpr nori::math::vec3 length_value{2.0f, 3.0f, 6.0f};
    static_assert(nori::math::length_squared(length_value) == 49.0f);

    EXPECT_FLOAT_EQ(nori::math::length(length_value), 7.0f);
    constexpr nori::math::vec3 expected{0.0f, 0.6f, 0.8f};
    EXPECT_EQ((nori::math::normalize(nori::math::vec3{0.0f, 3.0f, 4.0f})), expected);
}

TEST(vector_test, vec4)
{
    constexpr nori::math::vec4 lhs{1.0f, 2.0f, 3.0f, 4.0f};
    constexpr nori::math::vec4 rhs{4.0f, 3.0f, 2.0f, 1.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec4{-1.0f, -2.0f, -3.0f, -4.0f});
    static_assert(lhs + rhs == nori::math::vec4{5.0f, 5.0f, 5.0f, 5.0f});
    static_assert(lhs - rhs == nori::math::vec4{-3.0f, -1.0f, 1.0f, 3.0f});
    static_assert(lhs * 2.0f == nori::math::vec4{2.0f, 4.0f, 6.0f, 8.0f});
    static_assert(lhs / 2.0f == nori::math::vec4{0.5f, 1.0f, 1.5f, 2.0f});
    static_assert(nori::math::dot(lhs, rhs) == 20.0f);
    constexpr nori::math::vec4 length_value{1.0f, 2.0f, 2.0f, 0.0f};
    static_assert(nori::math::length_squared(length_value) == 9.0f);

    EXPECT_FLOAT_EQ(nori::math::length(length_value), 3.0f);
    constexpr nori::math::vec4 expected{0.0f, 0.0f, 0.0f, 1.0f};
    EXPECT_EQ((nori::math::normalize(nori::math::vec4{0.0f, 0.0f, 0.0f, 2.0f})), expected);
}

TEST(vector_test, zero_normalization)
{
    EXPECT_EQ(nori::math::normalize(nori::math::vec2{}), nori::math::vec2{});
    EXPECT_EQ(nori::math::normalize(nori::math::vec3{}), nori::math::vec3{});
    EXPECT_EQ(nori::math::normalize(nori::math::vec4{}), nori::math::vec4{});
}

TEST(vector_test, vec2_component_operations)
{
    constexpr nori::math::vec2 lhs{1.0f, 2.0f};
    constexpr nori::math::vec2 rhs{2.0f, 2.0f};
    static_assert(lhs * rhs == nori::math::vec2{2.0f, 4.0f});
    static_assert(lhs / rhs == nori::math::vec2{0.5f, 1.0f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (lhs * rhs));
    value /= rhs;
    EXPECT_EQ(value, lhs);
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 8.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), nori::math::length(rhs));
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec2{2.0f, 3.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec2{5.0f, 6.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec2{1.0f, 2.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec2{2.0f, 2.0f});
    static_assert(nori::math::clamp(lhs, nori::math::vec2{0.0f, 0.0f}, nori::math::vec2{2.0f, 2.0f}) == nori::math::vec2{1.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec3_component_operations)
{
    constexpr nori::math::vec3 lhs{1.0f, 2.0f, 3.0f};
    constexpr nori::math::vec3 rhs{2.0f, 2.0f, 2.0f};
    static_assert(lhs * rhs == nori::math::vec3{2.0f, 4.0f, 6.0f});
    static_assert(lhs / rhs == nori::math::vec3{0.5f, 1.0f, 1.5f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (lhs * rhs));
    value /= rhs;
    EXPECT_EQ(value, lhs);
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 12.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), nori::math::length(rhs));
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec3{2.0f, 3.0f, 4.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec3{5.0f, 6.0f, 7.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec3{1.0f, 2.0f, 2.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec3{2.0f, 2.0f, 3.0f});
    static_assert(nori::math::clamp(lhs, nori::math::vec3{0.0f, 0.0f, 0.0f}, nori::math::vec3{2.0f, 2.0f, 2.0f}) == nori::math::vec3{1.0f, 2.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec4_component_operations)
{
    constexpr nori::math::vec4 lhs{1.0f, 2.0f, 3.0f, 4.0f};
    constexpr nori::math::vec4 rhs{2.0f, 2.0f, 2.0f, 2.0f};
    static_assert(lhs * rhs == nori::math::vec4{2.0f, 4.0f, 6.0f, 8.0f});
    static_assert(lhs / rhs == nori::math::vec4{0.5f, 1.0f, 1.5f, 2.0f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (lhs * rhs));
    value /= rhs;
    EXPECT_EQ(value, lhs);
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 16.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), nori::math::length(rhs));
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec4{2.0f, 3.0f, 4.0f, 5.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec4{5.0f, 6.0f, 7.0f, 8.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec4{1.0f, 2.0f, 2.0f, 2.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec4{2.0f, 2.0f, 3.0f, 4.0f});
    static_assert(nori::math::clamp(lhs, nori::math::vec4{0.0f, 0.0f, 0.0f, 0.0f}, nori::math::vec4{2.0f, 2.0f, 2.0f, 2.0f}) == nori::math::vec4{1.0f, 2.0f, 2.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, reflection_and_projection)
{
    using nori::math::vec2;
    using nori::math::vec3;
    static_assert(nori::math::reflect(vec2{1.0f, -2.0f}, {0.0f, 1.0f}) == vec2{1.0f, 2.0f});
    static_assert(nori::math::project(vec2{1.0f, 2.0f}, {0.0f, 3.0f}) == vec2{0.0f, 2.0f});
    static_assert(nori::math::reflect(vec3{1.0f, -2.0f, 3.0f}, {0.0f, 1.0f, 0.0f}) == vec3{1.0f, 2.0f, 3.0f});
    static_assert(nori::math::project(vec3{1.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 2.0f}) == vec3{0.0f, 0.0f, 3.0f});
}
}
