#include <gtest/gtest.h>

#include <nori/math/transform.hpp>

namespace
{
TEST(transform_test, identity)
{
    const auto matrix{nori::math::to_mat4(nori::math::transform::identity)};
    const auto composed{nori::math::compose_transform(nori::math::transform::identity, nori::math::transform::identity)};
    EXPECT_EQ(matrix, nori::math::mat4::identity);
    EXPECT_FLOAT_EQ(composed.position.x, 0.0f);
    EXPECT_FLOAT_EQ(composed.rotation.w, 1.0f);
    EXPECT_FLOAT_EQ(composed.scale.x, 1.0f);
}

TEST(transform_test, relative_round_trip)
{
    auto parent{nori::math::transform::identity};
    parent.position = {2.0f, 3.0f, 4.0f};
    parent.scale = {2.0f, 2.0f, 2.0f};
    parent.rotation = nori::math::quat{{0.0f, 0.0f, 1.0f}, 0.5f};
    auto child{nori::math::transform::identity};
    child.position = {1.0f, -2.0f, 3.0f};
    const auto world{nori::math::compose_transform(parent, child)};
    const auto relative{nori::math::relative_to(world, parent)};
    EXPECT_NEAR(relative.position.x, child.position.x, 0.0001f);
    EXPECT_NEAR(relative.position.y, child.position.y, 0.0001f);
    EXPECT_NEAR(relative.position.z, child.position.z, 0.0001f);
    EXPECT_NEAR(relative.rotation.w, child.rotation.w, 0.0001f);
    EXPECT_NEAR(relative.scale.x, child.scale.x, 0.0001f);
}
}
