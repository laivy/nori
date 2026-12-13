#pragma once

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
};
} // namespace
