#include <cstddef>

#include <gtest/gtest.h>

#include <nori/asset.hpp>

namespace
{
TEST(shader_test, cook_shader_returns_a_directx_container)
{
    const auto res{nori::asset::cook_shader(NORI_TEST_SHADER_PATH)};
    ASSERT_TRUE(res);
    ASSERT_GE(res->data.size(), 4u);
    EXPECT_EQ(res->data[0], std::byte{'D'});
    EXPECT_EQ(res->data[1], std::byte{'X'});
    EXPECT_EQ(res->data[2], std::byte{'B'});
    EXPECT_EQ(res->data[3], std::byte{'C'});
}
} // namespace
