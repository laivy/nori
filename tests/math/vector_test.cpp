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
    using nori::math::basic_vec;
    using nori::math::ivec3;
    using nori::math::uvec4;
    using nori::math::vec2;

    static_assert(std::is_same_v<vec2, basic_vec<float, 2>>);
    static_assert(std::is_same_v<ivec3, basic_vec<std::int32_t, 3>>);
    static_assert(std::is_same_v<uvec4, basic_vec<std::uint32_t, 4>>);
    static_assert(!supports_remainder<vec2>);
    static_assert(supports_remainder<ivec3>);
    static_assert(supports_remainder<uvec4>);

    constexpr basic_vec<std::uint32_t, 4> extent{.x = 4, .y = 6, .z = 8, .w = 10};
    static_assert(extent / 2 == uvec4{2, 3, 4, 5});
    static_assert(nori::math::min({1.0f, 4.0f}, vec2{2.0f, 3.0f}) == vec2{1.0f, 3.0f});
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

TEST(vector_test, signed_integer_vectors_keep_integer_semantics)
{
    using nori::math::ivec2;
    using nori::math::ivec3;
    using nori::math::ivec4;

    constexpr ivec2 point{-5, 7};
    static_assert(std::is_same_v<decltype(point.x), std::int32_t>);
    static_assert(!supports_float_scaling<ivec2>);
    static_assert(+point == point);
    static_assert(-point == ivec2{5, -7});
    static_assert(point + ivec2{2, -1} == ivec2{-3, 6});
    static_assert(point - ivec2{2, -1} == ivec2{-7, 8});
    static_assert(point * 2 == ivec2{-10, 14});
    static_assert(2 * point == ivec2{-10, 14});
    static_assert(point / 2 == ivec2{-2, 3});
    static_assert(point % 2 == ivec2{-1, 1});
    static_assert(nori::math::abs(point) == ivec2{5, 7});

    constexpr ivec3 cell{-7, 8, 9};
    constexpr ivec3 size{3, 2, 4};
    static_assert(cell * size == ivec3{-21, 16, 36});
    static_assert(cell / size == ivec3{-2, 4, 2});
    static_assert(cell % size == ivec3{-1, 0, 1});
    static_assert(nori::math::min(cell, size) == ivec3{-7, 2, 4});

    constexpr ivec4 bounds{-4, 5, 6, -7};
    static_assert(nori::math::clamp(bounds, {-2, 1, 2, -6}, {2, 4, 6, 0}) == ivec4{-2, 4, 6, -6});
    static_assert(nori::math::abs(bounds) == ivec4{4, 5, 6, 7});
}

TEST(vector_test, unsigned_integer_vectors_wrap_on_overflow)
{
    using nori::math::uvec2;
    using nori::math::uvec3;
    using nori::math::uvec4;

    constexpr std::uint32_t largest{std::numeric_limits<std::uint32_t>::max()};
    constexpr uvec2 size{largest, 0};
    static_assert(std::is_same_v<decltype(size.x), std::uint32_t>);
    static_assert(!supports_float_scaling<uvec2>);
    static_assert(+size == size);
    static_assert(size + uvec2{1, 0} == uvec2{0, 0});
    static_assert(size - uvec2{0, 1} == uvec2{largest, largest});
    static_assert(size * 2 == uvec2{largest - 1, 0});

    constexpr uvec3 extent{12, 5, 7};
    static_assert(2u * extent == uvec3{24, 10, 14});
    static_assert(extent / 2 == uvec3{6, 2, 3});
    static_assert(extent % 2 == uvec3{0, 1, 1});
    static_assert(nori::math::max(extent, {4, 6, 9}) == uvec3{12, 6, 9});

    constexpr uvec4 tile{6, 5, 24, 43};
    constexpr uvec4 divisor{3, 2, 12, 8};
    static_assert(tile * divisor == uvec4{18, 10, 288, 344});
    static_assert(tile / divisor == uvec4{2, 2, 2, 5});
    static_assert(tile % divisor == uvec4{0, 1, 0, 3});
    static_assert(nori::math::clamp(tile, {7, 1, 2, 0}, {8, 4, 24, 42}) == uvec4{7, 4, 24, 42});
}

TEST(vector_test, compound_assignments_update_the_vector_in_place)
{
    using nori::math::ivec3;

    ivec3 value{-10, 16, 32};
    EXPECT_EQ(&(value += {2, 4, 10}), &value);
    EXPECT_EQ(value, (ivec3{-8, 20, 42}));
    value -= {0, 4, 10};
    EXPECT_EQ(value, (ivec3{-8, 16, 32}));
    value *= {1, 2, 3};
    EXPECT_EQ(value, (ivec3{-8, 32, 96}));
    value /= 2;
    EXPECT_EQ(value, (ivec3{-4, 16, 48}));
    value %= {3, 5, 7};
    EXPECT_EQ(value, (ivec3{-1, 1, 6}));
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
