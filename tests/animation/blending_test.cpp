#include <array>
#include <cmath>

#include <gtest/gtest.h>

#include <nori/animation/blending.hpp>

namespace
{
TEST(blending_test, endpoints_preserve_the_original_quaternions)
{
    constexpr std::array<nori::math::transform, 1> from{nori::math::transform::identity};
    constexpr std::array<nori::math::transform, 1> to{nori::math::transform{{4.0f, 0.0f, 0.0f}, -nori::math::quat::identity, {3.0f, 1.0f, 1.0f}}};
    std::array<nori::math::transform, 1> pose{};
    nori::animation::blend(from, to, 0.0f, pose);
    EXPECT_EQ(pose, from);
    nori::animation::blend(from, to, 1.0f, pose);
    EXPECT_EQ(pose, to);
}

TEST(blending_test, blends_in_place_and_rotates_along_the_short_arc)
{
    std::array<nori::math::transform, 2> from{nori::math::transform::identity, nori::math::transform::identity};
    std::array<nori::math::transform, 2> to{
        nori::math::transform{{4.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -0.8660254f, -0.5f}, {3.0f, 1.0f, 1.0f}},
        nori::math::transform{{0.0f, 8.0f, 2.0f}, {}, {1.0f, 1.0f, 1.0f}}
    };
    nori::animation::blend(from, to, 0.5f, from);
    EXPECT_EQ(from[0].position, (nori::math::vec3{2.0f, 0.0f, 0.0f}));
    EXPECT_EQ(from[0].scale, (nori::math::vec3{2.0f, 1.0f, 1.0f}));
    EXPECT_NEAR(from[0].rotation.z, 0.5f, 1e-5f);
    EXPECT_NEAR(from[0].rotation.w, 0.8660254f, 1e-5f);
    EXPECT_EQ(from[1].position, (nori::math::vec3{0.0f, 4.0f, 1.0f}));
    nori::animation::blend(from, to, 0.5f, to);
    EXPECT_EQ(to[1].position, (nori::math::vec3{0.0f, 6.0f, 1.5f}));
}

TEST(blending_test, mask_selects_nodes_and_preserves_endpoint_rotations)
{
    constexpr nori::math::transform target{{4.0f, 0.0f, 0.0f}, -nori::math::quat::identity, {3.0f, 1.0f, 1.0f}};
    constexpr std::array<nori::math::transform, 3> from{nori::math::transform::identity, nori::math::transform::identity, nori::math::transform::identity};
    std::array<nori::math::transform, 3> to{target, target, target};
    constexpr std::array<float, 3> mask{0.0f, 0.5f, 1.0f};
    nori::animation::blend(from, to, 1.0f, mask, to);
    EXPECT_EQ(to[0], from[0]);
    EXPECT_EQ(to[1].position.x, 2.0f);
    EXPECT_EQ(to[1].scale.x, 2.0f);
    EXPECT_EQ(to[2], target);
}

TEST(blending_test, mask_multiplies_the_overall_weight)
{
    std::array<nori::math::transform, 1> from{nori::math::transform::identity};
    constexpr std::array<nori::math::transform, 1> to{nori::math::transform{{8.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -0.8660254f, -0.5f}, {5.0f, 1.0f, 1.0f}}};
    constexpr std::array<float, 1> mask{0.5f};
    nori::animation::blend(from, to, 0.5f, mask, from);
    EXPECT_EQ(from[0].position.x, 2.0f);
    EXPECT_EQ(from[0].scale.x, 2.0f);
    EXPECT_NEAR(from[0].rotation.z, 0.258819f, 1e-5f);
    EXPECT_NEAR(from[0].rotation.w, 0.965926f, 1e-5f);
}

TEST(blending_test, additive_recovers_the_source_pose_from_a_rotated_reference_with_zero_scale)
{
    constexpr std::array<nori::math::transform, 1> reference{nori::math::transform{{3.0f, -1.0f, 2.0f}, {0.7071068f, 0.0f, 0.0f, 0.7071068f}, {0.0f, 2.0f, 1.0f}}};
    constexpr std::array<nori::math::transform, 1> source{nori::math::transform{{5.0f, -5.0f, 2.0f}, {-0.5f, 0.5f, -0.5f, -0.5f}, {1.0f, 1.0f, 1.0f}}};
    std::array<nori::math::transform, 1> pose{source};
    nori::animation::make_additive(reference, pose, pose);
    EXPECT_EQ(pose[0].position, (nori::math::vec3{2.0f, -4.0f, 0.0f}));
    EXPECT_EQ(pose[0].scale, (nori::math::vec3{1.0f, -1.0f, 0.0f}));
    EXPECT_NEAR(pose[0].rotation.z, 0.7071068f, 1e-5f);
    EXPECT_NEAR(pose[0].rotation.w, 0.7071068f, 1e-5f);

    nori::animation::apply_additive(reference, pose, 1.0f, pose);
    EXPECT_EQ(pose[0].position, source[0].position);
    EXPECT_EQ(pose[0].scale, source[0].scale);
    EXPECT_NEAR(std::abs(nori::math::dot(pose[0].rotation, source[0].rotation)), 1.0f, 1e-5f);
}

TEST(blending_test, applies_a_weighted_local_rotation_to_a_different_base_in_place)
{
    constexpr std::array<nori::math::transform, 1> reference{nori::math::transform::identity};
    constexpr std::array<nori::math::transform, 1> source{nori::math::transform{{4.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -0.7071068f, -0.7071068f}, {1.0f, 3.0f, 1.0f}}};
    std::array<nori::math::transform, 1> additive{};
    nori::animation::make_additive(reference, source, additive);

    std::array<nori::math::transform, 1> base{nori::math::transform{{1.0f, 2.0f, 3.0f}, {0.0f, 0.7071068f, 0.0f, 0.7071068f}, {2.0f, 3.0f, 4.0f}}};
    nori::animation::apply_additive(base, additive, 0.5f, base);
    EXPECT_EQ(base[0].position, (nori::math::vec3{3.0f, 2.0f, 3.0f}));
    EXPECT_EQ(base[0].scale, (nori::math::vec3{2.0f, 4.0f, 4.0f}));
    const nori::math::vec3 direction{nori::math::rotate(base[0].rotation, {1.0f, 0.0f, 0.0f})};
    EXPECT_NEAR(direction.x, 0.0f, 1e-5f);
    EXPECT_NEAR(direction.y, 0.7071068f, 1e-5f);
    EXPECT_NEAR(direction.z, -0.7071068f, 1e-5f);
}

TEST(blending_test, unchanged_nodes_have_neutral_deltas)
{
    constexpr std::array<nori::math::transform, 2> base{nori::math::transform::identity, nori::math::transform{{}, -nori::math::quat::identity, {2.0f, 1.0f, 1.0f}}};
    std::array<nori::math::transform, 2> additive{};
    nori::animation::make_additive(base, base, additive);
    EXPECT_EQ(additive[0], nori::math::transform{});
    EXPECT_EQ(additive[1], nori::math::transform{});
    nori::animation::apply_additive(base, additive, 1.0f, additive);
    EXPECT_EQ(additive, base);
}

TEST(blending_test, zero_weight_preserves_the_base_pose)
{
    constexpr std::array<nori::math::transform, 1> base{nori::math::transform{{}, -nori::math::quat::identity, {2.0f, 1.0f, 1.0f}}};
    std::array<nori::math::transform, 1> additive{nori::math::transform{{4.0f, 0.0f, 0.0f}, {}, {}}};
    nori::animation::apply_additive(base, additive, 0.0f, additive);
    EXPECT_EQ(additive, base);
}
} // namespace
