#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/animation.hpp>
#include <nori/asset.hpp>
#include <nori/resource.hpp>

#include "asset_test_helpers.hpp"

namespace
{
class model_test : public nori_test::asset_test_base
{
};

std::filesystem::path write_transformed_glb(const std::filesystem::path& directory)
{
    std::string json{R"({
        "asset":{"version":"2.0"},
        "buffers":[{"byteLength":36}],
        "bufferViews":[{"buffer":0,"byteLength":36}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,1],"max":[1,1,1]}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0}},{"attributes":{"POSITION":0}}]}],
        "nodes":[{"mesh":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,1,2,3,1]}]
    })"};
    while (json.size() % 4)
    {
        json += ' ';
    }
    const std::uint32_t size{static_cast<std::uint32_t>(json.size())};
    const std::array<std::uint32_t, 5> header{0x46546C67, 2, 28 + size + 36, size, 0x4E4F534A};
    const std::array<std::uint32_t, 2> chunk{36, 0x004E4942};
    const std::array<float, 9> points{0, 0, 1, 1, 0, 1, 0, 1, 1};
    std::string glb{reinterpret_cast<const char*>(header.data()), sizeof(header)};
    glb += json;
    glb.append(reinterpret_cast<const char*>(chunk.data()), sizeof(chunk));
    glb.append(reinterpret_cast<const char*>(points.data()), sizeof(points));
    const std::filesystem::path file{directory / "model.glb"};
    nori_test::write_text(file, glb);
    return file;
}

std::filesystem::path write_animation_gltf(const std::filesystem::path& directory)
{
    const std::filesystem::path file{directory / "clips.gltf"};
    const std::array<float, 26> data{
        0, 1,
        1, 1, 1, 3, 3, 3,
        0, 0, 0, 0, 0, 0, 0, 0, 4,
        0, 0, 0, 0, 0, 2, 0, 0, 0
    };
    nori_test::write_text(directory / "channels.bin", {reinterpret_cast<const char*>(data.data()), sizeof(data)});
    nori_test::write_text(file, R"({
        "asset":{"version":"2.0"},
        "nodes":[{"translation":[1,2,3]}],
        "buffers":[{"uri":"channels.bin","byteLength":104}],
        "bufferViews":[{"buffer":0,"byteLength":104}],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":0,"byteOffset":8,"componentType":5126,"count":2,"type":"VEC3"},
            {"bufferView":0,"byteOffset":32,"componentType":5126,"count":6,"type":"VEC3"}
        ],
        "animations":[
            {"samplers":[{"input":0,"output":1,"interpolation":"STEP"}],
             "channels":[{"sampler":0,"target":{"node":0,"path":"scale"}}]},
            {"samplers":[{"input":0,"output":2,"interpolation":"CUBICSPLINE"}],
             "channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}]}
        ]
    })");
    return file;
}

TEST_F(model_test, cook_glb_converts_coordinates)
{
    const std::filesystem::path file{write_transformed_glb(directory_)};
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    EXPECT_FLOAT_EQ(cooked->nodes.at(0).local_transform.position.z, -3.f);
    const nori::resource::model::mesh& geometry{cooked->meshes.at(0)};
    EXPECT_FLOAT_EQ(geometry.vertices.at(0).position.z, -1.f);
    EXPECT_FLOAT_EQ(geometry.vertices.at(0).normal.z, -1.f);
}

TEST_F(model_test, cook_glb_reverses_triangle_winding)
{
    const std::filesystem::path file{write_transformed_glb(directory_)};
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    EXPECT_EQ(cooked->meshes.at(0).indices, (std::vector<std::uint32_t>{0, 2, 1, 3, 5, 4}));
}

TEST_F(model_test, cook_glb_preserves_primitive_ranges)
{
    const std::filesystem::path file{write_transformed_glb(directory_)};
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->meshes.size(), 1u);
    const nori::resource::model::mesh& geometry{cooked->meshes.at(0)};
    EXPECT_EQ(geometry.primitives.at(1).first_index, 3u);
    EXPECT_FALSE(geometry.primitives.at(0).material_index);
}

TEST_F(model_test, preserves_node_order_when_parents_already_precede_children)
{
    const std::filesystem::path file{directory_ / "ordered.gltf"};
    nori_test::write_text(file, R"({
        "asset":{"version":"2.0"},
        "nodes":[{"name":"root","children":[3,1]},{"name":"first"},{"name":"other"},{"name":"second"}]
    })");
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->nodes.size(), 4u);
    EXPECT_EQ(cooked->nodes[0].name, "root");
    EXPECT_EQ(cooked->nodes[1].name, "first");
    EXPECT_EQ(cooked->nodes[2].name, "other");
    EXPECT_EQ(cooked->nodes[3].name, "second");
    EXPECT_EQ(cooked->nodes[3].parent_index, 0u);
}

TEST_F(model_test, orders_ancestors_before_children_and_remaps_joints_and_animation_channels)
{
    const std::filesystem::path file{directory_ / "skinned.gltf"};
    constexpr std::array<float, 9> positions{0, 0, 0, 1, 0, 0, 0, 1, 0};
    constexpr std::array<std::uint8_t, 12> joints{0, 1, 2, 0, 1, 2, 0, 0, 2, 0, 1, 0};
    constexpr std::array<float, 20> values{
        1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0,
        0, 1,
        0, 2, 0, 0, 6, 0
    };
    std::string data{reinterpret_cast<const char*>(positions.data()), sizeof(positions)};
    data.append(reinterpret_cast<const char*>(joints.data()), sizeof(joints));
    data.append(reinterpret_cast<const char*>(values.data()), sizeof(values));
    nori_test::write_text(directory_ / "skinned.bin", data);
    nori_test::write_text(file, R"({
        "asset":{"version":"2.0"},
        "nodes":[
            {"name":"hand"},
            {"name":"mesh","mesh":0,"skin":0},
            {"name":"root","children":[3],"translation":[1,0,0]},
            {"name":"arm","children":[0,4],"translation":[0,3,0]},
            {"name":"sibling","translation":[2,0,0]}
        ],
        "buffers":[{"uri":"skinned.bin","byteLength":128}],
        "bufferViews":[
            {"buffer":0,"byteLength":36},
            {"buffer":0,"byteOffset":36,"byteLength":12},
            {"buffer":0,"byteOffset":48,"byteLength":48},
            {"buffer":0,"byteOffset":96,"byteLength":32}
        ],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},
            {"bufferView":2,"componentType":5126,"count":3,"type":"VEC4"},
            {"bufferView":3,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":3,"byteOffset":8,"componentType":5126,"count":2,"type":"VEC3"}
        ],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2}}]}],
        "skins":[{"joints":[0,2,3]}],
        "animations":[{
            "samplers":[{"input":3,"output":4}],
            "channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}]
        }]
    })");

    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->nodes.size(), 5u);
    const nori::resource::model::skin& skin{cooked->skins.at(0)};
    ASSERT_EQ(skin.joints.size(), 3u);
    const std::uint32_t hand{skin.joints[0].node_index};
    const std::uint32_t root{skin.joints[1].node_index};
    const std::uint32_t arm{skin.joints[2].node_index};
    EXPECT_EQ(cooked->nodes.at(hand).name, "hand");
    EXPECT_EQ(cooked->nodes.at(root).name, "root");
    EXPECT_EQ(cooked->nodes.at(arm).name, "arm");
    EXPECT_EQ(cooked->nodes[hand].parent_index, arm);
    EXPECT_EQ(cooked->nodes[arm].parent_index, root);
    EXPECT_LT(root, arm);
    EXPECT_LT(arm, hand);
    EXPECT_EQ(cooked->meshes.at(0).vertices.at(1).joint_indices[0], 1u);
    const auto sibling{std::ranges::find(cooked->nodes, "sibling", &nori::resource::model::node::name)};
    ASSERT_NE(sibling, cooked->nodes.end());
    EXPECT_EQ(sibling->parent_index, arm);
    const auto mesh{std::ranges::find(cooked->nodes, "mesh", &nori::resource::model::node::name)};
    ASSERT_NE(mesh, cooked->nodes.end());
    EXPECT_EQ(mesh->mesh_index, 0u);
    EXPECT_EQ(mesh->skin_index, 0u);

    const nori::resource::model::animation& clip{cooked->animations.at(0)};
    std::array<nori::math::transform, 5> pose{};
    std::array<nori::math::mat4, 5> globals{};
    std::array<nori::math::mat4, 3> matrices{};
    for (const double time : {0.0, 0.5, 1.0})
    {
        nori::animation::sample(clip, time, pose);
        nori::animation::compute_global_transforms(cooked->nodes, pose, globals);
        nori::animation::compute_skinning_matrices(skin, globals, matrices);
        EXPECT_FLOAT_EQ(matrices[0].m41, 1.0f);
        EXPECT_FLOAT_EQ(matrices[0].m42, 5.0f + static_cast<float>(time) * 4.0f);
        EXPECT_FLOAT_EQ(matrices[1].m42, 0.0f);
        EXPECT_FLOAT_EQ(matrices[2].m42, 3.0f);
    }
}

TEST_F(model_test, keeps_unnamed_animation_until_storage)
{
    const auto cooked{nori::asset::cook_model(write_animation_gltf(directory_))};
    ASSERT_TRUE(cooked);
    EXPECT_TRUE(cooked->animations.at(0).name.empty());
}

TEST_F(model_test, samples_step_animation_channel)
{
    const std::filesystem::path file{write_animation_gltf(directory_)};
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->animations.size(), 2u);
    const nori::resource::model::animation& step{cooked->animations[0]};
    EXPECT_FLOAT_EQ(step.local_transforms.at(29).scale.x, 1.f);
    EXPECT_FLOAT_EQ(step.local_transforms.at(30).scale.x, 3.f);
    EXPECT_FLOAT_EQ(step.local_transforms.at(30).position.z, -3.f);
}

TEST_F(model_test, samples_cubic_spline_animation_channel)
{
    const std::filesystem::path file{write_animation_gltf(directory_)};
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->animations.size(), 2u);
    EXPECT_FLOAT_EQ(cooked->animations[1].local_transforms.at(15).position.z, -1.5f);
}

TEST_F(model_test, rejects_unsupported_model_extension)
{
    EXPECT_EQ(nori::asset::cook_model(directory_ / "old.fbx").error().code, nori::asset::error_code::unsupported_format);
}

TEST_F(model_test, rejects_invalid_buffer_uri)
{
    const std::filesystem::path file{directory_ / "bad.gltf"};
    nori_test::write_text(file, R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"data:application/octet-stream;base64,AA=="}]})");
    EXPECT_EQ(nori::asset::cook_model(file).error().code, nori::asset::error_code::invalid_format);
}

TEST_F(model_test, rejects_missing_external_buffer)
{
    const std::filesystem::path file{directory_ / "bad.gltf"};
    nori_test::write_text(file, R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"missing.bin"}]})");
    EXPECT_EQ(nori::asset::cook_model(file).error().code, nori::asset::error_code::io_failure);
}

TEST_F(model_test, rejects_corrupt_jpeg_texture)
{
    const std::filesystem::path file{directory_ / "bad.gltf"};
    nori_test::write_text(file, R"({"asset":{"version":"2.0"},"images":[{"uri":"data:image/jpeg;base64,/9j/"}],"textures":[{"source":0}],"materials":[{"emissiveTexture":{"index":0}}]})");
    EXPECT_EQ(nori::asset::cook_model(file).error().code, nori::asset::error_code::invalid_format);
}

TEST_F(model_test, rejects_unsupported_texture_image_format)
{
    const std::filesystem::path file{directory_ / "bad.gltf"};
    nori_test::write_text(file, R"({"asset":{"version":"2.0"},"images":[{"uri":"data:image/webp;base64,UklGRh4AAABXRUJQVlA4TBEAAAAvAAAAAAfQ//73v/+BiOh/AAA="}],"textures":[{"source":0}],"materials":[{"emissiveTexture":{"index":0}}]})");
    EXPECT_EQ(nori::asset::cook_model(file).error().code, nori::asset::error_code::unsupported_format);
}

TEST_F(model_test, rejects_truncated_glb)
{
    const std::filesystem::path file{write_transformed_glb(directory_)};
    std::filesystem::resize_file(file, std::filesystem::file_size(file) - 1);
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_FALSE(cooked);
    EXPECT_EQ(cooked.error().code, nori::asset::error_code::invalid_format);
}

TEST_F(model_test, cook_model_decodes_external_jpeg_texture)
{
    nori_test::write_text(directory_ / "red.jpg", {reinterpret_cast<const char*>(nori_test::red_jpeg.data()), nori_test::red_jpeg.size()});
    const std::filesystem::path file{directory_ / "jpeg.gltf"};
    nori_test::write_text(file, R"({
        "asset":{"version":"2.0"},
        "images":[{"uri":"red.jpg"}],
        "textures":[{"source":0}],
        "materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}]
    })");
    const auto cooked{nori::asset::cook_model(file)};
    ASSERT_TRUE(cooked);
    ASSERT_EQ(cooked->textures.size(), 1u);
    const nori::resource::image& texture{cooked->textures.front()};
    EXPECT_EQ(texture.format, nori::resource::image_format::bc7_unorm_srgb);
    EXPECT_EQ(texture.width, 4u);
    EXPECT_EQ(texture.height, 2u);
    EXPECT_EQ(texture.mip_levels, 3u);
}
} // namespace
