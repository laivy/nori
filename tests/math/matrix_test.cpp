#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/matrix.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(matrix_test, matrix_composition_matches_row_vector_order)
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

TEST(matrix_test, determinant_reports_matrix_volume_scale)
{
    constexpr nori::math::mat4 general{
        0.0f, 2.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 3.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        2.0f, 0.0f, 0.0f, 1.0f
    };
    static_assert(nori::math::determinant(nori::math::mat4::identity) == 1.0f);
    static_assert(nori::math::determinant(nori::math::mat4{}) == 0.0f);
    static_assert(nori::math::determinant(general) == 7.0f);
    const nori::math::mat4 scaled{nori::math::scale_matrix({1.0e15f, 1.0e-15f, 2.0f})};
    EXPECT_FLOAT_EQ(nori::math::determinant(scaled), 2.0f);
}

TEST(matrix_test, multiplying_by_the_inverse_returns_identity)
{
    constexpr nori::math::mat4 general{
        0.0f, 2.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 3.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        2.0f, 0.0f, 0.0f, 1.0f
    };
    const nori::math::mat4 inverted{nori::math::inverse(general)};
    nori::math::test::expect_matrix_near(general * inverted, nori::math::mat4::identity);
    nori::math::test::expect_matrix_near(inverted * general, nori::math::mat4::identity);
    const nori::math::mat4 projection{nori::math::perspective_fov(1.0f, 1.5f, 0.1f, 100.0f)};
    nori::math::test::expect_matrix_near(projection * nori::math::inverse(projection), nori::math::mat4::identity);
    const nori::math::mat4 scaled{nori::math::scale_matrix({1.0e15f, 1.0e-15f, 2.0f})};
    nori::math::test::expect_matrix_near(scaled * nori::math::inverse(scaled), nori::math::mat4::identity);
}

TEST(matrix_test, affine_point_transform_applies_translation)
{
    constexpr nori::math::mat4 matrix{nori::math::scale_matrix({2.0f, 3.0f, 4.0f}) * nori::math::translation_matrix({10.0f, 20.0f, 30.0f})};
    constexpr nori::math::vec3 point{1.0f, 2.0f, 3.0f};
    static_assert(nori::math::transform_point(point, matrix) == nori::math::vec3{12.0f, 26.0f, 42.0f});
}

TEST(matrix_test, affine_vector_transform_ignores_translation)
{
    constexpr nori::math::mat4 matrix{nori::math::scale_matrix({2.0f, 3.0f, 4.0f}) * nori::math::translation_matrix({10.0f, 20.0f, 30.0f})};
    constexpr nori::math::vec3 point{1.0f, 2.0f, 3.0f};
    static_assert(nori::math::transform_vector(point, matrix) == nori::math::vec3{2.0f, 6.0f, 12.0f});
}

TEST(matrix_test, affine_normal_transform_uses_the_inverse_transpose)
{
    constexpr nori::math::mat4 matrix{nori::math::scale_matrix({2.0f, 3.0f, 4.0f}) * nori::math::translation_matrix({10.0f, 20.0f, 30.0f})};
    const nori::math::vec3 tangent{nori::math::transform_vector({1.0f, 1.0f, 0.0f}, matrix)};
    const nori::math::vec3 normal{nori::math::transform_normal({1.0f, -1.0f, 0.0f}, matrix)};
    nori::math::test::expect_vector_near(normal, {0.5f, -1.0f / 3.0f, 0.0f});
    EXPECT_NEAR(nori::math::dot(tangent, normal), 0.0f, nori::math::test::tolerance);
    const nori::math::mat4 shear{1.0f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 3.0f, 4.0f, 5.0f, 1.0f};
    nori::math::test::expect_vector_near(nori::math::transform_normal({0.0f, 1.0f, 0.0f}, shear), {-2.0f, 1.0f, 0.0f});
}

TEST(matrix_test, look_at_and_look_to_agree_in_view_space)
{
    constexpr nori::math::vec3 eye{2.0f, 3.0f, 4.0f};
    constexpr nori::math::vec3 direction{2.0f, 0.0f, 0.0f};
    constexpr nori::math::vec3 up{0.0f, 3.0f, 0.0f};
    const nori::math::mat4 view{nori::math::look_to(eye, direction, up)};
    EXPECT_EQ(view, nori::math::look_at(eye, eye + direction, up));
    nori::math::test::expect_vector_near(nori::math::transform_point(eye, view), {});
    nori::math::test::expect_vector_near(nori::math::transform_point(eye + direction, view), {0.0f, 0.0f, 2.0f});
    nori::math::test::expect_vector_near(nori::math::transform_vector(up, view), {0.0f, 3.0f, 0.0f});
    nori::math::test::expect_vector_near(nori::math::transform_vector({0.0f, 0.0f, -1.0f}, view), {1.0f, 0.0f, 0.0f});
}

TEST(matrix_test, look_to_handles_extreme_and_nearly_parallel_directions)
{
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        const nori::math::mat4 view{nori::math::look_to({}, {0.0f, 0.0f, magnitude}, {0.0f, magnitude, 0.0f})};
        nori::math::test::expect_matrix_near(view, nori::math::mat4::identity);
    }
    const nori::math::mat4 nearly_parallel{nori::math::look_to({}, {0.0f, 0.0f, 1.0f}, {0.0f, std::numeric_limits<float>::denorm_min(), 1.0f})};
    nori::math::test::expect_matrix_near(nearly_parallel, nori::math::mat4::identity);
}

TEST(matrix_test, orthographic_projection_maps_the_view_box_to_clip_space)
{
    for (const bool reversed : {false, true})
    {
        const float near_z{reversed ? 10.0f : -2.0f};
        const float far_z{reversed ? -2.0f : 10.0f};
        const nori::math::mat4 symmetric{nori::math::orthographic(4.0f, 2.0f, near_z, far_z)};
        nori::math::test::expect_vector_near(nori::math::project({-2.0f, -1.0f, near_z}, symmetric), {-1.0f, -1.0f, 0.0f});
        nori::math::test::expect_vector_near(nori::math::project({2.0f, 1.0f, far_z}, symmetric), {1.0f, 1.0f, 1.0f});
        const nori::math::mat4 asymmetric{nori::math::orthographic_off_center(-1.0f, 3.0f, -2.0f, 1.0f, near_z, far_z)};
        nori::math::test::expect_vector_near(nori::math::project({-1.0f, -2.0f, near_z}, asymmetric), {-1.0f, -1.0f, 0.0f});
        nori::math::test::expect_vector_near(nori::math::project({3.0f, 1.0f, far_z}, asymmetric), {1.0f, 1.0f, 1.0f});
    }
}

TEST(matrix_test, perspective_projection_maps_the_frustum_to_clip_space)
{
    const float fov{std::numbers::pi_v<float> * 0.5f};
    for (const bool reversed : {false, true})
    {
        const float near_z{reversed ? 10.0f : 1.0f};
        const float far_z{reversed ? 1.0f : 10.0f};
        const nori::math::mat4 fov_projection{nori::math::perspective_fov(fov, 2.0f, near_z, far_z)};
        const nori::math::mat4 sized{nori::math::perspective(4.0f * near_z, 2.0f * near_z, near_z, far_z)};
        for (const nori::math::mat4& matrix : {fov_projection, sized})
        {
            nori::math::test::expect_vector_near(nori::math::project({-2.0f * near_z, -near_z, near_z}, matrix), {-1.0f, -1.0f, 0.0f});
            nori::math::test::expect_vector_near(nori::math::project({2.0f * far_z, far_z, far_z}, matrix), {1.0f, 1.0f, 1.0f});
        }
        const nori::math::mat4 asymmetric{nori::math::perspective_off_center(-near_z, 3.0f * near_z, -2.0f * near_z, near_z, near_z, far_z)};
        nori::math::test::expect_vector_near(nori::math::project({-near_z, -2.0f * near_z, near_z}, asymmetric), {-1.0f, -1.0f, 0.0f});
        nori::math::test::expect_vector_near(nori::math::project({3.0f * far_z, far_z, far_z}, asymmetric), {1.0f, 1.0f, 1.0f});
    }
}

TEST(matrix_test, composes_affine_transforms_in_row_vector_order)
{
    constexpr nori::math::mat3x2 scale{nori::math::scale_matrix_2d({2, -3}, {1, 2})};
    constexpr nori::math::mat3x2 translation{nori::math::translation_matrix_2d({5, 4})};
    constexpr nori::math::mat3x2 matrix{scale * translation};
    static_assert(matrix * nori::math::mat3x2::identity == matrix);
    static_assert(nori::math::determinant(matrix) == -6.0f);
    static_assert(nori::math::transform_point({1, 2}, scale) == nori::math::vec2{1, 2});
    static_assert(nori::math::transform_point({3, 4}, matrix) == nori::math::vec2{10, 0});
    static_assert(nori::math::transform_vector({3, 4}, matrix) == nori::math::vec2{6, -12});
}

TEST(matrix_test, rotates_about_a_pivot_and_inverts_combined_affine_transforms)
{
    const nori::math::mat3x2 rotation{nori::math::rotation_matrix_2d(std::numbers::pi_v<float> / 2, {3, 4})};
    nori::math::test::expect_vec2_near(nori::math::transform_point({3, 4}, rotation), {3, 4});
    nori::math::test::expect_vec2_near(nori::math::transform_point({5, 4}, rotation), {3, 6});

    const nori::math::mat3x2 matrix{rotation * nori::math::mat3x2{2, 1, -1, 3, 10, 20}};
    const nori::math::vec2 point{nori::math::transform_point({1, -2}, matrix)};
    nori::math::test::expect_vec2_near(nori::math::transform_point(point, nori::math::inverse(matrix)), {1, -2});
}
} // namespace
