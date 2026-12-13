#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <nori/asset.hpp>
#include <nori/resource.hpp>

#include "../resource/resource_test_helpers.hpp"

namespace
{
class model_test : public resource_test_base
{
};

void write_text(const std::filesystem::path& path, std::string_view value)
{
    std::ofstream output{path, std::ios::binary};
    output.write(value.data(), static_cast<std::streamsize>(value.size()));
}

std::optional<nori::resource::model> decode_model(const nori::asset::cooked_model& cooked)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::result<nori::resource::handle> target{nori::resource::create(root, "model", cooked.manifest)};
    if (!target)
    {
        ADD_FAILURE() << "model creation failed";
        EXPECT_TRUE(nori::resource::remove(root));
        return std::nullopt;
    }
    const auto meshes{nori::resource::create(*target, "mesh", nori::resource::empty)};
    const auto textures{nori::resource::create(*target, "texture", nori::resource::empty)};
    const auto animations{nori::resource::create(*target, "animation", nori::resource::empty)};
    if (!meshes || !textures || !animations)
    {
        ADD_FAILURE() << "model child creation failed";
        EXPECT_TRUE(nori::resource::remove(root));
        return std::nullopt;
    }
    for (const auto& mesh : cooked.meshes)
    {
        EXPECT_TRUE(nori::resource::create(*meshes, mesh.name, mesh.binary));
    }
    for (const auto& texture : cooked.textures)
    {
        EXPECT_TRUE(nori::resource::create(*textures, texture.name, texture.image));
    }
    for (const auto& animation : cooked.animations)
    {
        EXPECT_TRUE(nori::resource::create(*animations, animation.name, animation.binary));
    }
    auto res{nori::resource::get<nori::resource::model>(*target)};
    EXPECT_TRUE(nori::resource::remove(root));
    if (!res)
    {
        ADD_FAILURE() << nori::resource::to_string(res.error());
        return std::nullopt;
    }
    return std::move(*res);
}

TEST_F(model_test, cook_triangle_preserves_vertex_components)
{
    const std::filesystem::path source{directory_ / "triangle.obj"};
    write_text(source,
        "o triangle\n"
        "v 1.25 2.5 3.75\n"
        "v 4.5 2.5 3.75\n"
        "v 1.25 6.5 3.75\n"
        "vn 0 0 1\n"
        "vt 0.25 0.5\n"
        "vt 0.75 0.5\n"
        "vt 0.25 1\n"
        "f 1/1/1 2/2/1 3/3/1\n");
    const auto cooked{nori::asset::cook_model(source)};
    ASSERT_TRUE(cooked);
    const std::optional<nori::resource::model> decoded{decode_model(*cooked)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->meshes.size(), 1u);
    const nori::resource::model::mesh& mesh{decoded->meshes.front()};
    ASSERT_EQ(mesh.vertices.size(), 3u);
    ASSERT_EQ(mesh.indices.size(), 3u);
    EXPECT_EQ(mesh.triangle_material_slots.size(), 1u);
    EXPECT_TRUE(mesh.joints.empty());
    constexpr std::array<std::array<float, 12>, 3> expected{{
        {1.25f, 2.5f, 3.75f, 0, 0, 1, 0, 0, 0, 1, 0.25f, 0.5f},
        {4.5f, 2.5f, 3.75f, 0, 0, 1, 0, 0, 0, 1, 0.75f, 0.5f},
        {1.25f, 6.5f, 3.75f, 0, 0, 1, 0, 0, 0, 1, 0.25f, 1},
    }};
    for (std::size_t index{0}; index < expected.size(); ++index)
    {
        const nori::resource::model::vertex& vertex{mesh.vertices[index]};
        const std::array actual{
            vertex.position.x, vertex.position.y, vertex.position.z,
            vertex.normal.x, vertex.normal.y, vertex.normal.z,
            vertex.tangent.x, vertex.tangent.y, vertex.tangent.z, vertex.tangent_sign,
            vertex.uv.x, vertex.uv.y
        };
        for (std::size_t component{0}; component < actual.size(); ++component)
        {
            EXPECT_FLOAT_EQ(actual[component], expected[index][component]);
        }
        for (std::size_t influence{0}; influence < vertex.joint_weights.size(); ++influence)
        {
            EXPECT_EQ(vertex.joint_node_indices[influence], std::numeric_limits<std::uint32_t>::max());
            EXPECT_FLOAT_EQ(vertex.joint_weights[influence], 0.0f);
        }
        EXPECT_EQ(mesh.indices[index], index);
    }
}

TEST_F(model_test, cook_fbx_converts_mirrored_up_axis)
{
    const auto cooked{nori::asset::cook_model(NORI_UFBX_AXES_PATH)};
    ASSERT_TRUE(cooked);
    const std::optional<nori::resource::model> decoded{decode_model(*cooked)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->nodes.size(), 2u);
    const nori::math::vec3& translation{decoded->nodes[1].local_transform.translation};
    EXPECT_FLOAT_EQ(translation.x, 1.0f);
    EXPECT_FLOAT_EQ(translation.y, 3.0f);
    EXPECT_FLOAT_EQ(translation.z, 2.0f);
}

TEST_F(model_test, cook_animation_matches_nodes_across_source_orderings)
{
    std::ifstream input{NORI_UFBX_SKIN_PATH, std::ios::binary};
    ASSERT_TRUE(input);
    std::string source{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    const std::string::size_type objects{source.find("Objects:  {")};
    ASSERT_NE(objects, std::string::npos);
    source.insert(objects + std::string_view{"Objects:  {"}.size(), "\n\tModel: 999999999999, \"Model::Dummy\", \"Null\" {\n\t\tVersion: 232\n\t}");
    const std::string::size_type connections{source.find("Connections:  {")};
    ASSERT_NE(connections, std::string::npos);
    source.insert(connections + std::string_view{"Connections:  {"}.size(), "\n\tC: \"OO\",999999999999,0");
    const std::filesystem::path reordered{directory_ / "reordered.fbx"};
    write_text(reordered, source);
    const std::array animations{
        nori::asset::animation_source{"one", NORI_UFBX_SKIN_PATH},
        nori::asset::animation_source{"two", reordered}
    };
    const auto cooked{nori::asset::cook_model(NORI_UFBX_SKIN_PATH, nori::asset::texture_compression_quality::quick, animations)};
    ASSERT_TRUE(cooked);
    const std::optional<nori::resource::model> decoded{decode_model(*cooked)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->animations.size(), 2u);
    const nori::resource::model::animation& first{decoded->animations[0]};
    const nori::resource::model::animation& second{decoded->animations[1]};
    EXPECT_FLOAT_EQ(first.frames_per_second, second.frames_per_second);
    EXPECT_EQ(first.frame_count, second.frame_count);
    ASSERT_EQ(first.local_transforms.size(), second.local_transforms.size());
    for (std::size_t index{0}; index < first.local_transforms.size(); ++index)
    {
        const nori::resource::model::transform& lhs{first.local_transforms[index]};
        const nori::resource::model::transform& rhs{second.local_transforms[index]};
        EXPECT_EQ(lhs.translation, rhs.translation);
        EXPECT_EQ(lhs.rotation, rhs.rotation);
        EXPECT_EQ(lhs.scale, rhs.scale);
    }
}

TEST_F(model_test, animation_sampling_uses_the_model_pose)
{
    std::ifstream input{NORI_UFBX_SKIN_PATH, std::ios::binary};
    ASSERT_TRUE(input);
    std::string source{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    const std::string::size_type bone{source.find("Model::Bone005")};
    ASSERT_NE(bone, std::string::npos);
    const std::string::size_type translation{source.find("27.136417388916", bone)};
    ASSERT_NE(translation, std::string::npos);
    source.replace(translation, std::string_view{"27.136417388916"}.size(), "900.0");
    const std::filesystem::path animation_path{directory_ / "animation.fbx"};
    write_text(animation_path, source);
    const std::array animations{nori::asset::animation_source{"idle", animation_path}};
    const auto cooked{nori::asset::cook_model(NORI_UFBX_SKIN_PATH, nori::asset::texture_compression_quality::quick, animations)};
    ASSERT_TRUE(cooked);
    const std::optional<nori::resource::model> decoded{decode_model(*cooked)};
    ASSERT_TRUE(decoded);
    const auto node{std::ranges::find(decoded->nodes, "Bone005", &nori::resource::model::node::name)};
    ASSERT_NE(node, decoded->nodes.end());
    ASSERT_EQ(decoded->animations.size(), 1u);
    const nori::resource::model::animation& clip{decoded->animations.front()};
    const auto index{static_cast<std::size_t>(node - decoded->nodes.begin())};
    ASSERT_LT(index, clip.local_transforms.size());
    const nori::resource::model::transform& sample{clip.local_transforms[index]};
    EXPECT_EQ(sample.translation, node->local_transform.translation);
    EXPECT_EQ(sample.rotation, node->local_transform.rotation);
    EXPECT_EQ(sample.scale, node->local_transform.scale);
}

TEST_F(model_test, animation_rejects_a_different_parent_hierarchy)
{
    std::ifstream input{NORI_UFBX_SKIN_PATH, std::ios::binary};
    ASSERT_TRUE(input);
    std::string source{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    const std::string old_parent{"C: \"OO\",2426744500928,2426744483392"};
    const std::string::size_type parent{source.find(old_parent)};
    ASSERT_NE(parent, std::string::npos);
    source.replace(parent, old_parent.size(), "C: \"OO\",2426744500928,2426744498736");
    const std::filesystem::path animation_path{directory_ / "animation.fbx"};
    write_text(animation_path, source);
    const std::array animations{nori::asset::animation_source{"idle", animation_path}};
    const auto mismatch{nori::asset::cook_model(NORI_UFBX_SKIN_PATH, nori::asset::texture_compression_quality::quick, animations)};
    ASSERT_FALSE(mismatch);
    EXPECT_EQ(mismatch.error().code, nori::asset::error_code::invalid_format);
}

TEST_F(model_test, animation_rejects_duplicate_node_names)
{
    std::ifstream input{NORI_UFBX_SKIN_PATH, std::ios::binary};
    ASSERT_TRUE(input);
    std::string source{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    const std::string::size_type bone_name{source.find("Model::Bone005")};
    ASSERT_NE(bone_name, std::string::npos);
    source.replace(bone_name, std::string_view{"Model::Bone005"}.size(), "Model::Bone004");
    const std::filesystem::path animation_path{directory_ / "animation.fbx"};
    write_text(animation_path, source);
    const std::array animations{nori::asset::animation_source{"idle", animation_path}};
    const auto duplicate{nori::asset::cook_model(NORI_UFBX_SKIN_PATH, nori::asset::texture_compression_quality::quick, animations)};
    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().code, nori::asset::error_code::invalid_format);
}
} // namespace
