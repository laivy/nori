#include <limits>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(intersection_test, contains_for_boxes_circles_and_spheres)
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

TEST(intersection_test, closest_point_and_distance_calculations)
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
    const auto box_hit{nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {5.0f, 0.0f}}, box)};
    ASSERT_TRUE(box_hit.has_value());
    EXPECT_NEAR(box_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(box_hit->point, {2.0f, 1.0f});
    nori::math::test::expect_vec2_near(box_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {1.0f, 0.0f}}, box, 1.5f).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {-1.0f, 0.0f}}, box).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {0.0f, 0.0f}}, box).has_value());

    const auto inside_box_hit{nori::math::raycast(nori::math::ray2{{3.0f, 1.0f}, {1.0f, 0.0f}}, box)};
    ASSERT_TRUE(inside_box_hit.has_value());
    EXPECT_FLOAT_EQ(inside_box_hit->distance, 0.0f);
    nori::math::test::expect_vec2_near(inside_box_hit->point, {3.0f, 1.0f});
    nori::math::test::expect_vec2_near(inside_box_hit->normal, {-1.0f, 0.0f});

    constexpr nori::math::circle circle{{5.0f, 0.0f}, 2.0f};
    const auto circle_hit{nori::math::raycast(nori::math::ray2{{0.0f, 0.0f}, {1.0f, 0.0f}}, circle)};
    ASSERT_TRUE(circle_hit.has_value());
    EXPECT_NEAR(circle_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(circle_hit->point, {3.0f, 0.0f});
    nori::math::test::expect_vec2_near(circle_hit->normal, {-1.0f, 0.0f});

    const auto inside_circle_hit{nori::math::raycast(nori::math::ray2{{4.0f, 0.0f}, {1.0f, 0.0f}}, circle)};
    ASSERT_TRUE(inside_circle_hit.has_value());
    EXPECT_FLOAT_EQ(inside_circle_hit->distance, 0.0f);
    nori::math::test::expect_vec2_near(inside_circle_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 3.0f}, {1.0f, 0.0f}}, circle).has_value());

    constexpr nori::math::segment2 seg{{3.0f, -2.0f}, {3.0f, 2.0f}};
    const auto seg_hit{nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {2.0f, 0.0f}}, seg)};
    ASSERT_TRUE(seg_hit.has_value());
    EXPECT_NEAR(seg_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(seg_hit->point, {3.0f, 1.0f});
    nori::math::test::expect_vec2_near(seg_hit->normal, {-1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 3.0f}, {1.0f, 0.0f}}, seg).has_value());
    EXPECT_FALSE(nori::math::raycast(nori::math::ray2{{0.0f, 1.0f}, {0.0f, 1.0f}}, seg).has_value()); // parallel non-collinear
    const auto collinear_hit{nori::math::raycast(nori::math::ray2{{3.0f, -5.0f}, {0.0f, 1.0f}}, seg)};
    ASSERT_TRUE(collinear_hit.has_value());
    EXPECT_NEAR(collinear_hit->distance, 3.0f, nori::math::test::tolerance);
    nori::math::test::expect_vec2_near(collinear_hit->point, {3.0f, -2.0f});
}

TEST(intersection_test, raycast_3d_handles_aabb_sphere_and_plane)
{
    constexpr nori::math::aabb3 box{{2.0f, -1.0f, -1.0f}, {4.0f, 1.0f, 1.0f}};
    const auto box_hit{nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}}, box)};
    ASSERT_TRUE(box_hit.has_value());
    EXPECT_NEAR(box_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(box_hit->point, {2.0f, 0.0f, 0.0f});
    nori::math::test::expect_vector_near(box_hit->normal, {-1.0f, 0.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 2.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}, box).has_value());

    constexpr nori::math::sphere sphere{{0.0f, 0.0f, 6.0f}, 2.0f};
    const auto sphere_hit{nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}, sphere)};
    ASSERT_TRUE(sphere_hit.has_value());
    EXPECT_NEAR(sphere_hit->distance, 4.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(sphere_hit->point, {0.0f, 0.0f, 4.0f});
    nori::math::test::expect_vector_near(sphere_hit->normal, {0.0f, 0.0f, -1.0f});
    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}, sphere, 3.5f).has_value());

    // Plane y = 2 -> normal (0, 2, 0), d = -4 (unnormalized)
    constexpr nori::math::plane ground{{0.0f, 2.0f, 0.0f}, -4.0f};
    const auto plane_hit{nori::math::raycast(nori::math::ray3{{1.0f, 7.0f, -3.0f}, {0.0f, -1.0f, 0.0f}}, ground)};
    ASSERT_TRUE(plane_hit.has_value());
    EXPECT_NEAR(plane_hit->distance, 5.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(plane_hit->point, {1.0f, 2.0f, -3.0f});
    nori::math::test::expect_vector_near(plane_hit->normal, {0.0f, 1.0f, 0.0f});

    // Normal oriented toward the incoming ray
    const auto underside_hit{nori::math::raycast(nori::math::ray3{{1.0f, 0.0f, -3.0f}, {0.0f, 1.0f, 0.0f}}, ground)};
    ASSERT_TRUE(underside_hit.has_value());
    EXPECT_NEAR(underside_hit->distance, 2.0f, nori::math::test::tolerance);
    nori::math::test::expect_vector_near(underside_hit->normal, {0.0f, -1.0f, 0.0f});

    EXPECT_FALSE(nori::math::raycast(nori::math::ray3{{0.0f, 5.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}, ground).has_value());
}
} // namespace
