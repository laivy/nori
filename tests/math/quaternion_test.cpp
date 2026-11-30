#include <cmath>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math/quaternion.hpp>

namespace
{
using nori::math::mat4;
using nori::math::quat;
using nori::math::vec3;
using nori::math::vec4;

constexpr float tolerance{0.0001f};
constexpr float half_pi{std::numbers::pi_v<float> * 0.5f};

void expect_vector_near(vec3 actual, vec3 expected)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

void expect_same_rotation(quat actual, quat expected)
{
    EXPECT_NEAR(nori::math::length(actual), 1.0f, tolerance);
    EXPECT_NEAR(std::abs(nori::math::dot(actual, expected)), 1.0f, tolerance);
}

TEST(quaternion_test, identity_and_axis_angle)
{
    static_assert(quat{} == quat::identity);
    static_assert(nori::math::length_squared(quat::identity) == 1.0f);
    EXPECT_EQ(nori::math::to_mat4(quat::identity), mat4::identity);
    const quat rotation{{0.0f, 0.0f, 1.0f}, half_pi};
    expect_vector_near(nori::math::rotate(rotation, {1.0f, 0.0f, 0.0f}), {0.0f, 1.0f, 0.0f});
    expect_vector_near(nori::math::axis(rotation), {0.0f, 0.0f, 1.0f});
    EXPECT_NEAR(nori::math::angle(rotation), half_pi, tolerance);
    expect_vector_near(nori::math::axis(quat::identity), {1.0f, 0.0f, 0.0f});
    EXPECT_FLOAT_EQ(nori::math::angle(quat::identity), 0.0f);
}

TEST(quaternion_test, normalize_and_inverse)
{
    const quat value{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_FLOAT_EQ(nori::math::length_squared(value), 30.0f);
    EXPECT_NEAR(nori::math::length(nori::math::normalize(value)), 1.0f, tolerance);
    EXPECT_EQ(nori::math::conjugate(value), (quat{-1.0f, -2.0f, -3.0f, 4.0f}));
    const quat product{value * nori::math::inverse(value)};
    EXPECT_NEAR(product.x, 0.0f, tolerance);
    EXPECT_NEAR(product.y, 0.0f, tolerance);
    EXPECT_NEAR(product.z, 0.0f, tolerance);
    EXPECT_NEAR(product.w, 1.0f, tolerance);
}

TEST(quaternion_test, composition_matches_row_vector_matrix)
{
    const quat first{{1.0f, 0.0f, 0.0f}, half_pi};
    const quat second{{0.0f, 1.0f, 0.0f}, half_pi};
    const vec3 value{0.0f, 1.0f, 0.0f};
    const vec3 rotated{nori::math::rotate(second * first, value)};
    expect_vector_near(rotated, nori::math::rotate(second, nori::math::rotate(first, value)));
    const vec4 transformed{vec4{value.x, value.y, value.z, 0.0f} * nori::math::to_mat4(first) * nori::math::to_mat4(second)};
    expect_vector_near(rotated, {transformed.x, transformed.y, transformed.z});
}

TEST(quaternion_test, from_directions)
{
    const vec3 from{1.0f, 0.0f, 0.0f};
    for (const vec3 target : {from, vec3{0.0f, 1.0f, 0.0f}, -from})
    {
        const quat rotation{from, target};
        EXPECT_NEAR(nori::math::length(rotation), 1.0f, tolerance);
        expect_vector_near(nori::math::rotate(rotation, from), target);
    }
}

TEST(quaternion_test, shortest_path_interpolation)
{
    const quat target{{0.0f, 0.0f, 1.0f}, half_pi};
    const quat halfway{{0.0f, 0.0f, 1.0f}, half_pi * 0.5f};
    expect_same_rotation(nori::math::nlerp(quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(nori::math::slerp(quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(nori::math::nlerp(target, -target, 0.5f), target);
    expect_same_rotation(nori::math::slerp(target, -target, 0.5f), target);
    expect_same_rotation(nori::math::slerp(quat::identity, target, 0.0f), quat::identity);
    expect_same_rotation(nori::math::slerp(quat::identity, target, 1.0f), target);
    EXPECT_NEAR(nori::math::angle(nori::math::slerp(quat::identity, target, 0.25f)), half_pi * 0.25f, tolerance);
}

TEST(quaternion_test, matrix_round_trip)
{
    expect_same_rotation(nori::math::to_quat(mat4::identity), quat::identity);
    for (const vec3 direction : {vec3{1.0f, 0.0f, 0.0f}, vec3{0.0f, 1.0f, 0.0f}, vec3{0.0f, 0.0f, 1.0f}})
    {
        const quat rotation{direction, std::numbers::pi_v<float>};
        expect_same_rotation(nori::math::to_quat(nori::math::to_mat4(rotation)), rotation);
    }
    const quat rotation{vec3{0.3f, 0.5f, -0.7f}};
    expect_same_rotation(nori::math::to_quat(nori::math::to_mat4(rotation)), rotation);
}

TEST(quaternion_test, euler_round_trip)
{
    const vec3 angles{0.3f, 0.5f, -0.7f};
    const quat rotation{angles};
    const quat x{{1.0f, 0.0f, 0.0f}, angles.x};
    const quat y{{0.0f, 1.0f, 0.0f}, angles.y};
    const quat z{{0.0f, 0.0f, 1.0f}, angles.z};
    expect_same_rotation(rotation, z * y * x);
    expect_vector_near(nori::math::to_euler(rotation), angles);
    for (const float pitch : {half_pi, -half_pi})
    {
        const quat locked{vec3{0.3f, pitch, -0.7f}};
        expect_same_rotation(quat{nori::math::to_euler(locked)}, locked);
    }
}
}
