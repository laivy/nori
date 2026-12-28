#include <array>
#include <cstddef>

#include "graphics_test_helpers.hpp"

namespace
{
class resolve_test : public graphics_test_base
{
};

TEST_F(resolve_test, preserves_partial_sample_coverage)
{
    const nori::graphics::unique_texture_handle msaa_color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 4, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(msaa_color);
    const nori::graphics::unique_texture_handle resolved_color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(resolved_color);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array targets{nori::graphics::render_target_desc{msaa_color.get(), {nori::graphics::begin_op::clear, {.color = {0.0f, 0.0f, 0.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->draw_rect({.position = {2.0f, 1.0f}, .size = {6.5f, 6.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    ASSERT_TRUE(nori::graphics::resolve(msaa_color.get(), resolved_color.get()));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(resolved_color.get(), {7, 4, 3, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 12u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    const unsigned edge_red{std::to_integer<unsigned>(pixels.value.data[4])};
    EXPECT_GT(edge_red, 0u);
    EXPECT_LT(edge_red, 255u);
    EXPECT_EQ(pixels.value.data[8], std::byte{0});
}

TEST_F(resolve_test, rejects_incompatible_textures)
{
    const nori::graphics::unique_texture_handle msaa_color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 4, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(msaa_color);
    const nori::graphics::unique_texture_handle single_sample{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(single_sample);
    const nori::graphics::unique_texture_handle different_size{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 8, 8, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(different_size);
    const nori::graphics::unique_texture_handle different_format{nori::graphics::create_texture({nori::graphics::texture_format::rgba16_float, 16, 8, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(different_format);

    EXPECT_EQ(nori::graphics::resolve(single_sample.get(), single_sample.get()), std::unexpected{nori::graphics::error_code::invalid_argument});
    EXPECT_EQ(nori::graphics::resolve(msaa_color.get(), msaa_color.get()), std::unexpected{nori::graphics::error_code::invalid_argument});
    EXPECT_EQ(nori::graphics::resolve(msaa_color.get(), different_size.get()), std::unexpected{nori::graphics::error_code::invalid_argument});
    EXPECT_EQ(nori::graphics::resolve(msaa_color.get(), different_format.get()), std::unexpected{nori::graphics::error_code::invalid_argument});
}
} // namespace
