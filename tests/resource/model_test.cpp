#include <cstddef>
#include <cstdint>
#include <expected>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/resource.hpp>

#include "resource_test_helpers.hpp"

namespace
{
class model_test : public resource_test_base
{
protected:
    void SetUp() override
    {
        resource_test_base::SetUp();
        ASSERT_FALSE(HasFatalFailure());
        target_ = nori::resource::create(nori::resource::create_root(), "character", nori::resource::empty).value();
    }

    nori::resource::handle target_;
};

TEST_F(model_test, round_trips_affine_inverse_bind_matrix)
{
    const nori::math::mat4 matrix{
        1, 2, 3, 0,
        4, 5, 6, 0,
        7, 8, 9, 0,
        10, 11, 12, 1
    };
    nori::resource::model value;
    value.nodes.emplace_back();
    value.skins.push_back({.joints = {{0, matrix}}});
    ASSERT_TRUE(nori::resource::set(target_, value));
    const auto decoded{nori::resource::get<nori::resource::model>(target_)};
    ASSERT_TRUE(decoded);
    EXPECT_EQ(decoded->skins.at(0).joints.at(0).inverse_bind_matrix, matrix);
}

TEST_F(model_test, assigns_unique_names_to_unnamed_invalid_and_duplicate_clips)
{
    nori::resource::model value;
    value.nodes.emplace_back();
    for (const char* name : {"", "2", "2", "bad/name"})
    {
        value.animations.push_back({name, 30.f, 1, {{}}});
    }
    ASSERT_TRUE(nori::resource::set(target_, std::move(value)));
    const auto decoded{nori::resource::get<nori::resource::model>(target_)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->animations.size(), 4u);
    EXPECT_EQ(decoded->animations[0].name, "0");
    EXPECT_EQ(decoded->animations[1].name, "2");
    EXPECT_EQ(decoded->animations[2].name, "2_");
    EXPECT_EQ(decoded->animations[3].name, "3");
}

TEST_F(model_test, replacing_model_removes_only_reserved_subtrees)
{
    for (const char* category : {"mesh", "animation", "texture"})
    {
        const auto parent{nori::resource::create(target_, category, nori::resource::empty)};
        ASSERT_TRUE(parent);
        ASSERT_TRUE(nori::resource::create(*parent, "stale", true));
    }
    const auto metadata{nori::resource::create(target_, "metadata", true)};
    ASSERT_TRUE(metadata);
    ASSERT_TRUE(nori::resource::set(target_, nori::resource::model{}));
    EXPECT_EQ(children_of_or_fail(target_), std::vector<nori::resource::handle>{*metadata});
    EXPECT_TRUE(nori::resource::get<nori::resource::model>(target_));
}

TEST_F(model_test, invalid_replacement_preserves_manifest_and_children)
{
    nori::resource::model original;
    original.textures.push_back({nori::resource::image_format::rgba8_unorm, 1, 1, 1, {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}}});
    ASSERT_TRUE(nori::resource::set(target_, original));
    const auto texture{nori::resource::find(target_, "texture/0")};
    ASSERT_TRUE(texture);

    nori::resource::model invalid;
    invalid.nodes.push_back({.mesh_index = 0});
    EXPECT_EQ(nori::resource::set(target_, std::move(invalid)), std::unexpected{nori::resource::error_code::invalid_format});
    EXPECT_EQ(nori::resource::find(target_, "texture/0"), texture);
    const auto decoded{nori::resource::get<nori::resource::model>(target_)};
    ASSERT_TRUE(decoded);
    EXPECT_EQ(decoded->textures, original.textures);
}

TEST_F(model_test, rejects_incomplete_animation_frames)
{
    nori::resource::model value;
    value.nodes.resize(2);
    value.animations.push_back({"walk", 30.f, 1, {{}}});
    EXPECT_EQ(nori::resource::set(target_, value), std::unexpected{nori::resource::error_code::invalid_format});
}

TEST_F(model_test, requires_parents_to_precede_their_children_when_writing)
{
    nori::resource::model value;
    value.nodes.resize(2);
    for (const std::uint32_t parent : {0u, 1u, 2u})
    {
        value.nodes[0].parent_index = parent;
        EXPECT_EQ(nori::resource::set(target_, value), std::unexpected{nori::resource::error_code::invalid_format});
    }
    value.nodes[0].parent_index.reset();
    value.nodes[1].parent_index = 0;
    ASSERT_TRUE(nori::resource::set(target_, value));
    const auto decoded{nori::resource::get<nori::resource::model>(target_)};
    ASSERT_TRUE(decoded);
    EXPECT_EQ(decoded->nodes.at(1).parent_index, 0u);
}

TEST_F(model_test, rejects_a_forward_parent_reference_when_reading)
{
    nori::resource::model value;
    value.nodes.resize(2);
    ASSERT_TRUE(nori::resource::set(target_, value));
    auto manifest{nori::resource::get<nori::resource::binary>(target_)};
    ASSERT_TRUE(manifest);
    constexpr std::size_t first_parent_offset{3 * sizeof(std::uint32_t)};
    manifest->data.at(first_parent_offset) = std::byte{1};
    manifest->data.at(first_parent_offset + 1) = std::byte{0};
    manifest->data.at(first_parent_offset + 2) = std::byte{0};
    manifest->data.at(first_parent_offset + 3) = std::byte{0};
    ASSERT_TRUE(nori::resource::set(target_, std::move(*manifest)));
    const auto decoded{nori::resource::get<nori::resource::model>(target_)};
    ASSERT_FALSE(decoded);
    EXPECT_EQ(decoded.error(), nori::resource::error_code::invalid_format);
}
} // namespace
