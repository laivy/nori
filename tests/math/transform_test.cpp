#include <cmath>
#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/transform.hpp>

namespace
{
TEST(transform_test, identity)
{
    const auto matrix{nori::math::to_mat4(nori::math::transform::identity)};
    const auto composed{nori::math::compose_transform(nori::math::transform::identity, nori::math::transform::identity)};
    EXPECT_EQ(matrix, nori::math::mat4::identity);
    EXPECT_FLOAT_EQ(composed.position.x, 0.0f);
    EXPECT_FLOAT_EQ(composed.rotation.w, 1.0f);
    EXPECT_FLOAT_EQ(composed.scale.x, 1.0f);
}

TEST(transform_test, relative_round_trip)
{
    auto parent{nori::math::transform::identity};
    parent.position = {2.0f, 3.0f, 4.0f};
    parent.scale = {2.0f, 2.0f, 2.0f};
    parent.rotation = nori::math::quat{{0.0f, 0.0f, 1.0f}, 0.5f};
    auto child{nori::math::transform::identity};
    child.position = {1.0f, -2.0f, 3.0f};
    const auto world{nori::math::compose_transform(parent, child)};
    const auto relative{nori::math::relative_to(world, parent)};
    EXPECT_NEAR(relative.position.x, child.position.x, 0.0001f);
    EXPECT_NEAR(relative.position.y, child.position.y, 0.0001f);
    EXPECT_NEAR(relative.position.z, child.position.z, 0.0001f);
    EXPECT_NEAR(relative.rotation.w, child.rotation.w, 0.0001f);
    EXPECT_NEAR(relative.scale.x, child.scale.x, 0.0001f);
}

using nori::math::mat4;
using nori::math::quat;
using nori::math::transform;
using nori::math::vec3;
using nori::math::vec4;

constexpr float tolerance{0.0001f};

void expect_vector_near(vec3 actual, vec3 expected)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

void expect_matrix_near(const mat4& actual, const mat4& expected)
{
    for (const vec4 axis : {vec4{1.0f, 0.0f, 0.0f, 0.0f}, vec4{0.0f, 1.0f, 0.0f, 0.0f}, vec4{0.0f, 0.0f, 1.0f, 0.0f}, vec4{0.0f, 0.0f, 0.0f, 1.0f}})
    {
        const vec4 lhs{axis * actual};
        const vec4 rhs{axis * expected};
        EXPECT_NEAR(lhs.x, rhs.x, tolerance);
        EXPECT_NEAR(lhs.y, rhs.y, tolerance);
        EXPECT_NEAR(lhs.z, rhs.z, tolerance);
        EXPECT_NEAR(lhs.w, rhs.w, tolerance);
    }
}

TEST(transform_test, interpolation)
{
    const float half_pi{std::numbers::pi_v<float> * 0.5f};
    const transform from{transform::identity};
    const transform to{{2.0f, 4.0f, 6.0f}, -quat{{0.0f, 0.0f, 1.0f}, half_pi}, {3.0f, 5.0f, 7.0f}};
    const transform halfway{nori::math::lerp(from, to, 0.5f)};
    expect_vector_near(halfway.position, {1.0f, 2.0f, 3.0f});
    expect_vector_near(halfway.scale, {2.0f, 3.0f, 4.0f});
    EXPECT_NEAR(std::abs(nori::math::dot(halfway.rotation, quat{{0.0f, 0.0f, 1.0f}, half_pi * 0.5f})), 1.0f, tolerance);
    expect_matrix_near(nori::math::to_mat4(nori::math::lerp(from, to, 0.0f)), nori::math::to_mat4(from));
    expect_matrix_near(nori::math::to_mat4(nori::math::lerp(from, to, 1.0f)), nori::math::to_mat4(to));
}

TEST(transform_test, vector_transform)
{
    const transform pose{{2.0f, 3.0f, 4.0f}, quat{vec3{0.2f, 0.4f, -0.6f}}, {2.0f, -3.0f, 4.0f}};
    const mat4 matrix{nori::math::to_mat4(pose)};
    expect_matrix_near(matrix, nori::math::scale_matrix(pose.scale) * nori::math::to_mat4(pose.rotation) * nori::math::translation_matrix(pose.position));
    constexpr vec3 value{1.0f, -2.0f, 3.0f};
    expect_vector_near(nori::math::transform_point(value, pose), nori::math::transform_point(value, matrix));
    expect_vector_near(nori::math::transform_direction(value, pose), nori::math::transform_direction(value, matrix));
}

TEST(transform_test, decomposition)
{
    const auto identity{nori::math::to_transform(mat4::identity)};
    ASSERT_TRUE(identity);
    expect_matrix_near(nori::math::to_mat4(*identity), mat4::identity);
    for (const float x : {-2.0f, 2.0f})
    {
        for (const float y : {-3.0f, 3.0f})
        {
            for (const float z : {-4.0f, 4.0f})
            {
                const transform original{{2.0f, 3.0f, 4.0f}, quat{vec3{0.4f, -0.7f, 1.2f}}, {x, y, z}};
                const mat4 matrix{nori::math::to_mat4(original)};
                const auto decomposed{nori::math::to_transform(matrix)};
                ASSERT_TRUE(decomposed);
                expect_matrix_near(nori::math::to_mat4(*decomposed), matrix);
                EXPECT_EQ(decomposed->scale.x < 0.0f, x * y * z < 0.0f);
                EXPECT_GT(decomposed->scale.y, 0.0f);
                EXPECT_GT(decomposed->scale.z, 0.0f);
                EXPECT_NEAR(nori::math::length(decomposed->rotation), 1.0f, tolerance);
            }
        }
    }
    const auto tiny{nori::math::to_transform(nori::math::scale_matrix({1.0e-20f, 2.0f, 3.0f}))};
    ASSERT_TRUE(tiny);
    EXPECT_FLOAT_EQ(tiny->scale.x, 1.0e-20f);
}

TEST(transform_test, decomposition_rejects_non_trs)
{
    EXPECT_FALSE(nori::math::to_transform(nori::math::scale_matrix({0.0f, 1.0f, 1.0f})));
    auto shear{mat4::identity};
    shear.m12 = 0.25f;
    EXPECT_FALSE(nori::math::to_transform(shear));
    EXPECT_FALSE(nori::math::to_transform(nori::math::perspective_fov(1.0f, 1.0f, 0.1f, 10.0f)));
    auto nonfinite{mat4::identity};
    nonfinite.m22 = std::numeric_limits<float>::infinity();
    EXPECT_FALSE(nori::math::to_transform(nonfinite));
    nonfinite = mat4::identity;
    nonfinite.m41 = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(nori::math::to_transform(nonfinite));
}
}
