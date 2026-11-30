#include <limits>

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
    constexpr nori::math::vec2 lhs{6.0f, 2.0f};
    constexpr nori::math::vec2 rhs{3.0f, 4.0f};
    static_assert(lhs * rhs == nori::math::vec2{18.0f, 8.0f});
    static_assert(lhs / rhs == nori::math::vec2{2.0f, 0.5f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec2{18.0f, 8.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec2{2.0f, 0.5f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 25.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 5.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec2{7.5f, 4.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec2{12.0f, 10.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec2{3.0f, 2.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec2{6.0f, 4.0f});
    static_assert(nori::math::clamp(nori::math::vec2{-1.0f, 3.0f}, nori::math::vec2{0.0f, 1.0f}, nori::math::vec2{2.0f, 2.0f}) == nori::math::vec2{0.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec3_component_operations)
{
    constexpr nori::math::vec3 lhs{6.0f, 2.0f, 24.0f};
    constexpr nori::math::vec3 rhs{3.0f, 4.0f, 12.0f};
    static_assert(lhs * rhs == nori::math::vec3{18.0f, 8.0f, 288.0f});
    static_assert(lhs / rhs == nori::math::vec3{2.0f, 0.5f, 2.0f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec3{18.0f, 8.0f, 288.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec3{2.0f, 0.5f, 2.0f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 169.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 13.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec3{7.5f, 4.0f, 30.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec3{12.0f, 10.0f, 48.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec3{3.0f, 2.0f, 12.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec3{6.0f, 4.0f, 24.0f});
    static_assert(nori::math::clamp(nori::math::vec3{-1.0f, 1.0f, 3.0f}, nori::math::vec3{0.0f, 0.0f, 0.0f}, nori::math::vec3{2.0f, 2.0f, 2.0f}) == nori::math::vec3{0.0f, 1.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec4_component_operations)
{
    constexpr nori::math::vec4 lhs{6.0f, 2.0f, 24.0f, 42.0f};
    constexpr nori::math::vec4 rhs{3.0f, 4.0f, 12.0f, 84.0f};
    static_assert(lhs * rhs == nori::math::vec4{18.0f, 8.0f, 288.0f, 3528.0f});
    static_assert(lhs / rhs == nori::math::vec4{2.0f, 0.5f, 2.0f, 0.5f});
    auto value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec4{18.0f, 8.0f, 288.0f, 3528.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec4{2.0f, 0.5f, 2.0f, 0.5f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 7225.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 85.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec4{7.5f, 4.0f, 30.0f, 84.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec4{12.0f, 10.0f, 48.0f, 210.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec4{3.0f, 2.0f, 12.0f, 42.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec4{6.0f, 4.0f, 24.0f, 84.0f});
    static_assert(nori::math::clamp(nori::math::vec4{-1.0f, 1.0f, 3.0f, 2.0f}, nori::math::vec4{0.0f, 0.0f, 0.0f, 0.0f}, nori::math::vec4{2.0f, 2.0f, 2.0f, 2.0f}) == nori::math::vec4{0.0f, 1.0f, 2.0f, 2.0f});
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

TEST(vector_test, extreme_normalization)
{
    using nori::math::vec2;
    using nori::math::vec3;
    using nori::math::vec4;
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        const vec2 normalized2{nori::math::normalize(vec2{magnitude, -magnitude})};
        EXPECT_FLOAT_EQ(normalized2.x, 0.70710678f);
        EXPECT_FLOAT_EQ(normalized2.y, -0.70710678f);
        const vec3 normalized3{nori::math::normalize(vec3{magnitude, -magnitude, magnitude})};
        EXPECT_FLOAT_EQ(normalized3.x, 0.57735027f);
        EXPECT_FLOAT_EQ(normalized3.y, -0.57735027f);
        EXPECT_FLOAT_EQ(normalized3.z, 0.57735027f);
        const vec4 normalized4{nori::math::normalize(vec4{magnitude, magnitude, -magnitude, -magnitude})};
        EXPECT_EQ(normalized4, (vec4{0.5f, 0.5f, -0.5f, -0.5f}));
    }
}

TEST(vector_test, extreme_projection)
{
    using nori::math::vec2;
    using nori::math::vec3;
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        EXPECT_EQ(nori::math::project(vec2{3.0f, 1.0f}, {magnitude, magnitude}), (vec2{2.0f, 2.0f}));
        EXPECT_EQ(nori::math::project(vec3{3.0f, 1.0f, 5.0f}, {magnitude, -magnitude, 0.0f}), (vec3{1.0f, -1.0f, 0.0f}));
    }
    constexpr float largest{std::numeric_limits<float>::max()};
    EXPECT_EQ(nori::math::project(vec2{largest, largest}, {1.0f, 1.0f}), (vec2{largest, largest}));
    EXPECT_EQ(nori::math::project(vec2{1.0e-30f, 1.0e30f}, {1.0f, 0.0f}), (vec2{1.0e-30f, 0.0f}));
}
}
