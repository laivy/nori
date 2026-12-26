#pragma once
#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

namespace
{
class graphics_test_base : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!nori::graphics::initialize())
        {
            GTEST_SKIP() << "graphics device unavailable";
        }
    }

    void TearDown() override
    {
        nori::graphics::shutdown();
    }

    static void expect_pixel(const nori::graphics::texture_readback& pixels, std::size_t x, std::size_t y, std::array<int, 4> expected)
    {
        const std::size_t offset{y * pixels.row_pitch + x * 4};
        ASSERT_LE(offset + 4, pixels.data.size());
        for (std::size_t i{0}; i < 4; ++i)
        {
            EXPECT_NEAR(std::to_integer<int>(pixels.data[offset + i]), expected[i], 1) << x << ", " << y << " channel " << i;
        }
    }
};
} // namespace
