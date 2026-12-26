#include <limits>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(curve_test, quadratic_bezier_uses_one_control_point)
{
    constexpr nori::math::vec2 start{0, 0};
    constexpr nori::math::vec2 control{2, 4};
    constexpr nori::math::vec2 end{4, 0};
    static_assert(nori::math::bezier(start, control, end, 0.0f) == start);
    static_assert(nori::math::bezier(start, control, end, 0.5f) == nori::math::vec2{2, 2});
    static_assert(nori::math::bezier(start, control, end, 1.0f) == end);
    static_assert(nori::math::bezier(nori::math::vec3{0, 0, 2}, {2, 4, 6}, {4, 0, -2}, 0.25f) == nori::math::vec3{1, 1.5f, 3.25f});
}

TEST(curve_test, cubic_bezier_uses_both_control_points_in_order)
{
    constexpr nori::math::vec3 start{0, 0, 0};
    constexpr nori::math::vec3 control0{0, 4, 8};
    constexpr nori::math::vec3 control1{4, 4, -8};
    constexpr nori::math::vec3 end{4, 0, 0};
    static_assert(nori::math::bezier(start, control0, control1, end, 0.0f) == start);
    static_assert(nori::math::bezier(start, control0, control1, end, 0.25f) == nori::math::vec3{0.625f, 2.25f, 2.25f});
    static_assert(nori::math::bezier(start, control0, control1, end, 1.0f) == end);
    static_assert(nori::math::bezier(nori::math::vec2{0, 0}, {0, 4}, {4, 4}, {4, 0}, 0.5f) == nori::math::vec2{2, 3});
}

TEST(curve_test, hermite_interpolates_endpoints_with_supplied_tangents)
{
    constexpr nori::math::vec2 start{1, 2};
    constexpr nori::math::vec2 end{5, 2};
    constexpr nori::math::vec2 tangent0{0, 8};
    constexpr nori::math::vec2 tangent1{0, -4};
    static_assert(nori::math::hermite(start, tangent0, end, tangent1, 0.0f) == start);
    static_assert(nori::math::hermite(start, tangent0, end, tangent1, 0.5f) == nori::math::vec2{3, 3.5f});
    static_assert(nori::math::hermite(start, tangent0, end, tangent1, 1.0f) == end);
}

TEST(curve_test, hermite_matches_cubic_bezier_for_equivalent_tangents)
{
    constexpr nori::math::vec3 start{1, 2, -3};
    constexpr nori::math::vec3 control0{2, -3, 4};
    constexpr nori::math::vec3 control1{6, 7, 2};
    constexpr nori::math::vec3 end{5, 0, 1};
    constexpr nori::math::vec3 tangent0{3.0f * (control0 - start)};
    constexpr nori::math::vec3 tangent1{3.0f * (end - control1)};
    for (const float t : {0.0f, 0.2f, 0.5f, 0.8f, 1.0f})
    {
        nori::math::test::expect_vector_near(nori::math::hermite(start, tangent0, end, tangent1, t), nori::math::bezier(start, control0, control1, end, t));
    }
}

TEST(curve_test, catmull_rom_interpolates_the_middle_pair_with_uniform_spacing)
{
    constexpr nori::math::vec3 previous{-2, 0, 2};
    constexpr nori::math::vec3 start{0, 2, 2};
    constexpr nori::math::vec3 end{4, 2, 6};
    constexpr nori::math::vec3 next{6, 0, 10};
    static_assert(nori::math::catmull_rom(previous, start, end, next, 0.0f) == start);
    static_assert(nori::math::catmull_rom(previous, start, end, next, 0.25f) == nori::math::vec3{0.90625f, 2.1875f, 2.71875f});
    static_assert(nori::math::catmull_rom(previous, start, end, next, 1.0f) == end);
    static_assert(nori::math::catmull_rom(nori::math::vec2{0, 0}, {2, 2}, {4, 2}, {6, 0}, 0.5f) == nori::math::vec2{3, 2.25f});
}

TEST(curve_test, repeated_points_and_large_opposite_coordinates_remain_finite)
{
    constexpr float largest{std::numeric_limits<float>::max()};
    constexpr nori::math::vec2 start{-largest, 1};
    constexpr nori::math::vec2 end{largest, 1};
    EXPECT_EQ(nori::math::bezier(start, start, end, end, 0.5f), (nori::math::vec2{0, 1}));
    EXPECT_EQ(nori::math::catmull_rom(start, start, end, end, 0.5f), (nori::math::vec2{0, 1}));
    EXPECT_EQ(nori::math::catmull_rom(end, end, end, end, 0.3f), end);
}
} // namespace
