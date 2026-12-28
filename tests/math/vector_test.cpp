#include <cstdint>
#include <limits>
#include <type_traits>

#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
template <typename V>
concept supports_float_scaling = requires(V value) { value * 0.5f; };

template <typename V>
concept supports_remainder = requires(V value) { value % value; };

TEST(vector_test, aliases_match_basic_vector_instantiations)
{
    static_assert(std::is_same_v<nori::math::vec2, nori::math::basic_vec<float, 2>>);
    static_assert(std::is_same_v<nori::math::dvec2, nori::math::basic_vec<double, 2>>);
    static_assert(std::is_same_v<nori::math::dvec3, nori::math::basic_vec<double, 3>>);
    static_assert(std::is_same_v<nori::math::dvec4, nori::math::basic_vec<double, 4>>);
    static_assert(std::is_same_v<nori::math::ivec3, nori::math::basic_vec<std::int32_t, 3>>);
    static_assert(std::is_same_v<nori::math::uvec4, nori::math::basic_vec<std::uint32_t, 4>>);
    static_assert(!supports_remainder<nori::math::vec2>);
    static_assert(!supports_remainder<nori::math::dvec3>);
    static_assert(supports_remainder<nori::math::ivec3>);
    static_assert(supports_remainder<nori::math::uvec4>);

    constexpr nori::math::basic_vec<std::uint32_t, 4> extent{.x = 4, .y = 6, .z = 8, .w = 10};
    static_assert(extent / 2 == nori::math::uvec4{2, 3, 4, 5});
    static_assert(nori::math::min({1.0f, 4.0f}, nori::math::vec2{2.0f, 3.0f}) == nori::math::vec2{1.0f, 3.0f});
}

TEST(vector_test, vec2_arithmetic_is_componentwise)
{
    constexpr nori::math::vec2 lhs{3.0f, 4.0f};
    constexpr nori::math::vec2 rhs{1.0f, 2.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec2{-3.0f, -4.0f});
    static_assert(lhs + rhs == nori::math::vec2{4.0f, 6.0f});
    static_assert(lhs - rhs == nori::math::vec2{2.0f, 2.0f});
    static_assert(lhs * 2.0f == nori::math::vec2{6.0f, 8.0f});
    static_assert(2.0f * lhs == nori::math::vec2{6.0f, 8.0f});
    static_assert(lhs / 2.0f == nori::math::vec2{1.5f, 2.0f});
}

TEST(vector_test, vec2_dot_product_sums_pairwise_products)
{
    constexpr nori::math::vec2 lhs{3.0f, 4.0f};
    constexpr nori::math::vec2 rhs{1.0f, 2.0f};
    static_assert(nori::math::dot(lhs, rhs) == 11.0f);
}

TEST(vector_test, vec2_length_is_euclidean)
{
    constexpr nori::math::vec2 lhs{3.0f, 4.0f};
    static_assert(nori::math::length_squared(lhs) == 25.0f);
    EXPECT_FLOAT_EQ(nori::math::length(lhs), 5.0f);
}

TEST(vector_test, vec2_normalization_preserves_direction)
{
    constexpr nori::math::vec2 expected{0.6f, 0.8f};
    EXPECT_EQ((nori::math::normalize(nori::math::vec2{3.0f, 4.0f})), expected);
}

TEST(vector_test, vec3_arithmetic_is_componentwise)
{
    constexpr nori::math::vec3 lhs{1.0f, 2.0f, 3.0f};
    constexpr nori::math::vec3 rhs{4.0f, 5.0f, 6.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec3{-1.0f, -2.0f, -3.0f});
    static_assert(lhs + rhs == nori::math::vec3{5.0f, 7.0f, 9.0f});
    static_assert(rhs - lhs == nori::math::vec3{3.0f, 3.0f, 3.0f});
    static_assert(lhs * 2.0f == nori::math::vec3{2.0f, 4.0f, 6.0f});
    static_assert(lhs / 2.0f == nori::math::vec3{0.5f, 1.0f, 1.5f});
}

TEST(vector_test, vec3_dot_product_sums_pairwise_products)
{
    constexpr nori::math::vec3 lhs{1.0f, 2.0f, 3.0f};
    constexpr nori::math::vec3 rhs{4.0f, 5.0f, 6.0f};
    static_assert(nori::math::dot(lhs, rhs) == 32.0f);
}

TEST(vector_test, vec3_cross_product_returns_the_oriented_perpendicular)
{
    constexpr nori::math::vec3 lhs{1.0f, 2.0f, 3.0f};
    constexpr nori::math::vec3 rhs{4.0f, 5.0f, 6.0f};
    static_assert(nori::math::cross(lhs, rhs) == nori::math::vec3{-3.0f, 6.0f, -3.0f});
}

TEST(vector_test, vec3_length_is_euclidean)
{
    constexpr nori::math::vec3 length_value{2.0f, 3.0f, 6.0f};
    static_assert(nori::math::length_squared(length_value) == 49.0f);
    EXPECT_FLOAT_EQ(nori::math::length(length_value), 7.0f);
}

TEST(vector_test, vec3_normalization_preserves_direction)
{
    constexpr nori::math::vec3 expected{0.0f, 0.6f, 0.8f};
    EXPECT_EQ((nori::math::normalize(nori::math::vec3{0.0f, 3.0f, 4.0f})), expected);
}

TEST(vector_test, vec4_arithmetic_is_componentwise)
{
    constexpr nori::math::vec4 lhs{1.0f, 2.0f, 3.0f, 4.0f};
    constexpr nori::math::vec4 rhs{4.0f, 3.0f, 2.0f, 1.0f};

    static_assert(+lhs == lhs);
    static_assert(-lhs == nori::math::vec4{-1.0f, -2.0f, -3.0f, -4.0f});
    static_assert(lhs + rhs == nori::math::vec4{5.0f, 5.0f, 5.0f, 5.0f});
    static_assert(lhs - rhs == nori::math::vec4{-3.0f, -1.0f, 1.0f, 3.0f});
    static_assert(lhs * 2.0f == nori::math::vec4{2.0f, 4.0f, 6.0f, 8.0f});
    static_assert(lhs / 2.0f == nori::math::vec4{0.5f, 1.0f, 1.5f, 2.0f});
}

TEST(vector_test, vec4_dot_product_sums_pairwise_products)
{
    constexpr nori::math::vec4 lhs{1.0f, 2.0f, 3.0f, 4.0f};
    constexpr nori::math::vec4 rhs{4.0f, 3.0f, 2.0f, 1.0f};
    static_assert(nori::math::dot(lhs, rhs) == 20.0f);
}

TEST(vector_test, vec4_length_is_euclidean)
{
    constexpr nori::math::vec4 length_value{1.0f, 2.0f, 2.0f, 0.0f};
    static_assert(nori::math::length_squared(length_value) == 9.0f);
    EXPECT_FLOAT_EQ(nori::math::length(length_value), 3.0f);
}

TEST(vector_test, vec4_normalization_preserves_direction)
{
    constexpr nori::math::vec4 expected{0.0f, 0.0f, 0.0f, 1.0f};
    EXPECT_EQ((nori::math::normalize(nori::math::vec4{0.0f, 0.0f, 0.0f, 2.0f})), expected);
}

TEST(vector_test, vec2_element_wise_operations_and_distances)
{
    constexpr nori::math::vec2 lhs{6.0f, 2.0f};
    constexpr nori::math::vec2 rhs{3.0f, 4.0f};
    static_assert(lhs * rhs == nori::math::vec2{18.0f, 8.0f});
    static_assert(lhs / rhs == nori::math::vec2{2.0f, 0.5f});
    nori::math::vec2 value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec2{18.0f, 8.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec2{2.0f, 0.5f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 25.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 5.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec2{7.5f, 4.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec2{12.0f, 10.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec2{3.0f, 2.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec2{6.0f, 4.0f});
    static_assert(nori::math::clamp(nori::math::vec2{-1.0f, 3.0f}, nori::math::vec2{0.0f, 1.0f}, nori::math::vec2{2.0f, 2.0f}) == nori::math::vec2{0.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec3_element_wise_operations_and_distances)
{
    constexpr nori::math::vec3 lhs{6.0f, 2.0f, 24.0f};
    constexpr nori::math::vec3 rhs{3.0f, 4.0f, 12.0f};
    static_assert(lhs * rhs == nori::math::vec3{18.0f, 8.0f, 288.0f});
    static_assert(lhs / rhs == nori::math::vec3{2.0f, 0.5f, 2.0f});
    nori::math::vec3 value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec3{18.0f, 8.0f, 288.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec3{2.0f, 0.5f, 2.0f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 169.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 13.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec3{7.5f, 4.0f, 30.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec3{12.0f, 10.0f, 48.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec3{3.0f, 2.0f, 12.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec3{6.0f, 4.0f, 24.0f});
    static_assert(nori::math::clamp(nori::math::vec3{-1.0f, 1.0f, 3.0f}, nori::math::vec3{0.0f, 0.0f, 0.0f}, nori::math::vec3{2.0f, 2.0f, 2.0f}) == nori::math::vec3{0.0f, 1.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, vec4_element_wise_operations_and_distances)
{
    constexpr nori::math::vec4 lhs{6.0f, 2.0f, 24.0f, 42.0f};
    constexpr nori::math::vec4 rhs{3.0f, 4.0f, 12.0f, 84.0f};
    static_assert(lhs * rhs == nori::math::vec4{18.0f, 8.0f, 288.0f, 3528.0f});
    static_assert(lhs / rhs == nori::math::vec4{2.0f, 0.5f, 2.0f, 0.5f});
    nori::math::vec4 value{lhs};
    value *= rhs;
    EXPECT_EQ(value, (nori::math::vec4{18.0f, 8.0f, 288.0f, 3528.0f}));
    value = lhs;
    value /= rhs;
    EXPECT_EQ(value, (nori::math::vec4{2.0f, 0.5f, 2.0f, 0.5f}));
    static_assert(nori::math::distance_squared(lhs, lhs) == 0.0f);
    static_assert(nori::math::distance_squared(lhs, lhs + rhs) == 7225.0f);
    EXPECT_FLOAT_EQ(nori::math::distance(lhs, lhs + rhs), 85.0f);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.0f) == lhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 1.0f) == lhs + rhs);
    static_assert(nori::math::lerp(lhs, lhs + rhs, 0.5f) == nori::math::vec4{7.5f, 4.0f, 30.0f, 84.0f});
    static_assert(nori::math::lerp(lhs, lhs + rhs, 2.0f) == nori::math::vec4{12.0f, 10.0f, 48.0f, 210.0f});
    static_assert(nori::math::min(lhs, rhs) == nori::math::vec4{3.0f, 2.0f, 12.0f, 42.0f});
    static_assert(nori::math::max(lhs, rhs) == nori::math::vec4{6.0f, 4.0f, 24.0f, 84.0f});
    static_assert(nori::math::clamp(nori::math::vec4{-1.0f, 1.0f, 3.0f, 2.0f}, nori::math::vec4{0.0f, 0.0f, 0.0f, 0.0f}, nori::math::vec4{2.0f, 2.0f, 2.0f, 2.0f}) == nori::math::vec4{0.0f, 1.0f, 2.0f, 2.0f});
    static_assert(nori::math::abs(-lhs) == lhs);
}

TEST(vector_test, double_vectors_preserve_precision_beyond_float)
{
    constexpr double offset{16777216.0};
    constexpr nori::math::dvec2 start{offset, 0.0};
    constexpr nori::math::dvec2 end{offset + 2.0, 0.0};
    static_assert(nori::math::lerp(start, end, 0.5f) == nori::math::dvec2{offset + 1.0, 0.0});
    static_assert(nori::math::distance_squared(start, end) == 4.0);
    static_assert(std::is_same_v<decltype(nori::math::distance(start, end)), double>);
    EXPECT_DOUBLE_EQ(nori::math::distance(nori::math::dvec2{}, {offset + 1.0, 0.0}), offset + 1.0);

    constexpr nori::math::dvec3 value{offset + 1.0, offset, 3.0};
    static_assert(nori::math::dot(value, {1.0, -1.0, 0.0}) == 1.0);
    static_assert(nori::math::cross(value, {0.0, 0.0, 1.0}) == nori::math::dvec3{offset, -offset - 1.0, 0.0});
    static_assert(nori::math::reflect(value, {1.0, 0.0, 0.0}) == nori::math::dvec3{-offset - 1.0, offset, 3.0});
    static_assert(nori::math::project(value, {1.0, 0.0, 0.0}) == nori::math::dvec3{offset + 1.0, 0.0, 0.0});

    constexpr nori::math::dvec4 axis{0.0, 0.0, 0.0, offset + 1.0};
    static_assert(nori::math::length_squared(axis) == axis.w * axis.w);
    EXPECT_DOUBLE_EQ(nori::math::length(axis), axis.w);
}

TEST(vector_test, double_vector_normalization_handles_zero_and_extreme_magnitudes)
{
    EXPECT_EQ(nori::math::normalize(nori::math::dvec4{}), nori::math::dvec4{});
    for (const double magnitude : {std::numeric_limits<double>::max(), std::numeric_limits<double>::denorm_min()})
    {
        EXPECT_EQ(nori::math::normalize(nori::math::dvec4{magnitude, magnitude, -magnitude, -magnitude}), (nori::math::dvec4{0.5, 0.5, -0.5, -0.5}));
    }
}

TEST(vector_test, signed_integer_vectors_keep_integer_semantics)
{
    constexpr nori::math::ivec2 point{-5, 7};
    static_assert(std::is_same_v<decltype(point.x), std::int32_t>);
    static_assert(!supports_float_scaling<nori::math::ivec2>);
    static_assert(+point == point);
    static_assert(-point == nori::math::ivec2{5, -7});
    static_assert(point + nori::math::ivec2{2, -1} == nori::math::ivec2{-3, 6});
    static_assert(point - nori::math::ivec2{2, -1} == nori::math::ivec2{-7, 8});
    static_assert(point * 2 == nori::math::ivec2{-10, 14});
    static_assert(2 * point == nori::math::ivec2{-10, 14});
    static_assert(point / 2 == nori::math::ivec2{-2, 3});
    static_assert(point % 2 == nori::math::ivec2{-1, 1});
    static_assert(nori::math::abs(point) == nori::math::ivec2{5, 7});

    constexpr nori::math::ivec3 cell{-7, 8, 9};
    constexpr nori::math::ivec3 size{3, 2, 4};
    static_assert(cell * size == nori::math::ivec3{-21, 16, 36});
    static_assert(cell / size == nori::math::ivec3{-2, 4, 2});
    static_assert(cell % size == nori::math::ivec3{-1, 0, 1});
    static_assert(nori::math::min(cell, size) == nori::math::ivec3{-7, 2, 4});

    constexpr nori::math::ivec4 bounds{-4, 5, 6, -7};
    static_assert(nori::math::clamp(bounds, {-2, 1, 2, -6}, {2, 4, 6, 0}) == nori::math::ivec4{-2, 4, 6, -6});
    static_assert(nori::math::abs(bounds) == nori::math::ivec4{4, 5, 6, 7});
}

TEST(vector_test, unsigned_integer_vectors_wrap_on_overflow)
{
    constexpr std::uint32_t largest{std::numeric_limits<std::uint32_t>::max()};
    constexpr nori::math::uvec2 size{largest, 0};
    static_assert(std::is_same_v<decltype(size.x), std::uint32_t>);
    static_assert(!supports_float_scaling<nori::math::uvec2>);
    static_assert(+size == size);
    static_assert(size + nori::math::uvec2{1, 0} == nori::math::uvec2{0, 0});
    static_assert(size - nori::math::uvec2{0, 1} == nori::math::uvec2{largest, largest});
    static_assert(size * 2 == nori::math::uvec2{largest - 1, 0});

    constexpr nori::math::uvec3 extent{12, 5, 7};
    static_assert(2u * extent == nori::math::uvec3{24, 10, 14});
    static_assert(extent / 2 == nori::math::uvec3{6, 2, 3});
    static_assert(extent % 2 == nori::math::uvec3{0, 1, 1});
    static_assert(nori::math::max(extent, {4, 6, 9}) == nori::math::uvec3{12, 6, 9});

    constexpr nori::math::uvec4 tile{6, 5, 24, 43};
    constexpr nori::math::uvec4 divisor{3, 2, 12, 8};
    static_assert(tile * divisor == nori::math::uvec4{18, 10, 288, 344});
    static_assert(tile / divisor == nori::math::uvec4{2, 2, 2, 5});
    static_assert(tile % divisor == nori::math::uvec4{0, 1, 0, 3});
    static_assert(nori::math::clamp(tile, {7, 1, 2, 0}, {8, 4, 24, 42}) == nori::math::uvec4{7, 4, 24, 42});
}

TEST(vector_test, compound_assignments_update_the_vector_in_place)
{
    nori::math::ivec3 value{-10, 16, 32};
    EXPECT_EQ(&(value += {2, 4, 10}), &value);
    EXPECT_EQ(value, (nori::math::ivec3{-8, 20, 42}));
    value -= {0, 4, 10};
    EXPECT_EQ(value, (nori::math::ivec3{-8, 16, 32}));
    value *= {1, 2, 3};
    EXPECT_EQ(value, (nori::math::ivec3{-8, 32, 96}));
    value /= 2;
    EXPECT_EQ(value, (nori::math::ivec3{-4, 16, 48}));
    value %= {3, 5, 7};
    EXPECT_EQ(value, (nori::math::ivec3{-1, 1, 6}));
}

TEST(vector_test, reflection_flips_the_normal_component)
{
    static_assert(nori::math::reflect(nori::math::vec2{1.0f, -2.0f}, {0.0f, 1.0f}) == nori::math::vec2{1.0f, 2.0f});
    static_assert(nori::math::reflect(nori::math::vec3{1.0f, -2.0f, 3.0f}, {0.0f, 1.0f, 0.0f}) == nori::math::vec3{1.0f, 2.0f, 3.0f});
}

TEST(vector_test, projection_keeps_the_component_parallel_to_the_axis)
{
    static_assert(nori::math::project(nori::math::vec2{1.0f, 2.0f}, {0.0f, 3.0f}) == nori::math::vec2{0.0f, 2.0f});
    static_assert(nori::math::project(nori::math::vec3{1.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 2.0f}) == nori::math::vec3{0.0f, 0.0f, 3.0f});
}

TEST(vector_test, normalizing_zero_returns_zero)
{
    EXPECT_EQ(nori::math::normalize(nori::math::vec2{}), nori::math::vec2{});
    EXPECT_EQ(nori::math::normalize(nori::math::vec3{}), nori::math::vec3{});
    EXPECT_EQ(nori::math::normalize(nori::math::vec4{}), nori::math::vec4{});
}

TEST(vector_test, normalize_handles_large_and_small_magnitudes)
{
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        const nori::math::vec2 normalized2{nori::math::normalize(nori::math::vec2{magnitude, -magnitude})};
        EXPECT_FLOAT_EQ(normalized2.x, 0.70710678f);
        EXPECT_FLOAT_EQ(normalized2.y, -0.70710678f);
        const nori::math::vec3 normalized3{nori::math::normalize(nori::math::vec3{magnitude, -magnitude, magnitude})};
        EXPECT_FLOAT_EQ(normalized3.x, 0.57735027f);
        EXPECT_FLOAT_EQ(normalized3.y, -0.57735027f);
        EXPECT_FLOAT_EQ(normalized3.z, 0.57735027f);
        const nori::math::vec4 normalized4{nori::math::normalize(nori::math::vec4{magnitude, magnitude, -magnitude, -magnitude})};
        EXPECT_EQ(normalized4, (nori::math::vec4{0.5f, 0.5f, -0.5f, -0.5f}));
    }
}

TEST(vector_test, projection_handles_large_and_small_magnitudes)
{
    for (const float magnitude : {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), std::numeric_limits<float>::denorm_min()})
    {
        EXPECT_EQ(nori::math::project(nori::math::vec2{3.0f, 1.0f}, {magnitude, magnitude}), (nori::math::vec2{2.0f, 2.0f}));
        EXPECT_EQ(nori::math::project(nori::math::vec3{3.0f, 1.0f, 5.0f}, {magnitude, -magnitude, 0.0f}), (nori::math::vec3{1.0f, -1.0f, 0.0f}));
    }
    constexpr float largest{std::numeric_limits<float>::max()};
    EXPECT_EQ(nori::math::project(nori::math::vec2{largest, largest}, {1.0f, 1.0f}), (nori::math::vec2{largest, largest}));
    EXPECT_EQ(nori::math::project(nori::math::vec2{1.0e-30f, 1.0e30f}, {1.0f, 0.0f}), (nori::math::vec2{1.0e-30f, 0.0f}));
}
} // namespace
