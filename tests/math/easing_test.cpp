#include <array>

#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
struct easing_curve
{
    float (*in)(float);
    float (*out)(float);
    float (*in_out)(float);
};

constexpr std::array curves{
    easing_curve{nori::math::ease_in_sine, nori::math::ease_out_sine, nori::math::ease_in_out_sine},
    easing_curve{nori::math::ease_in_quad, nori::math::ease_out_quad, nori::math::ease_in_out_quad},
    easing_curve{nori::math::ease_in_cubic, nori::math::ease_out_cubic, nori::math::ease_in_out_cubic},
    easing_curve{nori::math::ease_in_quart, nori::math::ease_out_quart, nori::math::ease_in_out_quart},
    easing_curve{nori::math::ease_in_quint, nori::math::ease_out_quint, nori::math::ease_in_out_quint},
    easing_curve{nori::math::ease_in_expo, nori::math::ease_out_expo, nori::math::ease_in_out_expo},
    easing_curve{nori::math::ease_in_circ, nori::math::ease_out_circ, nori::math::ease_in_out_circ},
    easing_curve{nori::math::ease_in_back, nori::math::ease_out_back, nori::math::ease_in_out_back},
    easing_curve{nori::math::ease_in_elastic, nori::math::ease_out_elastic, nori::math::ease_in_out_elastic},
    easing_curve{nori::math::ease_in_bounce, nori::math::ease_out_bounce, nori::math::ease_in_out_bounce}
};

TEST(easing_test, preserves_endpoints_and_midpoints)
{
    for (const auto& curve : curves)
    {
        for (const auto function : {curve.in, curve.out, curve.in_out})
        {
            EXPECT_EQ(function(0.0f), 0.0f);
            EXPECT_EQ(function(1.0f), 1.0f);
        }
        EXPECT_FLOAT_EQ(curve.in_out(0.5f), 0.5f);
    }
}

TEST(easing_test, mirrors_each_curve_in_time)
{
    for (const auto& curve : curves)
    {
        for (int i{0}; i <= 64; ++i)
        {
            const float t{static_cast<float>(i) / 64.0f};
            EXPECT_NEAR(curve.in(t), 1.0f - curve.out(1.0f - t), 0.000001f);
            EXPECT_NEAR(curve.in_out(t), 1.0f - curve.in_out(1.0f - t), 0.000001f);
        }
    }
}

TEST(easing_test, applies_polynomial_curves_at_compile_time)
{
    static_assert(nori::math::ease_in_quad(0.5f) == 0.25f);
    static_assert(nori::math::ease_in_cubic(0.5f) == 0.125f);
    static_assert(nori::math::ease_in_quart(0.5f) == 0.0625f);
    static_assert(nori::math::ease_in_quint(0.5f) == 0.03125f);
    static_assert(nori::math::ease_in_out_quad(0.25f) == 0.125f);
    static_assert(nori::math::ease_in_out_cubic(0.25f) == 0.0625f);
    static_assert(nori::math::ease_in_out_quart(0.25f) == 0.03125f);
    static_assert(nori::math::ease_in_out_quint(0.25f) == 0.015625f);
    constexpr nori::math::vec2 position{nori::math::lerp({0.0f, 0.0f}, nori::math::vec2{100.0f, 20.0f}, nori::math::ease_out_quad(0.5f))};
    static_assert(position == nori::math::vec2{75.0f, 15.0f});
}

TEST(easing_test, follows_sine_exponential_and_circular_curves)
{
    EXPECT_NEAR(nori::math::ease_in_sine(0.5f), 0.2928932f, 0.000001f);
    EXPECT_NEAR(nori::math::ease_in_out_sine(0.25f), 0.1464466f, 0.000001f);
    EXPECT_FLOAT_EQ(nori::math::ease_in_expo(0.5f), 0.03125f);
    EXPECT_FLOAT_EQ(nori::math::ease_in_out_expo(0.25f), 0.015625f);
    EXPECT_NEAR(nori::math::ease_in_circ(0.5f), 0.1339746f, 0.000001f);
    EXPECT_NEAR(nori::math::ease_in_out_circ(0.25f), 0.0669873f, 0.000001f);
}

TEST(easing_test, preserves_overshoot_and_rebounds)
{
    EXPECT_LT(nori::math::ease_in_back(0.25f), 0.0f);
    EXPECT_GT(nori::math::ease_in_out_back(0.75f), 1.0f);
    EXPECT_GT(nori::math::ease_out_elastic(0.15f), 1.0f);
    EXPECT_LT(nori::math::ease_out_elastic(0.3f), 1.0f);
    EXPECT_GT(nori::math::ease_in_out_elastic(0.6f), 1.0f);
    EXPECT_FLOAT_EQ(nori::math::ease_out_bounce(4.0f / 11.0f), 1.0f);
    EXPECT_FLOAT_EQ(nori::math::ease_out_bounce(6.0f / 11.0f), 0.75f);
    EXPECT_FLOAT_EQ(nori::math::ease_out_bounce(9.0f / 11.0f), 0.9375f);
    EXPECT_FLOAT_EQ(nori::math::ease_out_bounce(10.5f / 11.0f), 0.984375f);
}
} // namespace
