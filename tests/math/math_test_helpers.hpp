#pragma once
#include <gtest/gtest.h>

#include <nori/math/matrix.hpp>

namespace nori::math::test
{
inline constexpr float tolerance{0.0001f};

inline void expect_vec2_near(vec2 actual, vec2 expected)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
}

inline void expect_vector_near(vec3 actual, vec3 expected)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

inline void expect_matrix_near(const mat4& actual, const mat4& expected)
{
    const vec4 basis[]{vec4{1.0f, 0.0f, 0.0f, 0.0f}, vec4{0.0f, 1.0f, 0.0f, 0.0f}, vec4{0.0f, 0.0f, 1.0f, 0.0f}, vec4{0.0f, 0.0f, 0.0f, 1.0f}};
    for (const vec4 axis : basis)
    {
        const vec4 lhs{axis * actual};
        const vec4 rhs{axis * expected};
        EXPECT_NEAR(lhs.x, rhs.x, tolerance);
        EXPECT_NEAR(lhs.y, rhs.y, tolerance);
        EXPECT_NEAR(lhs.z, rhs.z, tolerance);
        EXPECT_NEAR(lhs.w, rhs.w, tolerance);
    }
}
} // namespace nori::math::test
