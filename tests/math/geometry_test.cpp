#include <algorithm>
#include <array>
#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(geometry_test, aabb_helpers_report_center_size_extents_and_expanded_bounds)
{
    constexpr nori::math::aabb2 box2{{-2.0f, 4.0f}, {6.0f, 10.0f}};
    static_assert(nori::math::is_valid(box2));
    static_assert(nori::math::center(box2) == nori::math::vec2{2.0f, 7.0f});
    static_assert(nori::math::size(box2) == nori::math::vec2{8.0f, 6.0f});
    static_assert(nori::math::extents(box2) == nori::math::vec2{4.0f, 3.0f});

    constexpr nori::math::aabb2 invalid2{{5.0f, 0.0f}, {1.0f, 2.0f}};
    static_assert(!nori::math::is_valid(invalid2));
    EXPECT_EQ(nori::math::merge(invalid2, box2), box2);
    EXPECT_EQ(nori::math::merge(box2, invalid2), box2);
    EXPECT_EQ(nori::math::expand(invalid2, {3.0f, -1.0f}), (nori::math::aabb2{{3.0f, -1.0f}, {3.0f, -1.0f}}));
    EXPECT_EQ(nori::math::expand(box2, {-4.0f, 12.0f}), (nori::math::aabb2{{-4.0f, 4.0f}, {6.0f, 12.0f}}));
    EXPECT_EQ(nori::math::inflate(box2, 1.5f), (nori::math::aabb2{{-3.5f, 2.5f}, {7.5f, 11.5f}}));

    constexpr nori::math::aabb3 box3{{-1.0f, -2.0f, 0.0f}, {3.0f, 6.0f, 4.0f}};
    static_assert(nori::math::is_valid(box3));
    static_assert(nori::math::center(box3) == nori::math::vec3{1.0f, 2.0f, 2.0f});
    static_assert(nori::math::size(box3) == nori::math::vec3{4.0f, 8.0f, 4.0f});
    static_assert(nori::math::extents(box3) == nori::math::vec3{2.0f, 4.0f, 2.0f});

    constexpr nori::math::aabb3 invalid3{{0.0f, 2.0f, 0.0f}, {1.0f, -1.0f, 2.0f}};
    static_assert(!nori::math::is_valid(invalid3));
    EXPECT_EQ(nori::math::merge(invalid3, box3), box3);
    EXPECT_EQ(nori::math::merge(box3, invalid3), box3);
    EXPECT_EQ(nori::math::merge(box3, {{2.0f, -5.0f, 1.0f}, {8.0f, 3.0f, 7.0f}}), (nori::math::aabb3{{-1.0f, -5.0f, 0.0f}, {8.0f, 6.0f, 7.0f}}));
    EXPECT_EQ(nori::math::expand(invalid3, {1.0f, 2.0f, 3.0f}), (nori::math::aabb3{{1.0f, 2.0f, 3.0f}, {1.0f, 2.0f, 3.0f}}));
    EXPECT_EQ(nori::math::expand(box3, {-3.0f, 1.0f, 9.0f}), (nori::math::aabb3{{-3.0f, -2.0f, 0.0f}, {3.0f, 6.0f, 9.0f}}));
    EXPECT_EQ(nori::math::inflate(box3, 0.5f), (nori::math::aabb3{{-1.5f, -2.5f, -0.5f}, {3.5f, 6.5f, 4.5f}}));
}

TEST(geometry_test, bounds_include_segment_endpoints_and_capsule_radii)
{
    constexpr nori::math::segment2 axis2{{3.0f, -2.0f}, {-1.0f, 4.0f}};
    constexpr nori::math::segment3 axis3{{0.0f, 4.0f, -2.0f}, {3.0f, 1.0f, -2.0f}};
    static_assert(nori::math::bounds(axis2) == nori::math::aabb2{{-1.0f, -2.0f}, {3.0f, 4.0f}});
    static_assert(nori::math::bounds(axis3) == nori::math::aabb3{{0.0f, 1.0f, -2.0f}, {3.0f, 4.0f, -2.0f}});
    EXPECT_EQ(nori::math::bounds(nori::math::capsule2{axis2, 0.5f}), (nori::math::aabb2{{-1.5f, -2.5f}, {3.5f, 4.5f}}));
    EXPECT_EQ(nori::math::bounds(nori::math::capsule3{axis3, 1.0f}), (nori::math::aabb3{{-1.0f, 0.0f, -3.0f}, {4.0f, 5.0f, -1.0f}}));
}

TEST(geometry_test, bounds_of_rotated_boxes_follow_world_axes)
{
    const nori::math::obb2 box2{{2.0f, 3.0f}, {4.0f, 1.0f}, std::numbers::pi_v<float> / 2.0f};
    const nori::math::aabb2 area2{nori::math::bounds(box2)};
    nori::math::test::expect_vec2_near(area2.min, {1.0f, -1.0f});
    nori::math::test::expect_vec2_near(area2.max, {3.0f, 7.0f});

    const nori::math::obb3 box3{{1.0f, -1.0f, 4.0f}, {2.0f, 1.0f, 3.0f}, nori::math::quat{{0.0f, 1.0f, 0.0f}, std::numbers::pi_v<float> / 4.0f}};
    const nori::math::aabb3 area3{nori::math::bounds(box3)};
    const float half{5.0f * std::numbers::sqrt2_v<float> * 0.5f};
    nori::math::test::expect_vector_near(area3.min, {1.0f - half, -2.0f, 4.0f - half});
    nori::math::test::expect_vector_near(area3.max, {1.0f + half, 0.0f, 4.0f + half});
}

TEST(geometry_test, point_at_computes_positions_along_rays)
{
    constexpr nori::math::ray2 r2{{1.0f, 2.0f}, {3.0f, -4.0f}};
    nori::math::test::expect_vec2_near(nori::math::point_at(r2, 2.5f), {8.5f, -8.0f});

    constexpr nori::math::ray3 r3{{1.0f, -1.0f, 2.0f}, {0.0f, 2.0f, -3.0f}};
    nori::math::test::expect_vector_near(nori::math::point_at(r3, 3.0f), {1.0f, 5.0f, -7.0f});
}

TEST(geometry_test, transform_aabb_matches_all_transformed_corners)
{
    const nori::math::aabb3 local{{-1.0f, -2.0f, -0.5f}, {3.0f, 1.0f, 2.5f}};
    const nori::math::transform pose{
        {4.0f, -3.0f, 7.0f},
        nori::math::quat{nori::math::normalize(nori::math::vec3{0.3f, -0.7f, 0.5f}), std::numbers::pi_v<float> * 0.25f},
        {2.0f, -1.5f, 0.5f}
    };
    const nori::math::mat4 matrix{nori::math::to_mat4(pose)};
    const nori::math::aabb3 actual{nori::math::transform_aabb(local, matrix)};

    const std::array<nori::math::vec3, 8> corners{{{local.min.x, local.min.y, local.min.z}, {local.max.x, local.min.y, local.min.z}, {local.min.x, local.max.y, local.min.z}, {local.max.x, local.max.y, local.min.z}, {local.min.x, local.min.y, local.max.z}, {local.max.x, local.min.y, local.max.z}, {local.min.x, local.max.y, local.max.z}, {local.max.x, local.max.y, local.max.z}}};

    nori::math::aabb3 expected{
        {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()},
        {-std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()}
    };
    for (const nori::math::vec3 corner : corners)
    {
        expected = nori::math::expand(expected, nori::math::transform_point(corner, matrix));
    }

    nori::math::test::expect_vector_near(actual.min, expected.min);
    nori::math::test::expect_vector_near(actual.max, expected.max);

    const nori::math::aabb3 invalid{{2.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
    EXPECT_EQ(nori::math::transform_aabb(invalid, matrix), invalid);
}

TEST(geometry_test, extract_frustum_handles_perspective_and_orthographic_projections)
{
    const nori::math::mat4 view{nori::math::look_at({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f})};

    const nori::math::mat4 proj{nori::math::perspective_fov(std::numbers::pi_v<float> * 0.5f, 1.0f, 1.0f, 10.0f)};
    const nori::math::frustum persp_frustum{nori::math::extract_frustum(view * proj)};

    EXPECT_TRUE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-0.5f, -0.5f, 4.5f}, {0.5f, 0.5f, 5.5f}}));
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-0.5f, -0.5f, 0.1f}, {0.5f, 0.5f, 0.9f}})); // near
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-0.5f, -0.5f, 10.1f}, {0.5f, 0.5f, 12.0f}})); // far
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-8.0f, -0.5f, 4.5f}, {-5.6f, 0.5f, 5.5f}})); // left
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{5.6f, -0.5f, 4.5f}, {8.0f, 0.5f, 5.5f}})); // right
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-0.5f, -8.0f, 4.5f}, {0.5f, -5.6f, 5.5f}})); // bottom
    EXPECT_FALSE(nori::math::intersects(persp_frustum, nori::math::aabb3{{-0.5f, 5.6f, 4.5f}, {0.5f, 8.0f, 5.5f}})); // top

    // Orthographic: width=10, height=6 -> [-5,5] x [-3,3] x [1, 20]
    const nori::math::mat4 ortho{nori::math::orthographic(10.0f, 6.0f, 1.0f, 20.0f)};
    const nori::math::frustum ortho_frustum{nori::math::extract_frustum(view * ortho)};

    EXPECT_TRUE(nori::math::intersects(ortho_frustum, nori::math::sphere{{0.0f, 0.0f, 10.0f}, 1.0f}));
    EXPECT_TRUE(nori::math::intersects(ortho_frustum, nori::math::sphere{{5.5f, 0.0f, 10.0f}, 0.6f})); // tangent right plane
    EXPECT_FALSE(nori::math::intersects(ortho_frustum, nori::math::sphere{{6.1f, 0.0f, 10.0f}, 0.9f})); // outside right
    EXPECT_FALSE(nori::math::intersects(ortho_frustum, nori::math::sphere{{0.0f, 0.0f, 21.5f}, 1.0f})); // outside far
    EXPECT_FALSE(nori::math::intersects(ortho_frustum, nori::math::sphere{{0.0f, 0.0f, 0.2f}, 0.5f})); // outside near
}
} // namespace
