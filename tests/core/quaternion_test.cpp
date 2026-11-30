#include <cmath>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/core/quaternion.hpp>

namespace
{
using nori::core::mat4;
using nori::core::quat;
using nori::core::vec3;
using nori::core::vec4;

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
    EXPECT_NEAR(length(actual), 1.0f, tolerance);
    EXPECT_NEAR(std::abs(dot(actual, expected)), 1.0f, tolerance);
}

TEST(quaternion_test, identity_and_axis_angle)
{
    static_assert(quat{} == quat::identity);
    static_assert(length_squared(quat::identity) == 1.0f);
    EXPECT_EQ(to_mat4(quat::identity), mat4::identity);
    const quat rotation{{0.0f, 0.0f, 1.0f}, half_pi};
    expect_vector_near(rotate(rotation, {1.0f, 0.0f, 0.0f}), {0.0f, 1.0f, 0.0f});
    expect_vector_near(axis(rotation), {0.0f, 0.0f, 1.0f});
    EXPECT_NEAR(angle(rotation), half_pi, tolerance);
    expect_vector_near(axis(quat::identity), {1.0f, 0.0f, 0.0f});
    EXPECT_FLOAT_EQ(angle(quat::identity), 0.0f);
}

TEST(quaternion_test, normalize_and_inverse)
{
    const quat value{1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_FLOAT_EQ(length_squared(value), 30.0f);
    EXPECT_NEAR(length(normalize(value)), 1.0f, tolerance);
    EXPECT_EQ(conjugate(value), (quat{-1.0f, -2.0f, -3.0f, 4.0f}));
    const quat product{value * inverse(value)};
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
    const vec3 rotated{rotate(second * first, value)};
    expect_vector_near(rotated, rotate(second, rotate(first, value)));
    const vec4 transformed{vec4{value.x, value.y, value.z, 0.0f} * to_mat4(first) * to_mat4(second)};
    expect_vector_near(rotated, {transformed.x, transformed.y, transformed.z});
}

TEST(quaternion_test, from_directions)
{
    const vec3 from{1.0f, 0.0f, 0.0f};
    for (const vec3 target : {from, vec3{0.0f, 1.0f, 0.0f}, -from})
    {
        const quat rotation{from, target};
        EXPECT_NEAR(length(rotation), 1.0f, tolerance);
        expect_vector_near(rotate(rotation, from), target);
    }
}

TEST(quaternion_test, shortest_path_interpolation)
{
    const quat target{{0.0f, 0.0f, 1.0f}, half_pi};
    const quat halfway{{0.0f, 0.0f, 1.0f}, half_pi * 0.5f};
    expect_same_rotation(nlerp(quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(slerp(quat::identity, -target, 0.5f), halfway);
    expect_same_rotation(nlerp(target, -target, 0.5f), target);
    expect_same_rotation(slerp(target, -target, 0.5f), target);
    expect_same_rotation(slerp(quat::identity, target, 0.0f), quat::identity);
    expect_same_rotation(slerp(quat::identity, target, 1.0f), target);
    EXPECT_NEAR(angle(slerp(quat::identity, target, 0.25f)), half_pi * 0.25f, tolerance);
}

TEST(quaternion_test, matrix_round_trip)
{
    expect_same_rotation(to_quat(mat4::identity), quat::identity);
    for (const vec3 direction : {vec3{1.0f, 0.0f, 0.0f}, vec3{0.0f, 1.0f, 0.0f}, vec3{0.0f, 0.0f, 1.0f}})
    {
        const quat rotation{direction, std::numbers::pi_v<float>};
        expect_same_rotation(to_quat(to_mat4(rotation)), rotation);
    }
    const quat rotation{vec3{0.3f, 0.5f, -0.7f}};
    expect_same_rotation(to_quat(to_mat4(rotation)), rotation);
}

TEST(quaternion_test, euler_round_trip)
{
    const vec3 angles{0.3f, 0.5f, -0.7f};
    const quat rotation{angles};
    const quat x{{1.0f, 0.0f, 0.0f}, angles.x};
    const quat y{{0.0f, 1.0f, 0.0f}, angles.y};
    const quat z{{0.0f, 0.0f, 1.0f}, angles.z};
    expect_same_rotation(rotation, z * y * x);
    expect_vector_near(to_euler(rotation), angles);
    for (const float pitch : {half_pi, -half_pi})
    {
        const quat locked{vec3{0.3f, pitch, -0.7f}};
        expect_same_rotation(quat{to_euler(locked)}, locked);
    }
}
} // namespace
