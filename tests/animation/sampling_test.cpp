#include <array>

#include <gtest/gtest.h>

#include <nori/animation/sampling.hpp>

namespace
{
TEST(sampling_test, rest_pose_preserves_node_order_and_local_transforms)
{
    std::array<nori::resource::model::node, 2> nodes{};
    nodes[1].parent_index = 0;
    nodes[0].local_transform = {{1.0f, 2.0f, 3.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {-2.0f, 1.0f, 3.0f}};
    nodes[1].local_transform = {{5.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}};
    std::array<nori::math::transform, 2> pose{};
    nori::animation::rest_pose(nodes, pose);
    EXPECT_EQ(pose[0].position, nodes[0].local_transform.translation);
    EXPECT_EQ(pose[0].rotation, nodes[0].local_transform.rotation);
    EXPECT_EQ(pose[0].scale, nodes[0].local_transform.scale);
    EXPECT_EQ(pose[1].position, nodes[1].local_transform.translation);
    EXPECT_EQ(pose[1].rotation, nori::math::quat::identity);
}

TEST(sampling_test, one_frame_has_zero_duration_and_always_returns_the_same_pose)
{
    const nori::resource::model::animation clip{
        .frames_per_second = 30.0f,
        .frame_count = 1,
        .local_transforms = {{{2.0f, 3.0f, 4.0f}, {}, {1.0f, 1.0f, 1.0f}}}
    };
    EXPECT_DOUBLE_EQ(nori::animation::duration(clip), 0.0);
    std::array<nori::math::transform, 1> pose{};
    for (const double time : {-1.0, 0.0, 10.0})
    {
        nori::animation::sample(clip, time, pose);
        EXPECT_EQ(pose[0].position, clip.local_transforms[0].translation);
        EXPECT_EQ(pose[0].scale, clip.local_transforms[0].scale);
    }
}

TEST(sampling_test, duration_counts_intervals_and_sampling_clamps_to_endpoint_frames)
{
    const nori::resource::model::animation clip{
        .frames_per_second = 2.5f,
        .frame_count = 3,
        .local_transforms = {
            {{1.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}},
            {{3.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}},
            {{7.0f, 0.0f, 0.0f}, -nori::math::quat::identity, {1.0f, 1.0f, 1.0f}}
        }
    };
    EXPECT_DOUBLE_EQ(nori::animation::duration(clip), 0.8);
    std::array<nori::math::transform, 1> pose{};
    nori::animation::sample(clip, -0.1, pose);
    EXPECT_FLOAT_EQ(pose[0].position.x, 1.0f);
    nori::animation::sample(clip, 0.4, pose);
    EXPECT_FLOAT_EQ(pose[0].position.x, 3.0f);
    nori::animation::sample(clip, 0.6, pose);
    EXPECT_FLOAT_EQ(pose[0].position.x, 5.0f);
    nori::animation::sample(clip, nori::animation::duration(clip), pose);
    EXPECT_EQ(pose[0].rotation, clip.local_transforms.back().rotation);
    nori::animation::sample(clip, 1.0, pose);
    EXPECT_FLOAT_EQ(pose[0].position.x, 7.0f);
}

TEST(sampling_test, interpolates_each_node_between_adjacent_frames)
{
    const nori::resource::model::animation clip{
        .frames_per_second = 2.0f,
        .frame_count = 2,
        .local_transforms = {
            {{}, {}, {1.0f, 1.0f, 1.0f}},
            {{1.0f, 5.0f, 2.0f}, {}, {1.0f, 1.0f, 1.0f}},
            {{8.0f, 4.0f, -4.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {5.0f, 9.0f, 1.0f}},
            {{5.0f, 1.0f, 2.0f}, {}, {1.0f, 1.0f, 1.0f}}
        }
    };
    std::array<nori::math::transform, 3> pose{};
    pose.back() = nori::math::transform::identity;
    nori::animation::sample(clip, 0.125, pose);
    EXPECT_EQ(pose[0].position, (nori::math::vec3{2.0f, 1.0f, -1.0f}));
    EXPECT_EQ(pose[0].scale, (nori::math::vec3{2.0f, 3.0f, 1.0f}));
    const nori::math::vec3 rotated{nori::math::rotate(pose[0].rotation, {1.0f, 0.0f, 0.0f})};
    EXPECT_NEAR(rotated.x, 0.70710678f, 1e-5f);
    EXPECT_NEAR(rotated.y, 0.70710678f, 1e-5f);
    EXPECT_EQ(pose[1].position, (nori::math::vec3{2.0f, 4.0f, 2.0f}));
    EXPECT_EQ(pose[2], nori::math::transform::identity);
}
} // namespace
