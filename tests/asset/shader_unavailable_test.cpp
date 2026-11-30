#include <gtest/gtest.h>

#include <nori/asset.hpp>

namespace
{
TEST(shader_unavailable_test, missing_compiler_is_normal_failure)
{
    const auto res{nori::asset::cook_shader(NORI_TEST_SHADER_PATH)};
    ASSERT_FALSE(res);
    EXPECT_EQ(res.error().code, nori::asset::error_code::unsupported_platform);
    EXPECT_FALSE(res.error().diagnostics.empty());
}
}
