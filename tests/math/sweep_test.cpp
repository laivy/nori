#include <numbers>
#include <optional>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(sweep_test, crossing_a_wall_reports_the_first_fraction_in_the_target_frame)
{
    constexpr nori::math::aabb2 wall{{5.0f, 0.0f}, {7.0f, 4.0f}};
    constexpr nori::math::circle body{{1.0f, 2.0f}, 1.0f};
    EXPECT_EQ(nori::math::sweep(body, {8.0f, 0.0f}, wall), (nori::math::sweep_hit2{0.375f, {5.0f, 2.0f}, {-1.0f, 0.0f}, 0.0f}));
    EXPECT_EQ(nori::math::sweep(wall, {-8.0f, 0.0f}, body), (nori::math::sweep_hit2{0.375f, {2.0f, 2.0f}, {1.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::sweep(body, {2.99f, 0.0f}, wall));
    EXPECT_FALSE(nori::math::sweep(body, {}, wall));
}

TEST(sweep_test, rounded_corners_reject_inflated_box_false_positives)
{
    constexpr nori::math::aabb2 box{{}, {1.0f, 1.0f}};
    EXPECT_FALSE(nori::math::sweep(nori::math::circle{{-2.0f, -0.8f}, 1.0f}, {1.2f, 0.0f}, box));
    constexpr nori::math::aabb3 cube{{}, {1.0f, 1.0f, 1.0f}};
    EXPECT_FALSE(nori::math::sweep(nori::math::sphere{{-2.0f, -0.8f, -0.8f}, 1.0f}, {5.0f, 0.0f, 0.0f}, cube));
    EXPECT_EQ(nori::math::sweep(nori::math::sphere{{-2.0f, 0.5f, -1.0f}, 1.0f}, {4.0f, 0.0f, 0.0f}, cube), (nori::math::sweep_hit3{0.5f, {0.0f, 0.5f, 0.0f}, {0.0f, 0.0f, -1.0f}, 0.0f}));
}

template <typename Shape, typename Target, typename Vec>
void check_axis_aligned_pair(const Shape& moving, const Shape& overlapping, const Target& target, Vec right)
{
    const auto initial = nori::math::contact(overlapping, target);
    ASSERT_TRUE(initial);
    EXPECT_EQ(initial->normal, -right);
    EXPECT_EQ(initial->point, -right);
    EXPECT_FLOAT_EQ(initial->penetration, 0.5f);
    const auto stationary = nori::math::sweep(overlapping, Vec{}, target);
    ASSERT_TRUE(stationary);
    EXPECT_EQ(stationary->normal, initial->normal);
    EXPECT_EQ(stationary->point, initial->point);
    EXPECT_FLOAT_EQ(stationary->penetration, initial->penetration);
    EXPECT_FLOAT_EQ(stationary->fraction, 0.0f);

    EXPECT_FALSE(nori::math::contact(moving, target));
    EXPECT_FALSE(nori::math::sweep(moving, -right, target));
    const auto hit = nori::math::sweep(moving, right * 4.0f, target);
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->normal, -right);
    EXPECT_EQ(hit->point, -right);
    EXPECT_FLOAT_EQ(hit->fraction, 0.5f);
    EXPECT_FLOAT_EQ(hit->penetration, 0.0f);
}

TEST(sweep_test, all_2d_pairs_share_contact_and_sweep_conventions)
{
    const auto check = [](const auto& target)
    {
        constexpr nori::math::vec2 right{1.0f, 0.0f};
        check_axis_aligned_pair(nori::math::circle{{-4.0f, 0.0f}, 1.0f}, nori::math::circle{{-1.5f, 0.0f}, 1.0f}, target, right);
        check_axis_aligned_pair(nori::math::aabb2{{-5.0f, -1.0f}, {-3.0f, 1.0f}}, nori::math::aabb2{{-2.5f, -1.0f}, {-0.5f, 1.0f}}, target, right);
        check_axis_aligned_pair(nori::math::obb2{{-4.0f, 0.0f}, {1.0f, 1.0f}, 0.0f}, nori::math::obb2{{-1.5f, 0.0f}, {1.0f, 1.0f}, 0.0f}, target, right);
        check_axis_aligned_pair(nori::math::capsule2{{{-4.0f, -1.0f}, {-4.0f, 1.0f}}, 1.0f}, nori::math::capsule2{{{-1.5f, -1.0f}, {-1.5f, 1.0f}}, 1.0f}, target, right);
    };
    check(nori::math::circle{{}, 1.0f});
    check(nori::math::aabb2{{-1.0f, -1.0f}, {1.0f, 1.0f}});
    check(nori::math::obb2{{}, {1.0f, 1.0f}, 0.0f});
    check(nori::math::capsule2{{{0.0f, -1.0f}, {0.0f, 1.0f}}, 1.0f});
}

TEST(sweep_test, all_3d_pairs_share_contact_and_sweep_conventions)
{
    const auto check = [](const auto& target)
    {
        constexpr nori::math::vec3 right{1.0f, 0.0f, 0.0f};
        constexpr nori::math::vec3 half{1.0f, 1.0f, 1.0f};
        check_axis_aligned_pair(nori::math::sphere{{-4.0f, 0.0f, 0.0f}, 1.0f}, nori::math::sphere{{-1.5f, 0.0f, 0.0f}, 1.0f}, target, right);
        check_axis_aligned_pair(nori::math::aabb3{{-5.0f, -1.0f, -1.0f}, {-3.0f, 1.0f, 1.0f}}, nori::math::aabb3{{-2.5f, -1.0f, -1.0f}, {-0.5f, 1.0f, 1.0f}}, target, right);
        check_axis_aligned_pair(nori::math::obb3{{-4.0f, 0.0f, 0.0f}, half, {}}, nori::math::obb3{{-1.5f, 0.0f, 0.0f}, half, {}}, target, right);
        check_axis_aligned_pair(nori::math::capsule3{{{-4.0f, -1.0f, 0.0f}, {-4.0f, 1.0f, 0.0f}}, 1.0f}, nori::math::capsule3{{{-1.5f, -1.0f, 0.0f}, {-1.5f, 1.0f, 0.0f}}, 1.0f}, target, right);
    };
    check(nori::math::sphere{{}, 1.0f});
    check(nori::math::aabb3{{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}});
    check(nori::math::obb3{{}, {1.0f, 1.0f, 1.0f}, {}});
    check(nori::math::capsule3{{{0.0f, -1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}, 1.0f});
}

TEST(sweep_test, start_and_end_contacts_are_included_even_when_moving_away)
{
    constexpr nori::math::circle disk{{-2.0f, 0.0f}, 1.0f};
    constexpr nori::math::circle target{{}, 1.0f};
    constexpr nori::math::sweep_hit2 touching{0.0f, {-1.0f, 0.0f}, {-1.0f, 0.0f}, 0.0f};
    EXPECT_EQ(nori::math::sweep(disk, {}, target), touching);
    EXPECT_EQ(nori::math::sweep(disk, {-2.0f, 0.0f}, target), touching);
    EXPECT_EQ(nori::math::sweep(disk, {0.0f, 1.0f}, target), touching);
    EXPECT_EQ(nori::math::sweep(disk, {1.0f, 0.0f}, nori::math::circle{{1.0f, 0.0f}, 1.0f}), (nori::math::sweep_hit2{1.0f, {}, {-1.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::sweep(disk, {4.0f, 0.0f}, nori::math::circle{{}, -1.0f}));
    EXPECT_FALSE(nori::math::sweep(disk, {4.0f, 0.0f}, nori::math::aabb2{{1.0f, 0.0f}, {0.0f, 1.0f}}));
}

TEST(sweep_test, a_small_initial_gap_is_not_reported_as_a_contact)
{
    constexpr nori::math::circle disk{{}, 1.0f};
    constexpr nori::math::circle target{{2.0f, 0.0001f}, 1.0f};
    EXPECT_FALSE(nori::math::contact(disk, target));
    EXPECT_FALSE(nori::math::sweep(disk, {-1.0f, 0.0f}, target));

    const std::optional<nori::math::sweep_hit2> hit{nori::math::sweep(disk, {1.0f, 0.0f}, target)};
    ASSERT_TRUE(hit);
    EXPECT_GT(hit->fraction, 0.0f);
    EXPECT_FLOAT_EQ(hit->penetration, 0.0f);
}

TEST(sweep_test, aabb_and_oriented_box_share_the_initial_contact_at_large_coordinates)
{
    constexpr nori::math::aabb2 box{{16777216.0f, 0.0f}, {16777218.0f, 2.0f}};
    constexpr nori::math::obb2 point{{16777218.0f, 1.0f}, {}, 0.0f};
    const std::optional<nori::math::contact2> initial{nori::math::contact(point, box)};
    ASSERT_TRUE(initial);
    EXPECT_EQ(initial->point, point.center);
    EXPECT_FLOAT_EQ(initial->penetration, 0.0f);

    const std::optional<nori::math::sweep_hit2> hit{nori::math::sweep(point, {1.0f, 0.0f}, box)};
    ASSERT_TRUE(hit);
    EXPECT_FLOAT_EQ(hit->fraction, 0.0f);
    EXPECT_EQ(hit->point, initial->point);
    EXPECT_EQ(hit->normal, initial->normal);
}

TEST(sweep_test, fast_box_cast_clips_the_entry_face_and_rejects_parallel_misses)
{
    constexpr nori::math::aabb3 wall{{0.0f, 0.0f, 0.0f}, {0.001f, 2.0f, 2.0f}};
    constexpr nori::math::aabb3 moving{{-10001.0f, 1.0f, 0.0f}, {-10000.0f, 3.0f, 2.0f}};
    EXPECT_EQ(nori::math::sweep(moving, {20000.0f, 0.0f, 0.0f}, wall), (nori::math::sweep_hit3{0.5f, {0.0f, 1.5f, 1.0f}, {-1.0f, 0.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::sweep(moving, {0.0f, 1.0f, 2.0f}, wall));
    EXPECT_FALSE(nori::math::sweep(moving, {20000.0f, 5.0f, 0.0f}, wall));
}

TEST(sweep_test, rotated_face_impact_has_a_world_point_and_opposite_reverse_normal)
{
    constexpr nori::math::obb2 wall{{}, {1.0f, 3.0f}, std::numbers::pi_v<float> / 4.0f};
    const nori::math::vec2 normal{nori::math::normalize(nori::math::vec2{1.0f, 1.0f})};
    const nori::math::vec2 tangent{-normal.y, normal.x};
    const nori::math::capsule2 cap{{normal * 4.0f - tangent, normal * 4.0f + tangent}, 1.0f};
    const nori::math::vec2 displacement{normal * -5.0f};
    const std::optional<nori::math::sweep_hit2> hit{nori::math::sweep(cap, displacement, wall)};
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->fraction, 0.4f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(hit->normal, normal);
    const std::optional<nori::math::sweep_hit2> reverse{nori::math::sweep(wall, -displacement, cap)};
    ASSERT_TRUE(reverse);
    EXPECT_NEAR(reverse->fraction, hit->fraction, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(reverse->normal, -normal);
    nori::math::test::expect_vec2_near(reverse->point, hit->point - displacement * hit->fraction);
}

TEST(sweep_test, skew_capsule_axes_hit_along_their_common_normal)
{
    constexpr nori::math::capsule3 x{{{-4.0f, 0.0f, 5.0f}, {4.0f, 0.0f, 5.0f}}, 0.75f};
    constexpr nori::math::capsule3 y{{{1.0f, -4.0f, 0.0f}, {1.0f, 4.0f, 0.0f}}, 0.25f};
    EXPECT_EQ(nori::math::sweep(x, {0.0f, 0.0f, -8.0f}, y), (nori::math::sweep_hit3{0.5f, {1.0f, 0.0f, 0.25f}, {0.0f, 0.0f, 1.0f}, 0.0f}));
    EXPECT_EQ(nori::math::sweep(y, {0.0f, 0.0f, 8.0f}, x), (nori::math::sweep_hit3{0.5f, {1.0f, 0.0f, 4.25f}, {0.0f, 0.0f, -1.0f}, 0.0f}));
}

TEST(sweep_test, a_capsule_side_can_hit_a_box_edge_before_either_endpoint)
{
    constexpr nori::math::aabb3 box{{}, {1.0f, 1.0f, 1.0f}};
    constexpr nori::math::capsule3 cap{{{2.5f, 3.0f, -3.0f}, {2.5f, 3.0f, 4.0f}}, 1.25f};
    const std::optional<nori::math::sweep_hit3> hit{nori::math::sweep(cap, {-1.5f, -2.0f, 0.0f}, box)};
    ASSERT_TRUE(hit);
    EXPECT_FLOAT_EQ(hit->fraction, 0.5f);
    nori::math::test::expect_vector_near(hit->point, {1.0f, 1.0f, 0.5f});
    nori::math::test::expect_vector_near(hit->normal, {0.6f, 0.8f, 0.0f});
}

TEST(sweep_test, rotated_boxes_use_the_edge_cross_axis_to_find_entry)
{
    constexpr nori::math::obb3 box{{}, {2.0f, 0.5f, 0.5f}, nori::math::quat::identity};
    const nori::math::obb3 skew{{0.0f, 0.25f, 2.0f}, box.extents, nori::math::normalize(nori::math::quat{1.0f, 1.0f, 0.0f, 1.0f})};
    constexpr nori::math::vec3 displacement{0.0f, 0.0f, -2.0f};
    const std::optional<nori::math::sweep_hit3> hit{nori::math::sweep(skew, displacement, box)};
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->fraction, 0.125f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(hit->point, {0.375f, 0.5f, 0.5f});
    nori::math::test::expect_vector_near(hit->normal, nori::math::normalize(nori::math::vec3{0.0f, 1.0f, 1.0f}));
    nori::math::obb3 moved{skew};
    moved.center += displacement * (hit->fraction - 0.001f);
    EXPECT_FALSE(nori::math::intersects(moved, box));
    moved.center += displacement * 0.002f;
    EXPECT_TRUE(nori::math::intersects(moved, box));
}

TEST(sweep_test, zero_radius_capsules_cast_as_segments_and_points)
{
    constexpr nori::math::capsule3 axis{{{0.0f, -1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}, 0.0f};
    constexpr nori::math::sphere point{{-2.0f, 0.0f, 0.0f}, 0.0f};
    EXPECT_EQ(nori::math::sweep(point, {4.0f, 0.0f, 0.0f}, axis), (nori::math::sweep_hit3{0.5f, {}, {-1.0f, 0.0f, 0.0f}, 0.0f}));
    EXPECT_FALSE(nori::math::sweep(point, {4.0f, 0.0f, 0.1f}, axis));
    constexpr nori::math::capsule3 ball{{point.center, point.center}, 1.0f};
    EXPECT_EQ(nori::math::sweep(ball, {4.0f, 0.0f, 0.0f}, axis), nori::math::sweep(nori::math::sphere{point.center, 1.0f}, {4.0f, 0.0f, 0.0f}, axis));
}

TEST(sweep_test, small_target_keeps_a_unit_normal_at_large_travel_distances)
{
    constexpr nori::math::circle disk{{-1.0e18f, 0.0f}, 1.0f};
    constexpr nori::math::circle target{{}, 1.0f};
    const std::optional<nori::math::sweep_hit2> hit{nori::math::sweep(disk, {2.0e18f, 0.0f}, target)};
    ASSERT_TRUE(hit);
    EXPECT_FLOAT_EQ(hit->fraction, 0.5f);
    nori::math::test::expect_vec2_near(hit->normal, {-1.0f, 0.0f});
    nori::math::test::expect_vec2_near(hit->point, {-1.0f, 0.0f});
}
} // namespace
