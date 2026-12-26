#include <numbers>
#include <optional>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(contact_test, circle_wall_reports_the_target_point_in_both_orders)
{
    constexpr nori::math::aabb2 wall{{5.0f, 0.0f}, {7.0f, 4.0f}};
    constexpr nori::math::circle body{{4.25f, 2.0f}, 1.0f};
    EXPECT_EQ(nori::math::contact(body, wall), (nori::math::contact2{{5.0f, 2.0f}, {-1.0f, 0.0f}, 0.25f}));
    EXPECT_EQ(nori::math::contact(wall, body), (nori::math::contact2{{5.25f, 2.0f}, {1.0f, 0.0f}, 0.25f}));
    EXPECT_EQ(nori::math::contact(nori::math::circle{{4.0f, 2.0f}, 1.0f}, wall), (nori::math::contact2{{5.0f, 2.0f}, {-1.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::contact(nori::math::circle{{3.9f, 2.0f}, 1.0f}, wall));
}

TEST(contact_test, containment_uses_the_shortest_exit_distance)
{
    constexpr nori::math::aabb2 box{{}, {8.0f, 6.0f}};
    EXPECT_EQ(nori::math::contact(nori::math::circle{{1.0f, 2.0f}, 1.0f}, box), (nori::math::contact2{{0.0f, 2.0f}, {-1.0f, 0.0f}, 2.0f}));
    EXPECT_EQ(nori::math::contact(nori::math::aabb2{{1.0f, 2.0f}, {2.0f, 3.0f}}, box), (nori::math::contact2{{0.0f, 2.5f}, {-1.0f, 0.0f}, 2.0f}));
    constexpr nori::math::sphere ball{{1.0f, 2.0f, 3.0f}, 1.0f};
    EXPECT_EQ(nori::math::contact(ball, ball), (nori::math::contact3{{2.0f, 2.0f, 3.0f}, {1.0f, 0.0f, 0.0f}, 2.0f}));
    constexpr nori::math::aabb3 cube{{}, {2.0f, 2.0f, 2.0f}};
    EXPECT_EQ(nori::math::contact(cube, cube), (nori::math::contact3{{2.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 2.0f}));
}

TEST(contact_test, rotated_faces_return_a_world_normal_and_clipped_midpoint)
{
    constexpr float angle{std::numbers::pi_v<float> / 4.0f};
    constexpr nori::math::obb2 wall{{}, {1.0f, 2.0f}, angle};
    const nori::math::vec2 normal{nori::math::normalize(nori::math::vec2{1.0f, 1.0f})};
    const nori::math::vec2 tangent{-normal.y, normal.x};
    const nori::math::obb2 body{normal * 1.75f + tangent * 2.0f, {1.0f, 1.0f}, angle};
    const std::optional<nori::math::contact2> hit{nori::math::contact(body, wall)};
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->penetration, 0.25f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(hit->normal, normal);
    nori::math::test::expect_vec2_near(hit->point, normal + tangent * 1.5f);
    const std::optional<nori::math::contact2> reverse{nori::math::contact(wall, body)};
    ASSERT_TRUE(reverse);
    nori::math::test::expect_vec2_near(reverse->point, hit->point - hit->normal * hit->penetration);
    nori::math::test::expect_vec2_near(reverse->normal, -normal);
}

TEST(contact_test, rotated_box_against_a_face_clips_the_contact_polygon)
{
    constexpr nori::math::aabb3 floor{{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 0.0f}};
    const nori::math::obb3 body{{0.0f, 0.0f, 0.75f}, {1.0f, 1.0f, 1.0f}, nori::math::quat{{0.0f, 0.0f, 1.0f}, std::numbers::pi_v<float> / 4.0f}};
    const std::optional<nori::math::contact3> hit{nori::math::contact(body, floor)};
    ASSERT_TRUE(hit);
    EXPECT_FLOAT_EQ(hit->penetration, 0.25f);
    nori::math::test::expect_vector_near(hit->normal, {0.0f, 0.0f, 1.0f});
    nori::math::test::expect_vector_near(hit->point, {});
}

TEST(contact_test, crossing_capsules_separate_in_the_available_dimension)
{
    constexpr nori::math::capsule2 x2{{{-2.0f, 0.0f}, {2.0f, 0.0f}}, 0.5f};
    constexpr nori::math::capsule2 y2{{{0.0f, -2.0f}, {0.0f, 2.0f}}, 0.5f};
    EXPECT_EQ(nori::math::contact(x2, y2), (nori::math::contact2{{0.0f, 2.5f}, {0.0f, 1.0f}, 3.0f}));

    constexpr nori::math::capsule3 x3{{{-2.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f}}, 0.5f};
    constexpr nori::math::capsule3 y3{{{0.0f, -2.0f, 0.0f}, {0.0f, 2.0f, 0.0f}}, 0.5f};
    EXPECT_EQ(nori::math::contact(x3, y3), (nori::math::contact3{{0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, 1.0f}));
    EXPECT_EQ(nori::math::contact(x3, nori::math::capsule3{{y3.axis.end, y3.axis.start}, y3.radius}), nori::math::contact(x3, y3));
    EXPECT_EQ(nori::math::contact(nori::math::sphere{{}, 1.0f}, x3), (nori::math::contact3{{0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, 1.5f}));
}

TEST(contact_test, capsule_crossing_a_box_uses_the_shortest_exit_axis)
{
    constexpr nori::math::capsule3 cap{{{-3.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}}, 0.25f};
    constexpr nori::math::aabb3 box{{-1.0f, -1.0f, -2.0f}, {2.0f, 0.5f, 2.0f}};
    EXPECT_EQ(nori::math::contact(cap, box), (nori::math::contact3{{0.5f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.75f}));
    EXPECT_EQ(nori::math::contact(box, cap), (nori::math::contact3{{0.5f, -0.25f, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.75f}));
}

TEST(contact_test, capsules_use_nearest_points_on_an_edge_and_a_parallel_axis)
{
    constexpr nori::math::capsule3 cap{{{1.3f, 1.4f, -2.0f}, {1.3f, 1.4f, 2.0f}}, 0.75f};
    constexpr nori::math::aabb3 box{{}, {1.0f, 1.0f, 1.0f}};
    const std::optional<nori::math::contact3> hit{nori::math::contact(cap, box)};
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->penetration, 0.25f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(hit->point, {1.0f, 1.0f, 0.5f});
    nori::math::test::expect_vector_near(hit->normal, {0.6f, 0.8f, 0.0f});
    constexpr nori::math::capsule2 lhs{{{0.0f, -1.0f}, {0.0f, 3.0f}}, 1.0f};
    constexpr nori::math::capsule2 rhs{{{1.5f, 1.0f}, {1.5f, -3.0f}}, 1.0f};
    EXPECT_EQ(nori::math::contact(lhs, rhs), (nori::math::contact2{{0.5f, 0.0f}, {-1.0f, 0.0f}, 0.5f}));
}

TEST(contact_test, zero_size_shapes_are_supported_and_negative_sizes_are_rejected)
{
    constexpr nori::math::capsule2 point{{}, 0.0f};
    constexpr nori::math::aabb2 box{{-1.0f, -2.0f}, {1.0f, 2.0f}};
    EXPECT_EQ(nori::math::contact(point, box), (nori::math::contact2{{1.0f, 0.0f}, {1.0f, 0.0f}, 1.0f}));
    EXPECT_EQ(nori::math::contact(point, point), (nori::math::contact2{{}, {1.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::contact(nori::math::capsule2{{}, -1.0f}, box));
    EXPECT_FALSE(nori::math::contact(point, nori::math::aabb2{box.max, box.min}));
    EXPECT_FALSE(nori::math::contact(point, nori::math::obb2{{}, {-1.0f, 1.0f}, 0.0f}));
}
} // namespace
