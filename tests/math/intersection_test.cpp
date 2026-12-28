#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(intersection_test, contains_checks_points_and_bounds_of_boxes_circles_and_spheres)
{
    constexpr nori::math::aabb2 box2{{0.0f, 0.0f}, {10.0f, 5.0f}};
    EXPECT_TRUE(nori::math::contains(box2, nori::math::vec2{0.0f, 5.0f}));
    EXPECT_TRUE(nori::math::contains(box2, nori::math::vec2{3.0f, 2.0f}));
    EXPECT_FALSE(nori::math::contains(box2, nori::math::vec2{10.1f, 2.0f}));
    EXPECT_TRUE(nori::math::contains(box2, nori::math::aabb2{{1.0f, 1.0f}, {9.0f, 4.0f}}));
    EXPECT_FALSE(nori::math::contains(box2, nori::math::aabb2{{1.0f, 1.0f}, {11.0f, 4.0f}}));

    constexpr nori::math::aabb3 box3{{-1.0f, -1.0f, -1.0f}, {2.0f, 2.0f, 2.0f}};
    EXPECT_TRUE(nori::math::contains(box3, nori::math::vec3{0.0f, 0.0f, 2.0f}));
    EXPECT_FALSE(nori::math::contains(box3, nori::math::vec3{0.0f, 0.0f, 2.1f}));
    EXPECT_TRUE(nori::math::contains(box3, nori::math::aabb3{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}}));
    EXPECT_FALSE(nori::math::contains(box3, nori::math::aabb3{{-2.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}}));

    constexpr nori::math::circle c{{1.0f, 2.0f}, 3.0f};
    EXPECT_TRUE(nori::math::contains(c, {4.0f, 2.0f}));
    EXPECT_FALSE(nori::math::contains(c, {4.1f, 2.0f}));
    EXPECT_FALSE(nori::math::contains(nori::math::circle{{0.0f, 0.0f}, -1.0f}, {0.0f, 0.0f}));

    constexpr nori::math::sphere s{{1.0f, 2.0f, 3.0f}, 2.0f};
    EXPECT_TRUE(nori::math::contains(s, {1.0f, 4.0f, 3.0f}));
    EXPECT_FALSE(nori::math::contains(s, {1.0f, 4.1f, 3.0f}));
    EXPECT_FALSE(nori::math::contains(nori::math::sphere{{0.0f, 0.0f, 0.0f}, -0.5f}, {0.0f, 0.0f, 0.0f}));
}

TEST(intersection_test, point_containment_excludes_zero_area_boxes)
{
    constexpr nori::math::aabb2 vertical{{2.0f, 1.0f}, {2.0f, 4.0f}};
    constexpr nori::math::aabb2 horizontal{{1.0f, 2.0f}, {4.0f, 2.0f}};
    constexpr nori::math::aabb2 point_box{{2.0f, 2.0f}, {2.0f, 2.0f}};
    constexpr nori::math::vec2 point{2.0f, 2.0f};
    EXPECT_FALSE(nori::math::contains(vertical, point));
    EXPECT_FALSE(nori::math::contains(horizontal, point));
    EXPECT_FALSE(nori::math::contains(point_box, point));
}

TEST(intersection_test, intersects_2d_and_3d_pairs_symmetrically)
{
    constexpr nori::math::aabb2 box2{{0.0f, 0.0f}, {4.0f, 4.0f}};
    EXPECT_TRUE(nori::math::intersects(box2, nori::math::aabb2{{3.0f, 2.0f}, {6.0f, 5.0f}}));
    EXPECT_TRUE(nori::math::intersects(box2, nori::math::aabb2{{4.0f, 4.0f}, {6.0f, 6.0f}}));
    EXPECT_FALSE(nori::math::intersects(box2, nori::math::aabb2{{4.1f, 0.0f}, {6.0f, 4.0f}}));

    constexpr nori::math::aabb3 box3{{0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}};
    EXPECT_TRUE(nori::math::intersects(box3, nori::math::aabb3{{1.5f, 1.5f, 1.5f}, {3.0f, 3.0f, 3.0f}}));
    EXPECT_FALSE(nori::math::intersects(box3, nori::math::aabb3{{0.0f, 0.0f, 2.1f}, {2.0f, 2.0f, 4.0f}}));

    constexpr nori::math::circle c1{{0.0f, 0.0f}, 2.0f};
    constexpr nori::math::circle c2{{3.5f, 0.0f}, 2.0f};
    constexpr nori::math::circle c3{{5.0f, 0.0f}, 2.0f};
    EXPECT_TRUE(nori::math::intersects(c1, c2));
    EXPECT_FALSE(nori::math::intersects(c1, c3));

    constexpr nori::math::sphere s1{{0.0f, 0.0f, 0.0f}, 2.0f};
    constexpr nori::math::sphere s2{{0.0f, 4.0f, 0.0f}, 2.0f};
    constexpr nori::math::sphere s3{{0.0f, 4.1f, 0.0f}, 2.0f};
    EXPECT_TRUE(nori::math::intersects(s1, s2));
    EXPECT_FALSE(nori::math::intersects(s1, s3));

    constexpr nori::math::circle overlap_c{{5.0f, 2.0f}, 1.0f};
    constexpr nori::math::circle miss_c{{5.5f, 2.0f}, 1.0f};
    EXPECT_TRUE(nori::math::intersects(box2, overlap_c));
    EXPECT_TRUE(nori::math::intersects(overlap_c, box2));
    EXPECT_FALSE(nori::math::intersects(box2, miss_c));
    EXPECT_FALSE(nori::math::intersects(miss_c, box2));

    constexpr nori::math::sphere overlap_s{{3.0f, 1.0f, 1.0f}, 1.0f};
    constexpr nori::math::sphere miss_s{{3.5f, 1.0f, 1.0f}, 1.0f};
    EXPECT_TRUE(nori::math::intersects(box3, overlap_s));
    EXPECT_TRUE(nori::math::intersects(overlap_s, box3));
    EXPECT_FALSE(nori::math::intersects(box3, miss_s));
    EXPECT_FALSE(nori::math::intersects(miss_s, box3));

    constexpr nori::math::segment2 seg{{-2.0f, 1.0f}, {6.0f, 1.0f}};
    EXPECT_TRUE(nori::math::intersects(seg, overlap_c));
    EXPECT_TRUE(nori::math::intersects(overlap_c, seg));
    EXPECT_FALSE(nori::math::intersects(seg, nori::math::circle{{2.0f, 3.0f}, 1.5f}));

    EXPECT_TRUE(nori::math::intersects(seg, box2));
    EXPECT_TRUE(nori::math::intersects(box2, seg));
    EXPECT_TRUE(nori::math::intersects(nori::math::segment2{{1.0f, 1.0f}, {2.0f, 2.0f}}, box2));
    EXPECT_TRUE(nori::math::intersects(nori::math::segment2{{2.0f, 2.0f}, {2.0f, 2.0f}}, box2));
    EXPECT_FALSE(nori::math::intersects(nori::math::segment2{{-1.0f, 5.0f}, {5.0f, 5.0f}}, box2));

    constexpr nori::math::aabb2 vertical{{2.0f, 1.0f}, {2.0f, 4.0f}};
    EXPECT_TRUE(nori::math::intersects(nori::math::segment2{{2.0f, 2.0f}, {2.0f, 2.0f}}, vertical));
}

TEST(intersection_test, round_shapes_distinguish_touching_from_a_small_gap)
{
    constexpr nori::math::circle disk{{}, 1.0f};
    constexpr nori::math::circle touching_disk{{2.0f, 0.0f}, 1.0f};
    constexpr nori::math::circle separated_disk{{2.0f, 0.0001f}, 1.0f};
    static_assert(nori::math::intersects(disk, touching_disk));
    EXPECT_FALSE(nori::math::intersects(disk, separated_disk));
    EXPECT_FALSE(nori::math::contains(disk, {1.0f, 0.0001f}));

    constexpr nori::math::sphere ball{{}, 1.0f};
    constexpr nori::math::sphere separated_ball{{2.0f, 0.0f, 0.0001f}, 1.0f};
    constexpr nori::math::aabb3 box{{}, {1.0f, 1.0f, 0.0f}};
    constexpr nori::math::obb3 oriented_box{{0.5f, 0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, nori::math::quat::identity};
    EXPECT_FALSE(nori::math::intersects(ball, separated_ball));
    EXPECT_FALSE(nori::math::intersects(box, separated_ball));
    EXPECT_FALSE(nori::math::intersects(oriented_box, separated_ball));
}

TEST(intersection_test, round_overlap_does_not_overflow_at_large_coordinates)
{
    constexpr nori::math::circle disk{{}, 1.0e20f};
    constexpr nori::math::circle separated_disk{{3.0e20f, 0.0f}, 1.0e20f};
    constexpr nori::math::sphere ball{{}, 1.0e20f};
    constexpr nori::math::sphere separated_ball{{3.0e20f, 0.0f, 0.0f}, 1.0e20f};
    EXPECT_FALSE(nori::math::intersects(disk, separated_disk));
    EXPECT_FALSE(nori::math::intersects(ball, separated_ball));
}

TEST(intersection_test, closest_point_and_distance_match_expected_geometry)
{
    constexpr nori::math::aabb2 box2{{0.0f, 0.0f}, {4.0f, 2.0f}};
    nori::math::test::expect_vec2_near(nori::math::closest_point(box2, {6.0f, -1.0f}), {4.0f, 0.0f});
    nori::math::test::expect_vec2_near(nori::math::closest_point(box2, {2.0f, 1.0f}), {2.0f, 1.0f});
    EXPECT_NEAR(nori::math::distance(box2, {7.0f, 6.0f}), 5.0f, nori::math::test::tolerance);
    EXPECT_FLOAT_EQ(nori::math::distance(box2, {2.0f, 1.0f}), 0.0f);

    constexpr nori::math::aabb3 box3{{0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}};
    nori::math::test::expect_vector_near(nori::math::closest_point(box3, {-2.0f, 1.0f, 5.0f}), {0.0f, 1.0f, 2.0f});
    EXPECT_NEAR(nori::math::distance(box3, {5.0f, 6.0f, 2.0f}), 5.0f, nori::math::test::tolerance);

    constexpr nori::math::segment2 seg{{0.0f, 0.0f}, {4.0f, 0.0f}};
    nori::math::test::expect_vec2_near(nori::math::closest_point(seg, {-2.0f, 3.0f}), {0.0f, 0.0f});
    nori::math::test::expect_vec2_near(nori::math::closest_point(seg, {2.0f, 3.0f}), {2.0f, 0.0f});
    nori::math::test::expect_vec2_near(nori::math::closest_point(seg, {7.0f, 4.0f}), {4.0f, 0.0f});
    EXPECT_NEAR(nori::math::distance(seg, {7.0f, 4.0f}), 5.0f, nori::math::test::tolerance);

    constexpr nori::math::segment2 zero_seg{{2.0f, 3.0f}, {2.0f, 3.0f}};
    nori::math::test::expect_vec2_near(nori::math::closest_point(zero_seg, {5.0f, 7.0f}), {2.0f, 3.0f});

    EXPECT_FLOAT_EQ(nori::math::distance(nori::math::circle{{0.0f, 0.0f}, 3.0f}, {1.0f, 1.0f}), 0.0f);
    EXPECT_NEAR(nori::math::distance(nori::math::circle{{0.0f, 0.0f}, 2.0f}, {5.0f, 4.0f}), 4.403124f, 0.001f);
    EXPECT_FLOAT_EQ(nori::math::distance(nori::math::sphere{{0.0f, 0.0f, 0.0f}, 2.0f}, {0.0f, 5.0f, 0.0f}), 3.0f);

    // Unnormalized plane: y = 3 -> 2*y - 6 = 0
    constexpr nori::math::plane p{{0.0f, 2.0f, 0.0f}, -6.0f};
    nori::math::test::expect_vector_near(nori::math::closest_point(p, {4.0f, 10.0f, -2.0f}), {4.0f, 3.0f, -2.0f});
    EXPECT_NEAR(nori::math::distance(p, {4.0f, 10.0f, -2.0f}), 7.0f, nori::math::test::tolerance);
    EXPECT_NEAR(nori::math::distance(p, {4.0f, -1.0f, -2.0f}), 4.0f, nori::math::test::tolerance);
}

TEST(intersection_test, raycast_2d_handles_hits_misses_limits_and_edge_cases)
{
    constexpr nori::math::aabb2 box{{2.0f, -1.0f}, {6.0f, 3.0f}};

    // World distance with an unnormalized ray direction
    const std::optional<nori::math::ray_hit2> box_hit{nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {5.0f, 0.0f}}, box)};
    ASSERT_TRUE(box_hit.has_value());
    EXPECT_NEAR(box_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(box_hit->point, {2.0f, 1.0f});
    nori::math::test::expect_vec2_near(box_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {1.0f, 0.0f}}, box, 1.5f).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {-1.0f, 0.0f}}, box).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {0.0f, 0.0f}}, box).has_value());

    const std::optional<nori::math::ray_hit2> inside_box_hit{nori::math::raycast(nori::math::ray2{{3.0f, 1.0f}, {1.0f, 0.0f}}, box)};
    ASSERT_TRUE(inside_box_hit.has_value());
    EXPECT_FLOAT_EQ(inside_box_hit->distance, 0.0f);
    nori::math::test::expect_vec2_near(inside_box_hit->point, {3.0f, 1.0f});
    nori::math::test::expect_vec2_near(inside_box_hit->normal, {-1.0f, 0.0f});

    constexpr nori::math::circle circle{{5.0f, 0.0f}, 2.0f};
    const std::optional<nori::math::ray_hit2> circle_hit{nori::math::raycast(nori::math::ray2{{0.0f, 0.0f}, {1.0f, 0.0f}}, circle)};
    ASSERT_TRUE(circle_hit.has_value());
    EXPECT_NEAR(circle_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(circle_hit->point, {3.0f, 0.0f});
    nori::math::test::expect_vec2_near(circle_hit->normal, {-1.0f, 0.0f});

    const std::optional<nori::math::ray_hit2> inside_circle_hit{nori::math::raycast(nori::math::ray2{{4.0f, 0.0f}, {1.0f, 0.0f}}, circle)};
    ASSERT_TRUE(inside_circle_hit.has_value());
    EXPECT_FLOAT_EQ(inside_circle_hit->distance, 0.0f);
    nori::math::test::expect_vec2_near(inside_circle_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 3.0f}, {1.0f, 0.0f}}, circle).has_value());

    constexpr nori::math::segment2 seg{{3.0f, -2.0f}, {3.0f, 2.0f}};
    const std::optional<nori::math::ray_hit2> seg_hit{nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {2.0f, 0.0f}}, seg)};
    ASSERT_TRUE(seg_hit.has_value());
    EXPECT_NEAR(seg_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(seg_hit->point, {3.0f, 1.0f});
    nori::math::test::expect_vec2_near(seg_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 3.0f}, {1.0f, 0.0f}}, seg).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {0.0f, 1.0f}}, seg).has_value()); // parallel non-collinear
    const std::optional<nori::math::ray_hit2> collinear_hit{nori::math::raycast(nori::math::ray2{{3.0f, -5.0f}, {0.0f, 1.0f}}, seg)};
    ASSERT_TRUE(collinear_hit.has_value());
    EXPECT_NEAR(collinear_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(collinear_hit->point, {3.0f, -2.0f});
}

TEST(intersection_test, raycast_3d_handles_aabb_sphere_and_plane)
{
    constexpr nori::math::aabb3 box{{2.0f, -1.0f, -1.0f}, {4.0f, 1.0f, 1.0f}};
    const std::optional<nori::math::ray_hit3> box_hit{nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}}, box)};
    ASSERT_TRUE(box_hit.has_value());
    EXPECT_NEAR(box_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(box_hit->point, {2.0f, 0.0f, 0.0f});
    nori::math::test::expect_vector_near(box_hit->normal, {-1.0f, 0.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 2.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}, box).has_value());

    constexpr nori::math::sphere sphere{{0.0f, 0.0f, 6.0f}, 2.0f};
    const std::optional<nori::math::ray_hit3> sphere_hit{nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}, sphere)};
    ASSERT_TRUE(sphere_hit.has_value());
    EXPECT_NEAR(sphere_hit->distance, 4.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(sphere_hit->point, {0.0f, 0.0f, 4.0f});
    nori::math::test::expect_vector_near(sphere_hit->normal, {0.0f, 0.0f, -1.0f});
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}, sphere, 3.5f).has_value());

    // Plane y = 2 -> normal (0, 2, 0), d = -4 (unnormalized)
    constexpr nori::math::plane ground{{0.0f, 2.0f, 0.0f}, -4.0f};
    const std::optional<nori::math::ray_hit3> plane_hit{nori::math::raycast(nori::math::ray3{{1.0f, 7.0f, -3.0f}, {0.0f, -1.0f, 0.0f}}, ground)};
    ASSERT_TRUE(plane_hit.has_value());
    EXPECT_NEAR(plane_hit->distance, 5.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(plane_hit->point, {1.0f, 2.0f, -3.0f});
    nori::math::test::expect_vector_near(plane_hit->normal, {0.0f, 1.0f, 0.0f});

    // Normal oriented toward the incoming ray
    const std::optional<nori::math::ray_hit3> underside_hit{nori::math::raycast(nori::math::ray3{{1.0f, 0.0f, -3.0f}, {0.0f, 1.0f, 0.0f}}, ground)};
    ASSERT_TRUE(underside_hit.has_value());
    EXPECT_NEAR(underside_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(underside_hit->normal, {0.0f, -1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 5.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}, ground).has_value());
}

template <typename Lhs, typename Rhs>
void expect_intersection(const Lhs& lhs, const Rhs& rhs, bool expected)
{
    EXPECT_EQ(nori::math::intersects(lhs, rhs), expected);
    EXPECT_EQ(nori::math::intersects(rhs, lhs), expected);
}

TEST(intersection_test, segment3_clamps_projection_and_limits_intersections_to_endpoints)
{
    constexpr nori::math::segment3 seg{{0.0f, 1.0f, -2.0f}, {0.0f, 1.0f, 2.0f}};
    constexpr nori::math::segment3 point{seg.end, seg.end};
    static_assert(nori::math::closest_point(seg, {1.0f, 2.0f, 0.0f}) == nori::math::vec3{0.0f, 1.0f, 0.0f});
    static_assert(nori::math::closest_point(point, {}) == seg.end);
    static_assert(nori::math::distance_squared(seg, {0.0f, 1.0f, 5.0f}) == 9.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(seg, {0.0f, 1.0f, -4.0f}), 2.0f);
    expect_intersection(seg, nori::math::sphere{{0.0f, 1.0f, 3.0f}, 1.0f}, true);
    expect_intersection(seg, nori::math::sphere{{2.0f, 1.0f, 0.0f}, 1.0f}, false);
    expect_intersection(seg, nori::math::aabb3{{-1.0f, 1.0f, 0.0f}, {1.0f, 2.0f, 1.0f}}, true);
    expect_intersection(seg, nori::math::aabb3{{-1.0f, 1.0f, 3.0f}, {1.0f, 2.0f, 4.0f}}, false);
    expect_intersection(point, nori::math::aabb3{seg.end, seg.end}, true);
}

TEST(intersection_test, capsule_point_queries_include_the_interior_and_round_ends)
{
    constexpr nori::math::capsule2 cap2{{{1.0f, 0.0f}, {1.0f, 4.0f}}, 2.0f};
    EXPECT_TRUE(nori::math::contains(cap2, {1.0f, -2.0f}));
    EXPECT_FALSE(nori::math::contains(cap2, {3.0f, -1.0f}));
    EXPECT_EQ(nori::math::closest_point(cap2, {2.0f, 2.0f}), (nori::math::vec2{2.0f, 2.0f}));
    EXPECT_EQ(nori::math::closest_point(cap2, {5.0f, 2.0f}), (nori::math::vec2{3.0f, 2.0f}));
    EXPECT_FLOAT_EQ(nori::math::distance_squared(cap2, {5.0f, 2.0f}), 4.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(cap2, {1.0f, 3.0f}), 0.0f);

    constexpr nori::math::capsule3 cap3{{{1.0f, 2.0f, 3.0f}, {1.0f, 2.0f, 3.0f}}, 1.0f};
    EXPECT_TRUE(nori::math::contains(cap3, {1.0f, 2.0f, 4.0f}));
    EXPECT_EQ(nori::math::closest_point(cap3, cap3.axis.start), cap3.axis.start);
    EXPECT_EQ(nori::math::closest_point(cap3, {1.0f, 2.0f, 6.0f}), (nori::math::vec3{1.0f, 2.0f, 4.0f}));
    EXPECT_FLOAT_EQ(nori::math::distance_squared(cap3, {1.0f, 2.0f, 6.0f}), 4.0f);
}

TEST(intersection_test, capsule_intersections_use_nearest_points_on_both_axes)
{
    constexpr nori::math::capsule2 cap2{{{-2.0f, 0.0f}, {2.0f, 0.0f}}, 0.5f};
    expect_intersection(cap2, nori::math::circle{{3.0f, 0.0f}, 0.5f}, true);
    expect_intersection(cap2, nori::math::segment2{{0.0f, -2.0f}, {0.0f, 2.0f}}, true);
    expect_intersection(cap2, nori::math::capsule2{{{1.0f, 1.0f}, {-1.0f, 1.0f}}, 0.5f}, true);
    expect_intersection(cap2, nori::math::capsule2{{{4.0f, 0.0f}, {4.0f, 0.0f}}, 0.5f}, false);

    constexpr nori::math::capsule3 cap3{{{-2.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f}}, 0.5f};
    constexpr nori::math::segment3 skew{{0.0f, -2.0f, 1.0f}, {0.0f, 2.0f, 1.0f}};
    expect_intersection(cap3, skew, false);
    expect_intersection(cap3, nori::math::capsule3{skew, 0.5f}, true);
    expect_intersection(cap3, nori::math::capsule3{skew, 0.49f}, false);
    expect_intersection(cap3, nori::math::sphere{{0.0f, 0.0f, 1.0f}, 0.5f}, true);
}

TEST(intersection_test, capsule_box_intersections_distinguish_corner_misses_and_interior_minima)
{
    constexpr nori::math::aabb2 box2{{0.0f, 0.0f}, {1.0f, 1.0f}};
    expect_intersection(nori::math::capsule2{{{1.8f, 1.8f}, {2.0f, 2.0f}}, 1.0f}, box2, false);
    expect_intersection(nori::math::capsule2{{{-2.0f, 2.0f}, {3.0f, 2.0f}}, 1.0f}, box2, true);
    expect_intersection(nori::math::capsule2{{{-2.0f, 0.0f}, {3.0f, 0.0f}}, 0.0f}, box2, true);

    constexpr nori::math::aabb3 box3{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
    constexpr nori::math::segment3 axis{{0.0f, 3.0f, 2.0f}, {3.0f, 0.0f, 2.0f}};
    expect_intersection(nori::math::capsule3{axis, 1.23f}, box3, true);
    expect_intersection(nori::math::capsule3{axis, 1.22f}, box3, false);
    expect_intersection(nori::math::capsule3{{axis.end, axis.start}, 1.22f}, box3, false);
}

TEST(intersection_test, capsule_overlap_preserves_small_gaps_through_projection)
{
    constexpr nori::math::capsule3 cap{{{2.0f, 0.0001f, -2.0f}, {2.0f, 0.0001f, 2.0f}}, 1.0f};
    constexpr nori::math::capsule3 other{{{0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f}}, 1.0f};
    constexpr nori::math::sphere ball{{}, 1.0f};
    constexpr nori::math::aabb3 box{{0.0f, -1.0f, -1.0f}, {1.0f, 0.0f, 1.0f}};
    constexpr nori::math::obb3 oriented_box{{0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 1.0f}, nori::math::quat::identity};
    expect_intersection(cap, other, false);
    expect_intersection(cap, ball, false);
    expect_intersection(cap, box, false);
    expect_intersection(cap, oriented_box, false);
}

TEST(intersection_test, oriented_box_overlap_preserves_aabb_faces_at_large_coordinates)
{
    constexpr nori::math::aabb2 box2{{16777216.0f, 0.0f}, {16777218.0f, 2.0f}};
    constexpr nori::math::obb2 point2{{16777218.0f, 1.0f}, {}, 0.0f};
    expect_intersection(box2, point2, true);

    constexpr nori::math::aabb3 box3{{16777216.0f, 0.0f, 0.0f}, {16777218.0f, 2.0f, 2.0f}};
    constexpr nori::math::obb3 point3{{16777218.0f, 1.0f, 1.0f}, {}, nori::math::quat::identity};
    expect_intersection(box3, point3, true);
}

TEST(intersection_test, rotated_boxes_use_local_extents_and_return_world_points)
{
    const nori::math::obb2 box2{{3.0f, 1.0f}, {2.0f, 0.5f}, std::numbers::pi_v<float> / 2.0f};
    EXPECT_TRUE(nori::math::contains(box2, {3.0f, 2.0f}));
    EXPECT_FALSE(nori::math::contains(box2, {4.0f, 1.0f}));
    EXPECT_EQ(nori::math::closest_point(box2, {3.0f, 2.0f}), (nori::math::vec2{3.0f, 2.0f}));
    nori::math::test::expect_vec2_near(nori::math::closest_point(box2, {5.0f, 1.0f}), {3.5f, 1.0f});
    EXPECT_NEAR(nori::math::distance(box2, {5.0f, 1.0f}), 1.5f, nori::math::test::tolerance);
    const nori::math::obb3 box3{{2.0f, 3.0f, 4.0f}, {2.0f, 1.0f, 0.5f}, nori::math::quat{{0.0f, 1.0f, 0.0f}, std::numbers::pi_v<float> / 2.0f}};
    EXPECT_TRUE(nori::math::contains(box3, {2.0f, 3.0f, 5.0f}));
    nori::math::test::expect_vector_near(nori::math::closest_point(box3, {4.0f, 3.0f, 4.0f}), {2.5f, 3.0f, 4.0f});
    EXPECT_NEAR(nori::math::distance_squared(box3, {4.0f, 3.0f, 4.0f}), 2.25f, nori::math::test::tolerance);
    EXPECT_FLOAT_EQ(nori::math::distance(box3, box3.center), 0.0f);
}

TEST(intersection_test, rotated_boxes_reject_overlapping_bounds_outside_the_actual_shape)
{
    const nori::math::obb2 box2{{}, {3.0f, 0.25f}, std::numbers::pi_v<float> / 4.0f};
    const nori::math::obb2 parallel{{0.0f, 1.0f}, box2.extents, box2.rotation + 0.00001f};
    EXPECT_TRUE(nori::math::intersects(nori::math::bounds(box2), nori::math::bounds(parallel)));
    expect_intersection(box2, parallel, false);
    expect_intersection(box2, nori::math::obb2{{}, box2.extents, -box2.rotation}, true);
    expect_intersection(box2, nori::math::circle{{1.0f, 1.0f}, 0.1f}, true);
    expect_intersection(box2, nori::math::aabb2{{-2.0f, 1.0f}, {-1.0f, 2.0f}}, false);
    constexpr nori::math::segment2 seg2{{-2.0f, 2.0f}, {-1.0f, 1.0f}};
    expect_intersection(box2, seg2, false);
    expect_intersection(box2, nori::math::capsule2{seg2, 1.2f}, true);

    constexpr nori::math::obb3 box3{{}, {2.0f, 0.5f, 0.5f}, nori::math::quat::identity};
    const nori::math::obb3 skew{{0.0f, 0.25f, 2.0f}, box3.extents, nori::math::normalize(nori::math::quat{1.0f, 1.0f, 0.0f, 1.0f})};
    expect_intersection(box3, skew, false);
    expect_intersection(skew, nori::math::bounds(box3), false);
    expect_intersection(box3, nori::math::obb3{{4.0f, 0.0f, 0.0f}, box3.extents, box3.rotation}, true);
    expect_intersection(skew, nori::math::sphere{skew.center, 0.1f}, true);
    constexpr nori::math::segment3 seg3{{-3.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}};
    expect_intersection(skew, seg3, false);
    expect_intersection(skew, nori::math::capsule3{seg3, 0.25f}, false);
    expect_intersection(skew, nori::math::capsule3{seg3, 2.0f}, true);
}

TEST(intersection_test, flat_boxes_keep_aabb_containment_rules_and_invalid_shapes_are_rejected)
{
    constexpr nori::math::obb2 flat2{{}, {0.0f, 1.0f}, 0.0f};
    constexpr nori::math::obb3 flat3{{}, {0.0f, 1.0f, 1.0f}, nori::math::quat::identity};
    EXPECT_FALSE(nori::math::contains(flat2, {}));
    EXPECT_TRUE(nori::math::contains(flat3, {}));
    expect_intersection(flat2, nori::math::segment2{}, true);
    expect_intersection(flat3, nori::math::segment3{}, true);

    constexpr nori::math::obb2 invalid{{}, {-1.0f, 1.0f}, 0.0f};
    constexpr nori::math::capsule2 cap{{}, -1.0f};
    constexpr nori::math::ray2 ray{{}, {1.0f, 0.0f}};
    EXPECT_FALSE(nori::math::contains(invalid, {}));
    EXPECT_FALSE(nori::math::contains(cap, {}));
    expect_intersection(invalid, flat2, false);
    expect_intersection(cap, flat2, false);
    EXPECT_FALSE(nori::math::raycast(ray, invalid));
    EXPECT_FALSE(nori::math::raycast(ray, cap));
}

TEST(intersection_test, raycast_rotated_boxes_reports_world_distance_and_normal)
{
    const nori::math::obb2 box2{{3.0f, 0.0f}, {2.0f, 1.0f}, std::numbers::pi_v<float> / 2.0f};
    constexpr nori::math::ray2 ray2{{}, {5.0f, 0.0f}};
    const std::optional<nori::math::ray_hit2> hit2{nori::math::raycast(ray2, box2, 2.0f)};
    ASSERT_TRUE(hit2);
    EXPECT_FLOAT_EQ(hit2->distance, 2.0f);
    nori::math::test::expect_vec2_near(hit2->point, {2.0f, 0.0f});
    nori::math::test::expect_vec2_near(hit2->normal, {-1.0f, 0.0f});
    EXPECT_FALSE(nori::math::raycast(ray2, box2, 1.99f));

    const nori::math::obb3 box3{{}, {1.0f, 2.0f, 3.0f}, nori::math::quat{{0.0f, 0.0f, 1.0f}, std::numbers::pi_v<float> / 4.0f}};
    const std::optional<nori::math::ray_hit3> hit3{nori::math::raycast(nori::math::ray3{{3.0f, 3.0f, 0.0f}, {-2.0f, -2.0f, 0.0f}}, box3)};
    ASSERT_TRUE(hit3);
    const float component{std::numbers::sqrt2_v<float> / 2.0f};
    nori::math::test::expect_vector_near(hit3->point, {component, component, 0.0f});
    nori::math::test::expect_vector_near(hit3->normal, {component, component, 0.0f});
    const std::optional<nori::math::ray_hit3> inside{nori::math::raycast(nori::math::ray3{{}, {2.0f, 0.0f, 0.0f}}, box3)};
    ASSERT_TRUE(inside);
    EXPECT_FLOAT_EQ(inside->distance, 0.0f);
    nori::math::test::expect_vector_near(inside->normal, {-1.0f, 0.0f, 0.0f});
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{}, box3));
}

TEST(intersection_test, raycast_capsules_checks_sides_ends_tangents_and_distance_limits)
{
    constexpr nori::math::capsule2 cap2{{{3.0f, -2.0f}, {3.0f, 2.0f}}, 1.0f};
    constexpr nori::math::ray2 ray2{{}, {5.0f, 0.0f}};
    const std::optional<nori::math::ray_hit2> side{nori::math::raycast(ray2, cap2, 2.0f)};
    ASSERT_TRUE(side);
    EXPECT_FLOAT_EQ(side->distance, 2.0f);
    nori::math::test::expect_vec2_near(side->normal, {-1.0f, 0.0f});
    EXPECT_FALSE(nori::math::raycast(ray2, cap2, 1.99f));
    EXPECT_FALSE(nori::math::raycast(ray2, cap2, std::numeric_limits<float>::quiet_NaN()));
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{}, cap2));
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 3.1f}, ray2.direction}, cap2));

    constexpr nori::math::capsule3 cap3{{{3.0f, -1.0f, 0.0f}, {3.0f, 1.0f, 0.0f}}, 1.0f};
    const std::optional<nori::math::ray_hit3> end{nori::math::raycast(nori::math::ray3{{3.0f, 5.0f, 0.0f}, {0.0f, -2.0f, 0.0f}}, cap3)};
    ASSERT_TRUE(end);
    EXPECT_FLOAT_EQ(end->distance, 3.0f);
    nori::math::test::expect_vector_near(end->point, {3.0f, 2.0f, 0.0f});
    nori::math::test::expect_vector_near(end->normal, {0.0f, 1.0f, 0.0f});
    const std::optional<nori::math::ray_hit3> tangent{nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}}, cap3)};
    ASSERT_TRUE(tangent);
    EXPECT_FLOAT_EQ(tangent->distance, 3.0f);
    nori::math::test::expect_vector_near(tangent->normal, {0.0f, 0.0f, 1.0f});
}

TEST(intersection_test, raycast_capsules_handles_inside_starts_and_degenerate_axes)
{
    constexpr nori::math::ray2 ray2{{}, {1.0f, 0.0f}};
    constexpr nori::math::segment2 axis2{{0.0f, -1.0f}, {0.0f, 1.0f}};
    const std::optional<nori::math::ray_hit2> inside{nori::math::raycast(ray2, nori::math::capsule2{axis2, 1.0f}, 0.0f)};
    ASSERT_TRUE(inside);
    EXPECT_FLOAT_EQ(inside->distance, 0.0f);
    nori::math::test::expect_vec2_near(inside->normal, {-1.0f, 0.0f});
    EXPECT_EQ(nori::math::raycast(ray2, nori::math::capsule2{axis2, 0.0f}), nori::math::raycast(ray2, axis2));

    constexpr nori::math::ray3 ray3{{}, {2.0f, 0.0f, 0.0f}};
    constexpr nori::math::vec3 center{3.0f, 0.0f, 0.0f};
    EXPECT_EQ(nori::math::raycast(ray3, nori::math::capsule3{{center, center}, 1.0f}), nori::math::raycast(ray3, nori::math::sphere{center, 1.0f}));
    constexpr nori::math::capsule3 thin{{{3.0f, -1.0f, 0.0f}, {3.0f, 1.0f, 0.0f}}, 0.0f};
    const std::optional<nori::math::ray_hit3> hit{nori::math::raycast(ray3, thin)};
    ASSERT_TRUE(hit);
    EXPECT_FLOAT_EQ(hit->distance, 3.0f);
    nori::math::test::expect_vector_near(hit->normal, {-1.0f, 0.0f, 0.0f});
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 1.0f}, ray3.direction}, thin));
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{-1000.0f, -1.0f, 0.01f}, ray3.direction}, thin));
    const std::optional<nori::math::ray_hit3> collinear{nori::math::raycast(ray3, nori::math::capsule3{{center, {2.0f, 0.0f, 0.0f}}, 0.0f})};
    ASSERT_TRUE(collinear);
    EXPECT_FLOAT_EQ(collinear->distance, 2.0f);
}

TEST(intersection_test, raycast_capsule_distinguishes_a_nearly_parallel_hit_from_a_distant_miss)
{
    constexpr nori::math::capsule3 cap{{{0.0f, 0.0f, 0.0f}, {0.0f, 2000.0f, 0.0f}}, 1.0f};
    const std::optional<nori::math::ray_hit3> hit{nori::math::raycast(nori::math::ray3{{2.0f, 0.0f, 0.0f}, {-0.001f, 1.0f, 0.0f}}, cap)};
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->distance, 1000.0f, 0.001f);
    nori::math::test::expect_vector_near(hit->normal, {1.0f, 0.0f, 0.0f});
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{1.01f, -1000.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}, cap));
}

TEST(intersection_test, distant_round_shapes_distinguish_tangents_from_near_misses)
{
    constexpr nori::math::circle disk{{}, 1.0f};
    constexpr nori::math::sphere ball{{}, 1.0f};
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{-1000.0f, 1.01f}, {1.0f, 0.0f}}, disk));
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{-1000.0f, 0.0f, 1.01f}, {1.0f, 0.0f, 0.0f}}, ball));
    EXPECT_TRUE(nori::math::raycast(nori::math::ray2{{-1000.0f, 1.0f}, {1.0f, 0.0f}}, disk));
    EXPECT_TRUE(nori::math::raycast(nori::math::ray3{{-1000.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}}, ball));
}
} // namespace
