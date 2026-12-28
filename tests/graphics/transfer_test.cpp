#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

#include "graphics_test_helpers.hpp"

namespace
{
class transfer_test : public graphics_test_base
{
};

TEST_F(transfer_test, rejects_invalid_regions_usage_and_upload_sizes)
{
    const nori::graphics::unique_texture_handle source{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 2, 1, nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination | nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle destination{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination | nori::graphics::texture_usage::render_target})};
    const nori::graphics::unique_texture_handle other_format{nori::graphics::create_texture({nori::graphics::texture_format::r8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::copy_destination})};
    const nori::graphics::unique_texture_handle sampled_only{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(source);
    ASSERT_TRUE(destination);
    ASSERT_TRUE(other_format);
    ASSERT_TRUE(sampled_only);

    constexpr nori::graphics::texture_region pixel{0, 0, 1, 1};
    constexpr std::array green{std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255}};
    const std::unexpected<nori::graphics::error_code> invalid{nori::graphics::error_code::invalid_argument};
    ASSERT_TRUE(nori::graphics::begin_frame());
    EXPECT_EQ(nori::graphics::update(source.get(), pixel, {green, 3}), invalid);
    EXPECT_EQ(nori::graphics::update(source.get(), {0, 0, 1, 2}, {green, 4}), invalid);
    EXPECT_EQ(nori::graphics::update(sampled_only.get(), pixel, {green, 4}), invalid);
    EXPECT_EQ(nori::graphics::copy(source.get(), pixel, destination.get(), {0, 0, 2, 1}), invalid);
    EXPECT_EQ(nori::graphics::copy(source.get(), pixel, source.get(), pixel), invalid);
    EXPECT_EQ(nori::graphics::copy(source.get(), pixel, other_format.get(), pixel), invalid);
    EXPECT_EQ(nori::graphics::copy(source.get(), {3, 0, 2, 1, 1}, destination.get(), {0, 0, 2, 1}), invalid);
    EXPECT_EQ(nori::graphics::blit(destination.get(), pixel, destination.get(), pixel), invalid);
    EXPECT_EQ(nori::graphics::blit(source.get(), pixel, sampled_only.get(), pixel), invalid);
    EXPECT_FALSE(nori::graphics::readback(source.get(), {0, 0, 1, 1, 2}));
    EXPECT_FALSE(nori::graphics::readback(sampled_only.get(), pixel));

    ASSERT_TRUE(nori::graphics::update(source.get(), pixel, {green, 4}));
    ASSERT_TRUE(nori::graphics::copy(source.get(), pixel, destination.get(), pixel));
    ASSERT_TRUE(nori::graphics::blit(source.get(), pixel, destination.get(), {1, 0, 1, 1}, nori::graphics::blit_filter::point));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(destination.get(), {0, 0, 2, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 8u);
    EXPECT_TRUE(std::ranges::equal(std::span{pixels.value.data}.first(4), green));
    EXPECT_TRUE(std::ranges::equal(std::span{pixels.value.data}.last(4), green));
}

TEST_F(transfer_test, rejects_unsupported_depth_and_multisample_transfers)
{
    const nori::graphics::unique_texture_handle depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 4, 4, 1, 1, nori::graphics::texture_usage::depth_stencil | nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination})};
    const nori::graphics::unique_texture_handle multisampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 4, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination})};
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(depth);
    ASSERT_TRUE(multisampled);
    ASSERT_TRUE(color);

    constexpr nori::graphics::texture_region pixel{0, 0, 1, 1};
    constexpr std::array<std::byte, 4> data{};
    const std::unexpected<nori::graphics::error_code> unsupported{nori::graphics::error_code::unsupported};
    EXPECT_FALSE(nori::graphics::readback(depth.get(), pixel));
    EXPECT_FALSE(nori::graphics::readback(multisampled.get(), pixel));
    EXPECT_EQ(nori::graphics::update(depth.get(), pixel, {data, 4}), unsupported);
    EXPECT_EQ(nori::graphics::update(multisampled.get(), pixel, {data, 4}), unsupported);
    EXPECT_EQ(nori::graphics::copy(color.get(), pixel, depth.get(), pixel), unsupported);
    EXPECT_EQ(nori::graphics::copy(color.get(), pixel, multisampled.get(), pixel), unsupported);
    EXPECT_EQ(nori::graphics::blit(color.get(), pixel, depth.get(), pixel), unsupported);
    EXPECT_EQ(nori::graphics::blit(color.get(), pixel, multisampled.get(), pixel), unsupported);
}

TEST_F(transfer_test, returns_independent_tightly_packed_results_for_a_partial_readback)
{
    const nori::graphics::unique_texture_handle texture{nori::graphics::create_texture({nori::graphics::texture_format::r8_unorm, 512, 64, 2, 1, nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(texture);
    constexpr nori::graphics::texture_region region{17, 9, 3, 2, 1};
    constexpr std::array padded{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{0}, std::byte{4}, std::byte{5}, std::byte{6}};
    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(texture.get(), region, {padded, 4}));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(texture.get(), region)};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    constexpr std::array expected{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}, std::byte{6}};
    nori::graphics::readback_result first{nori::graphics::poll(request.get())};
    ASSERT_EQ(first.status, nori::graphics::readback_status::ready);
    EXPECT_EQ(first.value.row_pitch, 3u);
    ASSERT_TRUE(std::ranges::equal(first.value.data, expected));
    first.value.data.front() = std::byte{0};
    const nori::graphics::readback_result second{nori::graphics::poll(request.get())};
    ASSERT_EQ(second.status, nori::graphics::readback_status::ready);
    EXPECT_TRUE(std::ranges::equal(second.value.data, expected));
}

TEST_F(transfer_test, reports_compressed_readback_size_in_pixels)
{
    constexpr nori::graphics::texture_desc desc{nori::graphics::texture_format::bc5_unorm, 12, 12, 2, 1, nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination};
    const nori::graphics::unique_texture_handle texture{nori::graphics::create_texture(desc)};
    const nori::graphics::unique_texture_handle copied{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(texture);
    ASSERT_TRUE(copied);

    std::array<std::byte, 64> blocks;
    for (std::size_t i{0}; i < blocks.size(); ++i)
    {
        blocks[i] = std::byte{static_cast<unsigned char>(i + 1)};
    }

    constexpr nori::graphics::texture_region mip{0, 0, 6, 6, 1};
    constexpr nori::graphics::texture_region edge_region{4, 0, 2, 6, 1};
    std::array<std::byte, 32> edge_blocks;
    edge_blocks.fill(std::byte{143});
    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(texture.get(), mip, {blocks, 32}));
    ASSERT_TRUE(nori::graphics::update(texture.get(), edge_region, {edge_blocks, 16}));
    ASSERT_TRUE(nori::graphics::copy(texture.get(), mip, copied.get(), mip));
    EXPECT_FALSE(nori::graphics::readback(texture.get(), {1, 0, 4, 4, 1}));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(copied.get(), mip)};
    const nori::graphics::unique_readback_handle edge{nori::graphics::readback(copied.get(), edge_region)};
    ASSERT_TRUE(request);
    ASSERT_TRUE(edge);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    std::ranges::copy(std::span{edge_blocks}.first(16), blocks.begin() + 16);
    std::ranges::copy(std::span{edge_blocks}.last(16), blocks.begin() + 48);
    const nori::graphics::readback_result full_mip{nori::graphics::poll(request.get())};
    ASSERT_EQ(full_mip.status, nori::graphics::readback_status::ready);
    EXPECT_EQ(full_mip.value.width, 6u);
    EXPECT_EQ(full_mip.value.height, 6u);
    EXPECT_EQ(full_mip.value.row_pitch, 32u);
    EXPECT_TRUE(std::ranges::equal(full_mip.value.data, blocks));

    const nori::graphics::readback_result partial{nori::graphics::poll(edge.get())};
    ASSERT_EQ(partial.status, nori::graphics::readback_status::ready);
    EXPECT_EQ(partial.value.width, 2u);
    EXPECT_EQ(partial.value.height, 6u);
    EXPECT_EQ(partial.value.row_pitch, 16u);
    EXPECT_TRUE(std::ranges::equal(partial.value.data, edge_blocks));
}
} // namespace
