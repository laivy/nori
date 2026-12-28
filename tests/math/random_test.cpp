#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
TEST(random_test, reproduces_mixed_draws_after_reseeding)
{
    nori::math::random rng{42};
    const std::uint32_t first{rng.next_uint()};
    const std::int32_t second{rng.next_int(-50, 50)};
    const float third{rng.next_float(-1.0f, 1.0f)};
    rng.seed(42);
    EXPECT_EQ(rng.next_uint(), first);
    EXPECT_EQ(rng.next_int(-50, 50), second);
    EXPECT_EQ(rng.next_float(-1.0f, 1.0f), third);
}

TEST(random_test, maintains_independent_sequences)
{
    nori::math::random first{0};
    nori::math::random second{0};
    EXPECT_EQ(first.next_uint(), second.next_uint());
    nori::math::random copy{first};
    const std::uint32_t value{first.next_uint()};
    EXPECT_EQ(copy.next_uint(), value);
    EXPECT_EQ(second.next_uint(), value);
}

TEST(random_test, includes_both_integer_bounds)
{
    nori::math::random rng{1};
    std::array<bool, 5> seen{};
    for (int i{0}; i < 128; ++i)
    {
        const std::int32_t value{rng.next_int(-2, 2)};
        ASSERT_GE(value, -2);
        ASSERT_LE(value, 2);
        seen[static_cast<std::size_t>(value + 2)] = true;
    }
    EXPECT_EQ(seen, (std::array{true, true, true, true, true}));
    EXPECT_EQ(rng.next_int(-7, -7), -7);
    EXPECT_EQ(rng.next_uint(9, 9), 9u);
}

TEST(random_test, handles_full_width_and_large_integer_ranges)
{
    constexpr std::uint32_t max{std::numeric_limits<std::uint32_t>::max()};
    constexpr std::int32_t low{std::numeric_limits<std::int32_t>::min()};
    constexpr std::int32_t high{std::numeric_limits<std::int32_t>::max()};
    nori::math::random rng{5489};
    EXPECT_EQ(rng.next_uint(0, max), 3499211612u);
    EXPECT_EQ(rng.next_int(low, high), -1565614346);
    EXPECT_EQ(rng.next_uint(0, 0x80000000u), 545404204u);
    EXPECT_EQ(rng.next_uint(max, max), max);
    EXPECT_EQ(rng.next_int(low, low), low);
}

TEST(random_test, keeps_floats_in_half_open_ranges)
{
    nori::math::random rng{123};
    constexpr float limit{std::numeric_limits<float>::max()};
    const float adjacent{std::nextafter(1.0f, 2.0f)};
    for (int i{0}; i < 256; ++i)
    {
        const float unit{rng.next_float()};
        EXPECT_GE(unit, 0.0f);
        EXPECT_LT(unit, 1.0f);
        const float value{rng.next_float(-limit, limit)};
        EXPECT_GE(value, -limit);
        EXPECT_LT(value, limit);
        EXPECT_EQ(rng.next_float(1.0f, adjacent), 1.0f);
    }
    EXPECT_EQ(rng.next_float(-3.0f, -3.0f), -3.0f);
}
} // namespace
