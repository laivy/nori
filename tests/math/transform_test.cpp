#include <cmath>
#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/transform.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(transform_test, identity_transform_matches_identity_matrix)
{
    const nori::math::mat4 matrix{nori::math::to_mat4(nori::math::transform::identity)};
    const nori::math::transform composed{nori::math::compose_transform(nori::math::transform::identity, nori::math::transform::identity)};
    EXPECT_EQ(matrix, nori::math::mat4::identity);
    EXPECT_FLOAT_EQ(composed.position.x, 0.0f);
    EXPECT_FLOAT_EQ(composed.rotation.w, 1.0f);
    EXPECT_FLOAT_EQ(composed.scale.x, 1.0f);
}

TEST(transform_test, point_and_direction_transforms_match_matrix)
{
    const nori::math::transform pose{{2.0f, 3.0f, 4.0f}, nori::math::quat{nori::math::vec3{0.2f, 0.4f, -0.6f}}, {2.0f, -3.0f, 4.0f}};
    const nori::math::mat4 matrix{nori::math::to_mat4(pose)};
    nori::math::test::expect_matrix_near(matrix, nori::math::scale_matrix(pose.scale) * nori::math::to_mat4(pose.rotation) * nori::math::translation_matrix(pose.position));
    constexpr nori::math::vec3 value{1.0f, -2.0f, 3.0f};
    nori::math::test::expect_vector_near(nori::math::transform_point(value, pose), nori::math::transform_point(value, matrix));
    nori::math::test::expect_vector_near(nori::math::transform_direction(value, pose), nori::math::transform_direction(value, matrix));
}

TEST(transform_test, relative_to_recovers_the_child_transform_after_composition)
{
    const nori::math::transform parent{{2.0f, 3.0f, 4.0f}, nori::math::quat{{0.0f, 0.0f, 1.0f}, 0.5f}, {2.0f, 2.0f, 2.0f}};
    const nori::math::transform child{{1.0f, -2.0f, 3.0f}, nori::math::quat{{1.0f, 0.0f, 0.0f}, 0.75f}, {3.0f, 4.0f, 5.0f}};
    const nori::math::transform world{nori::math::compose_transform(parent, child)};
    const nori::math::transform relative{nori::math::relative_to(world, parent)};
    nori::math::test::expect_matrix_near(nori::math::to_mat4(relative), nori::math::to_mat4(child));
}

TEST(transform_test, lerp_interpolates_translation_and_scale_linearly)
{
    const nori::math::transform from{nori::math::transform::identity};
    const nori::math::transform to{{2.0f, 4.0f, 6.0f}, nori::math::quat::identity, {3.0f, 5.0f, 7.0f}};
    const nori::math::transform halfway{nori::math::lerp(from, to, 0.5f)};
    nori::math::test::expect_vector_near(halfway.position, {1.0f, 2.0f, 3.0f});
    nori::math::test::expect_vector_near(halfway.scale, {2.0f, 3.0f, 4.0f});
}

TEST(transform_test, lerp_uses_the_shortest_rotation_path)
{
    const float half_pi{std::numbers::pi_v<float> * 0.5f};
    const nori::math::transform from{nori::math::transform::identity};
    const nori::math::transform to{{}, -nori::math::quat{{0.0f, 0.0f, 1.0f}, half_pi}, {1.0f, 1.0f, 1.0f}};
    const nori::math::transform halfway{nori::math::lerp(from, to, 0.5f)};
    const nori::math::quat expected{{0.0f, 0.0f, 1.0f}, std::numbers::pi_v<float> * 0.25f};
    EXPECT_NEAR(std::abs(nori::math::dot(halfway.rotation, expected)), 1.0f, nori::math::test::tolerance);
}

TEST(transform_test, lerp_preserves_endpoints)
{
    const float half_pi{std::numbers::pi_v<float> * 0.5f};
    const nori::math::transform from{nori::math::transform::identity};
    const nori::math::transform to{{2.0f, 4.0f, 6.0f}, -nori::math::quat{{0.0f, 0.0f, 1.0f}, half_pi}, {3.0f, 5.0f, 7.0f}};
    nori::math::test::expect_matrix_near(nori::math::to_mat4(nori::math::lerp(from, to, 0.0f)), nori::math::to_mat4(from));
    nori::math::test::expect_matrix_near(nori::math::to_mat4(nori::math::lerp(from, to, 1.0f)), nori::math::to_mat4(to));
}

TEST(transform_test, decompose_and_recompose_preserve_matrix)
{
    const std::optional<nori::math::transform> identity{nori::math::to_transform(nori::math::mat4::identity)};
    ASSERT_TRUE(identity);
    nori::math::test::expect_matrix_near(nori::math::to_mat4(*identity), nori::math::mat4::identity);
    for (const float x : {-2.0f, 2.0f})
    {
        for (const float y : {-3.0f, 3.0f})
        {
            for (const float z : {-4.0f, 4.0f})
            {
                const nori::math::transform original{{2.0f, 3.0f, 4.0f}, nori::math::quat{nori::math::vec3{0.4f, -0.7f, 1.2f}}, {x, y, z}};
                const nori::math::mat4 matrix{nori::math::to_mat4(original)};
                const std::optional<nori::math::transform> decomposed{nori::math::to_transform(matrix)};
                ASSERT_TRUE(decomposed);
                nori::math::test::expect_matrix_near(nori::math::to_mat4(*decomposed), matrix);
                EXPECT_EQ(decomposed->scale.x < 0.0f, x * y * z < 0.0f);
                EXPECT_GT(decomposed->scale.y, 0.0f);
                EXPECT_GT(decomposed->scale.z, 0.0f);
                EXPECT_NEAR(nori::math::length(decomposed->rotation), 1.0f, nori::math::test::tolerance);
            }
        }
    }
    const std::optional<nori::math::transform> scaled{nori::math::to_transform(nori::math::scale_matrix({1.0e-20f, 1.0e20f, 3.0f}))};
    ASSERT_TRUE(scaled);
    EXPECT_FLOAT_EQ(scaled->scale.x, 1.0e-20f);
    EXPECT_FLOAT_EQ(scaled->scale.y, 1.0e20f);
    EXPECT_FLOAT_EQ(scaled->scale.z, 3.0f);
}

TEST(transform_test, decomposition_rejects_non_trs)
{
    EXPECT_FALSE(nori::math::to_transform(nori::math::scale_matrix({0.0f, 1.0f, 1.0f})));
    nori::math::mat4 shear{nori::math::mat4::identity};
    shear.m12 = 0.25f;
    EXPECT_FALSE(nori::math::to_transform(shear));
    EXPECT_FALSE(nori::math::to_transform(nori::math::perspective_fov(1.0f, 1.0f, 0.1f, 10.0f)));
    nori::math::mat4 nonfinite{nori::math::mat4::identity};
    nonfinite.m22 = std::numeric_limits<float>::infinity();
    EXPECT_FALSE(nori::math::to_transform(nonfinite));
    nonfinite = nori::math::mat4::identity;
    nonfinite.m41 = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(nori::math::to_transform(nonfinite));
    nori::math::mat4 unrepresentable{nori::math::mat4::identity};
    unrepresentable.m11 = std::numeric_limits<float>::max();
    unrepresentable.m12 = std::numeric_limits<float>::max();
    EXPECT_FALSE(nori::math::to_transform(unrepresentable));
}
} // namespace
