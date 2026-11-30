#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/matrix.hpp>

#include "math_test_helpers.hpp"

namespace
{
using nori::math::mat4;
using nori::math::vec3;

using nori::math::test::tolerance;
using nori::math::test::expect_vector_near;
using nori::math::test::expect_matrix_near;

TEST(matrix_test, row_major)
{
    constexpr nori::math::mat4 translation{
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
        10.0f,
        20.0f,
        30.0f,
        1.0f,
    };
    constexpr nori::math::mat4 scale{
        2.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        3.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        4.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        1.0f,
    };
    constexpr nori::math::vec4 point{1.0f, 2.0f, 3.0f, 1.0f};

    static_assert(point * nori::math::mat4::identity == point);
    static_assert(point * translation == nori::math::vec4{11.0f, 22.0f, 33.0f, 1.0f});
    static_assert(point * translation * scale == nori::math::vec4{22.0f, 66.0f, 132.0f, 1.0f});
    static_assert(translation * nori::math::mat4::identity == translation);
    static_assert(point * (translation * scale) == point * translation * scale);
    static_assert(nori::math::transpose(nori::math::transpose(translation)) == translation);
}

TEST(matrix_test, determinant_and_inverse)
{
    constexpr mat4 general{
        0.0f, 2.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 3.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        2.0f, 0.0f, 0.0f, 1.0f
    };
    static_assert(nori::math::determinant(mat4::identity) == 1.0f);
    static_assert(nori::math::determinant(mat4{}) == 0.0f);
    static_assert(nori::math::determinant(general) == 7.0f);
    const auto inverted{nori::math::inverse(general)};
    expect_matrix_near(general * inverted, mat4::identity);
    expect_matrix_near(inverted * general, mat4::identity);
    const auto projection{nori::math::perspective_fov(1.0f, 1.5f, 0.1f, 100.0f)};
    expect_matrix_near(projection * nori::math::inverse(projection), mat4::identity);
    const mat4 scaled{nori::math::scale_matrix({1.0e15f, 1.0e-15f, 2.0f})};
    EXPECT_FLOAT_EQ(nori::math::determinant(scaled), 2.0f);
    expect_matrix_near(scaled * nori::math::inverse(scaled), mat4::identity);
}

TEST(matrix_test, affine_transform)
{
    constexpr mat4 matrix{nori::math::scale_matrix({2.0f, 3.0f, 4.0f}) * nori::math::translation_matrix({10.0f, 20.0f, 30.0f})};
    constexpr vec3 point{1.0f, 2.0f, 3.0f};
    static_assert(nori::math::transform_point(point, matrix) == vec3{12.0f, 26.0f, 42.0f});
    static_assert(nori::math::transform_direction(point, matrix) == vec3{2.0f, 6.0f, 12.0f});
    const vec3 tangent{nori::math::transform_direction({1.0f, 1.0f, 0.0f}, matrix)};
    const vec3 normal{nori::math::transform_normal({1.0f, -1.0f, 0.0f}, matrix)};
    expect_vector_near(normal, {0.5f, -1.0f / 3.0f, 0.0f});
    EXPECT_NEAR(nori::math::dot(tangent, normal), 0.0f, tolerance);
    const mat4 shear{1.0f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 3.0f, 4.0f, 5.0f, 1.0f};
    expect_vector_near(nori::math::transform_normal({0.0f, 1.0f, 0.0f}, shear), {-2.0f, 1.0f, 0.0f});
}

TEST(matrix_test, view)
{
    constexpr vec3 eye{2.0f, 3.0f, 4.0f};
    constexpr vec3 direction{2.0f, 0.0f, 0.0f};
    constexpr vec3 up{0.0f, 3.0f, 0.0f};
    const mat4 view{nori::math::look_to(eye, direction, up)};
    EXPECT_EQ(view, nori::math::look_at(eye, eye + direction, up));
    expect_vector_near(nori::math::transform_point(eye, view), {});
    expect_vector_near(nori::math::transform_point(eye + direction, view), {0.0f, 0.0f, 2.0f});
    expect_vector_near(nori::math::transform_direction(up, view), {0.0f, 3.0f, 0.0f});
    expect_vector_near(nori::math::transform_direction({0.0f, 0.0f, -1.0f}, view), {1.0f, 0.0f, 0.0f});
}

TEST(matrix_test, view_extreme_directions)
{
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        const mat4 view{nori::math::look_to({}, {0.0f, 0.0f, magnitude}, {0.0f, magnitude, 0.0f})};
        expect_matrix_near(view, mat4::identity);
    }
    const mat4 nearly_parallel{nori::math::look_to({}, {0.0f, 0.0f, 1.0f}, {0.0f, std::numeric_limits<float>::denorm_min(), 1.0f})};
    expect_matrix_near(nearly_parallel, mat4::identity);
}

TEST(matrix_test, perspective_projection)
{
    const float fov{std::numbers::pi_v<float> * 0.5f};
    for (const bool reversed : {false, true})
    {
        const float near_z{reversed ? 10.0f : 1.0f};
        const float far_z{reversed ? 1.0f : 10.0f};
        const mat4 fov_projection{nori::math::perspective_fov(fov, 2.0f, near_z, far_z)};
        const mat4 sized{nori::math::perspective(4.0f * near_z, 2.0f * near_z, near_z, far_z)};
        for (const mat4& matrix : {fov_projection, sized})
        {
            expect_vector_near(nori::math::project_point({-2.0f * near_z, -near_z, near_z}, matrix), {-1.0f, -1.0f, 0.0f});
            expect_vector_near(nori::math::project_point({2.0f * far_z, far_z, far_z}, matrix), {1.0f, 1.0f, 1.0f});
        }
        const mat4 asymmetric{nori::math::perspective_off_center(-near_z, 3.0f * near_z, -2.0f * near_z, near_z, near_z, far_z)};
        expect_vector_near(nori::math::project_point({-near_z, -2.0f * near_z, near_z}, asymmetric), {-1.0f, -1.0f, 0.0f});
        expect_vector_near(nori::math::project_point({3.0f * far_z, far_z, far_z}, asymmetric), {1.0f, 1.0f, 1.0f});
    }
}

TEST(matrix_test, orthographic_projection)
{
    for (const bool reversed : {false, true})
    {
        const float near_z{reversed ? 10.0f : -2.0f};
        const float far_z{reversed ? -2.0f : 10.0f};
        const mat4 symmetric{nori::math::orthographic(4.0f, 2.0f, near_z, far_z)};
        expect_vector_near(nori::math::project_point({-2.0f, -1.0f, near_z}, symmetric), {-1.0f, -1.0f, 0.0f});
        expect_vector_near(nori::math::project_point({2.0f, 1.0f, far_z}, symmetric), {1.0f, 1.0f, 1.0f});
        const mat4 asymmetric{nori::math::orthographic_off_center(-1.0f, 3.0f, -2.0f, 1.0f, near_z, far_z)};
        expect_vector_near(nori::math::project_point({-1.0f, -2.0f, near_z}, asymmetric), {-1.0f, -1.0f, 0.0f});
        expect_vector_near(nori::math::project_point({3.0f, 1.0f, far_z}, asymmetric), {1.0f, 1.0f, 1.0f});
    }
}
}
