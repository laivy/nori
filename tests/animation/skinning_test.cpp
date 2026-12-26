#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <nori/animation.hpp>

namespace
{
TEST(skinning_test, local_matrix_precedes_the_parent_including_nonuniform_scale)
{
    std::array<nori::resource::model::node, 3> nodes{};
    nodes[1].parent_index = 0;
    nodes[2].parent_index = 1;
    const std::array<nori::math::transform, 3> pose{
        nori::math::transform{{10.0f, 1.0f, 0.0f}, {}, {2.0f, 3.0f, 1.0f}},
        nori::math::transform{{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.70710678f, 0.70710678f}, {1.0f, 1.0f, 1.0f}},
        nori::math::transform{{2.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}}
    };
    std::array<nori::math::mat4, 3> globals{};
    nori::animation::compute_global_transforms(nodes, pose, globals);
    const nori::math::vec3 point{nori::math::transform_point({}, globals[2])};
    EXPECT_NEAR(point.x, 12.0f, 1e-5f);
    EXPECT_NEAR(point.y, 7.0f, 1e-5f);
    EXPECT_NEAR(point.z, 0.0f, 1e-5f);
}

TEST(skinning_test, computes_multiple_roots_and_shared_parents_in_node_order)
{
    std::array<nori::resource::model::node, 6> nodes{};
    nodes[1].parent_index = 0;
    nodes[3].parent_index = 1;
    nodes[4].parent_index = 1;
    nodes[5].parent_index = 2;
    std::array<nori::math::transform, 6> pose{};
    for (std::size_t i{0}; i < pose.size(); ++i)
    {
        pose[i] = nori::math::transform::identity;
        pose[i].position.x = static_cast<float>(i + 1);
    }
    std::array<nori::math::mat4, 6> globals{};
    nori::animation::compute_global_transforms(nodes, pose, globals);
    constexpr std::array<float, 6> expected{1.0f, 3.0f, 3.0f, 7.0f, 8.0f, 9.0f};
    for (std::size_t i{0}; i < globals.size(); ++i)
    {
        EXPECT_EQ(globals[i], nori::math::translation_matrix({expected[i], 0.0f, 0.0f}));
    }
}

TEST(skinning_test, deep_chain_is_evaluated_without_recursion)
{
    constexpr std::size_t count{16384};
    std::vector<nori::resource::model::node> nodes(count);
    for (std::size_t i{1}; i < count; ++i)
    {
        nodes[i].parent_index = static_cast<std::uint32_t>(i - 1);
    }
    const std::vector<nori::math::transform> pose(count, nori::math::transform{{1.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}});
    std::vector<nori::math::mat4> globals(count);
    nori::animation::compute_global_transforms(nodes, pose, globals);
    EXPECT_FLOAT_EQ(globals.front().m41, 1.0f);
    EXPECT_FLOAT_EQ(globals.back().m41, static_cast<float>(count));
}

TEST(skinning_test, skinning_applies_inverse_bind_before_joint_transform_in_skin_order)
{
    const std::array<nori::math::mat4, 3> globals{
        nori::math::translation_matrix({3.0f, 1.0f, 2.0f}),
        nori::math::mat4::identity,
        nori::math::scale_matrix({2.0f, 3.0f, 1.0f})
    };
    const nori::resource::model::skin skin{.joints = {{2, nori::math::translation_matrix({-1.0f, -1.0f, 0.0f})}, {0, nori::math::translation_matrix({-3.0f, -1.0f, -2.0f})}}};
    std::array<nori::math::mat4, 2> matrices{};
    nori::animation::compute_skinning_matrices(skin, globals, matrices);
    EXPECT_EQ(nori::math::transform_point({4.0f, 2.0f, 1.0f}, matrices[0]), (nori::math::vec3{6.0f, 3.0f, 1.0f}));
    EXPECT_EQ(matrices[1], nori::math::mat4::identity);
}

TEST(skinning_test, sampled_and_blended_pose_produces_model_space_skinning_matrices)
{
    std::array<nori::resource::model::node, 2> nodes{};
    nodes[1].parent_index = 0;
    nodes[0].local_transform = {{0.0f, 2.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}};
    nodes[1].local_transform = {{1.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}};
    const nori::resource::model::animation clip{
        .frames_per_second = 1.0f,
        .frame_count = 2,
        .local_transforms = {
            nodes[0].local_transform, nodes[1].local_transform,
            {{0.0f, 6.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}},
            {{9.0f, 0.0f, 0.0f}, {}, {1.0f, 1.0f, 1.0f}}
        }
    };
    const nori::resource::model::skin skin{.joints = {{1, nori::math::translation_matrix({-1.0f, -2.0f, 0.0f})}}};
    std::array<nori::math::transform, 2> rest{};
    std::array<nori::math::transform, 2> pose{};
    std::array<nori::math::mat4, 2> globals{};
    std::array<nori::math::mat4, 1> matrices{};
    nori::animation::rest_pose(nodes, rest);
    nori::animation::sample(clip, 0.5, pose);
    nori::animation::blend(rest, pose, 0.5f, pose);
    nori::animation::compute_global_transforms(nodes, pose, globals);
    nori::animation::compute_skinning_matrices(skin, globals, matrices);
    EXPECT_EQ(matrices[0], nori::math::translation_matrix({2.0f, 1.0f, 0.0f}));
}
} // namespace
