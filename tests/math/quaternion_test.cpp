#include <cmath>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/quaternion.hpp>

#include "math_test_helpers.hpp"

namespace
{
constexpr float half_pi{std::numbers::pi_v<float> * 0.5f};

void expect_same_rotation(nori::math::quat actual, nori::math::quat expected)
{
    EXPECT_NEAR(nori::math::length(actual), 1.0f, nori::math::test::tolerance);
    EXPECT_NEAR(std::abs(nori::math::dot(actual, expected)), 1.0f, nori::math::test::tolerance);
}

TEST(quaternion_test, default_quaternion_represents_identity_rotation)
{
    static_assert(nori::math::quat{} == nori::math::quat::identity);
    static_assert(nori::math::length_squared(nori::math::quat::identity) == 1.0f);
    EXPECT_EQ(nori::math::to_mat4(nori::math::quat::identity), nori::math::mat4::identity);
    nori::math::test::expect_vector_near(nori::math::axis(nori::math::quat::identity), {1.0f, 0.0f, 0.0f});
    EXPECT_FLOAT_EQ(nori::math::angle(nori::math::quat::identity), 0.0f);
}

TEST(quaternion_test, axis_angle_describes_the_constructed_rotation)
{
    const nori::math::quat rotation{{0.0f, 0.0f, 1.0f}, half_pi};
    nori::math::test::expect_vector_near(nori::math::rotate(rotation, {1.0f, 0.0f, 0.0f}), {0.0f, 1.0f, 0.0f});
    nori::math::test::expect_vector_near(nori::math::axis(rotation), {0.0f, 0.0f, 1.0f});
    EXPECT_NEAR(nori::math::angle(rotation), half_pi, nori::math::test::tolerance);
}

TEST(quaternion_test, length_squared_is_the_sum_of_squared_components)
{
    const nori::math::quat value{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_FLOAT_EQ(nori::math::length_squared(value), 30.0f);
}

TEST(quaternion_test, normalize_returns_a_unit_quaternion)
{
    const nori::math::quat value{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_NEAR(nori::math::length(nori::math::normalize(value)), 1.0f, nori::math::test::tolerance);
}

TEST(quaternion_test, conjugate_negates_the_vector_components)
{
    const nori::math::quat value{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_EQ(nori::math::conjugate(value), (nori::math::quat{-1.0f, -2.0f, -3.0f, 4.0f}));
}

TEST(quaternion_test, multiplying_by_the_inverse_returns_identity)
{
    const nori::math::quat value{1.0f, 2.0f, 3.0f, 4.0f};
    const nori::math::quat product{value * nori::math::inverse(value)};
    EXPECT_NEAR(product.x, 0.0f, nori::math::test::tolerance);
    EXPECT_NEAR(product.y, 0.0f, nori::math::test::tolerance);
    EXPECT_NEAR(product.z, 0.0f, nori::math::test::tolerance);
    EXPECT_NEAR(product.w, 1.0f, nori::math::test::tolerance);
}

TEST(quaternion_test, composition_matches_row_vector_matrix)
{
    const nori::math::quat first{{1.0f, 0.0f, 0.0f}, half_pi};
    const nori::math::quat second{{0.0f, 1.0f, 0.0f}, half_pi};
    const nori::math::vec3 value{0.0f, 1.0f, 0.0f};
    const nori::math::vec3 rotated{nori::math::rotate(second * first, value)};
    nori::math::test::expect_vector_near(rotated, nori::math::rotate(second, nori::math::rotate(first, value)));
    const nori::math::vec4 transformed{nori::math::vec4{value.x, value.y, value.z, 0.0f} * nori::math::to_mat4(first) * nori::math::to_mat4(second)};
    nori::math::test::expect_vector_near(rotated, {transformed.x, transformed.y, transformed.z});
}

TEST(quaternion_test, from_two_directions_rotates_source_onto_target)
{
    const nori::math::vec3 from{1.0f, 0.0f, 0.0f};
    for (const nori::math::vec3 target : {from, nori::math::vec3{0.0f, 1.0f, 0.0f}, -from})
    {
        const nori::math::quat rotation{from, target};
        EXPECT_NEAR(nori::math::length(rotation), 1.0f, nori::math::test::tolerance);
        nori::math::test::expect_vector_near(nori::math::rotate(rotation, from), target);
    }
}

TEST(quaternion_test, nlerp_and_slerp_follow_the_shortest_arc)
{
    const nori::math::quat target{{0.0f, 0.0f, 1.0f}, half_pi};
    const nori::math::quat halfway{{0.0f, 0.0f, 1.0f}, half_pi * 0.5f};
    expect_same_rotation(nori::math::nlerp(nori::math::quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(nori::math::slerp(nori::math::quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(nori::math::nlerp(target, -target, 0.5f), target);
    expect_same_rotation(nori::math::slerp(target, -target, 0.5f), target);
    expect_same_rotation(nori::math::slerp(nori::math::quat::identity, target, 0.0f), nori::math::quat::identity);
    expect_same_rotation(nori::math::slerp(nori::math::quat::identity, target, 1.0f), target);
    EXPECT_NEAR(nori::math::angle(nori::math::slerp(nori::math::quat::identity, target, 0.25f)), half_pi * 0.25f, nori::math::test::tolerance);
}

TEST(quaternion_test, matrix_conversion_round_trips_rotations)
{
    expect_same_rotation(nori::math::to_quat(nori::math::mat4::identity), nori::math::quat::identity);
    for (const nori::math::vec3 direction : {nori::math::vec3{1.0f, 0.0f, 0.0f}, nori::math::vec3{0.0f, 1.0f, 0.0f}, nori::math::vec3{0.0f, 0.0f, 1.0f}})
    {
        const nori::math::quat rotation{direction, std::numbers::pi_v<float>};
        expect_same_rotation(nori::math::to_quat(nori::math::to_mat4(rotation)), rotation);
    }
    const nori::math::quat rotation{nori::math::vec3{0.3f, 0.5f, -0.7f}};
    expect_same_rotation(nori::math::to_quat(nori::math::to_mat4(rotation)), rotation);
}

TEST(quaternion_test, euler_angles_round_trip_through_quaternion)
{
    const nori::math::vec3 angles{0.3f, 0.5f, -0.7f};
    const nori::math::quat rotation{angles};
    const nori::math::quat x{{1.0f, 0.0f, 0.0f}, angles.x};
    const nori::math::quat y{{0.0f, 1.0f, 0.0f}, angles.y};
    const nori::math::quat z{{0.0f, 0.0f, 1.0f}, angles.z};
    expect_same_rotation(rotation, z * y * x);
    nori::math::test::expect_vector_near(nori::math::to_euler(rotation), angles);
    for (const float pitch : {half_pi, -half_pi})
    {
        const nori::math::quat locked{nori::math::vec3{0.3f, pitch, -0.7f}};
        expect_same_rotation(nori::math::quat{nori::math::to_euler(locked)}, locked);
    }
}
} // namespace
