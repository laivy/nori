#include <cmath>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
TEST(noise_test, samples_seeded_gradients_in_two_dimensions)
{
    constexpr nori::math::vec2 position{1.25f, -2.375f};
    EXPECT_NEAR(nori::math::perlin_noise(position), 0.01582568f, 0.000001f);
    EXPECT_NEAR(nori::math::perlin_noise(position, 42), -0.05455810f, 0.000001f);
    EXPECT_EQ(nori::math::perlin_noise(position), nori::math::perlin_noise(position, 0));
}

TEST(noise_test, samples_seeded_gradients_in_three_dimensions)
{
    constexpr nori::math::vec3 position{-0.25f, 0.75f, 1.125f};
    EXPECT_NEAR(nori::math::perlin_noise(position), 0.16238145f, 0.000001f);
    EXPECT_NEAR(nori::math::perlin_noise(position, 42), -0.19457599f, 0.000001f);
    EXPECT_EQ(nori::math::perlin_noise(position), nori::math::perlin_noise(position, 0));
}

TEST(noise_test, returns_zero_at_lattice_points)
{
    for (const std::uint32_t seed : {0u, 42u, 0xFFFFFFFFu})
    {
        EXPECT_EQ(nori::math::perlin_noise(nori::math::vec2{-2, 5}, seed), 0.0f);
        EXPECT_EQ(nori::math::perlin_noise(nori::math::vec3{3, -7, 0}, seed), 0.0f);
    }
}

TEST(noise_test, treats_signed_zero_as_the_same_coordinate)
{
    EXPECT_EQ(nori::math::perlin_noise(nori::math::vec2{-0.0f, 0.75f}), nori::math::perlin_noise(nori::math::vec2{0.0f, 0.75f}));
    EXPECT_EQ(nori::math::perlin_noise(nori::math::vec3{0.25f, 0.5f, -0.0f}), nori::math::perlin_noise(nori::math::vec3{0.25f, 0.5f, 0.0f}));
}

TEST(noise_test, preserves_values_and_slopes_across_cell_boundaries)
{
    const auto check_boundary = [](const auto& sample)
    {
        constexpr float step{1.0f / 1024.0f};
        const float left{sample(-step)};
        const float center{sample(0.0f)};
        const float right{sample(step)};
        EXPECT_NEAR(left, center, step * 2.0f);
        EXPECT_NEAR(right, center, step * 2.0f);
        EXPECT_NEAR((center - left) / step, (right - center) / step, 0.001f);
    };
    check_boundary([](float delta)
    {
        return nori::math::perlin_noise(nori::math::vec2{-2.0f + delta, 0.375f}, 17);
    });
    check_boundary([](float delta)
    {
        return nori::math::perlin_noise(nori::math::vec2{0.25f, delta}, 31);
    });
    check_boundary([](float delta)
    {
        return nori::math::perlin_noise(nori::math::vec3{0.25f, -0.5f, 1.0f + delta}, 42);
    });
}

TEST(noise_test, stays_bounded_for_large_finite_coordinates)
{
    constexpr float largest{std::numeric_limits<float>::max()};
    EXPECT_LE(std::abs(nori::math::perlin_noise(nori::math::vec2{largest, 0.25f})), 1.0f);
    EXPECT_LE(std::abs(nori::math::perlin_noise(nori::math::vec3{-largest, 0.75f, largest})), 1.0f);
}
} // namespace
