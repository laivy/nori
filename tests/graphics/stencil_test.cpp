#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace
{
class stencil_test : public graphics_test_base
{
protected:
    static nori::graphics::unique_render_pipeline_handle make_pipeline(nori::graphics::stencil_desc stencil, nori::graphics::color_write_mask write_mask, std::optional<nori::graphics::depth_desc> depth = std::nullopt)
    {
        const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
        const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{stencil_ps}))};
        const std::array formats{nori::graphics::texture_format::rgba8_unorm};
        const std::array blends{nori::graphics::render_target_blend_desc{.write_mask = write_mask}};
        return nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .render_target_formats = formats, .depth_stencil_format = nori::graphics::texture_format::d24_unorm_s8_uint, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .depth = depth, .stencil = stencil, .render_target_blends = blends, .sample_count = 1});
    }

    static void expect_pixels(nori::graphics::texture_handle color, std::span<const std::byte> red_channels)
    {
        const nori::graphics::unique_readback_handle request{nori::graphics::readback(color, {0, 0, 16, 1})};
        ASSERT_TRUE(request);
        const auto frame{nori::graphics::end_frame()};
        ASSERT_TRUE(frame);
        ASSERT_TRUE(nori::graphics::wait(*frame));
        const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
        ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
        ASSERT_EQ(pixels.value.data.size(), red_channels.size() * 4);
        for (std::size_t x{0}; x < red_channels.size(); ++x)
        {
            EXPECT_EQ(pixels.value.data[x * 4], red_channels[x]) << "x = " << x;
        }
    }
};

TEST_F(stencil_test, stores_mask_when_depth_is_discarded)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::d24_unorm_s8_uint, 16, 8, 1, 1, nori::graphics::texture_usage::depth_stencil})};
    ASSERT_TRUE(target);
    constexpr nori::graphics::stencil_op_desc replace{nori::graphics::stencil_op::keep, nori::graphics::stencil_op::keep, nori::graphics::stencil_op::replace, nori::graphics::compare_op::always};
    constexpr nori::graphics::stencil_op_desc equal{nori::graphics::stencil_op::keep, nori::graphics::stencil_op::keep, nori::graphics::stencil_op::keep, nori::graphics::compare_op::equal};
    const nori::graphics::unique_render_pipeline_handle write_stencil{make_pipeline({.read_mask = 0xFF, .write_mask = 0x03, .front = replace, .back = replace}, nori::graphics::color_write_mask::none)};
    ASSERT_TRUE(write_stencil);
    const nori::graphics::unique_render_pipeline_handle test_stencil{make_pipeline({.read_mask = 0x83, .write_mask = 0, .front = equal, .back = equal}, nori::graphics::color_write_mask::all)};
    ASSERT_TRUE(test_stencil);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array write_targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::discard}, {nori::graphics::end_op::discard}}};
    const nori::graphics::render_pass_handle write_pass{nori::graphics::begin_render_pass({.render_targets = write_targets, .depth_stencil = {{target.get(), {nori::graphics::begin_op::clear, {.depth = 1.0f}}, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::discard}, {nori::graphics::end_op::store}}}})};
    nori::graphics::render_encoder* commands{nori::graphics::begin_encode(write_pass)};
    commands->set_pipeline(write_stencil.get());
    commands->set_scissor_rect({0, 0, 4, 8});
    commands->set_stencil_reference(0x81);
    commands->draw(3);
    commands->set_scissor_rect({4, 0, 4, 8});
    commands->set_stencil_reference(0x82);
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(write_pass));

    const std::array test_targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear, {.color = {0.0f, 0.0f, 1.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle test_pass{nori::graphics::begin_render_pass({.render_targets = test_targets, .depth_stencil = {{target.get(), {nori::graphics::begin_op::discard}, {nori::graphics::begin_op::load}, {nori::graphics::end_op::discard}, {nori::graphics::end_op::store}}}})};
    commands = nori::graphics::begin_encode(test_pass);
    commands->set_pipeline(test_stencil.get());
    commands->set_stencil_reference(0x41);
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(test_pass));

    std::array<std::byte, 16> red_channels{};
    std::fill_n(red_channels.begin(), 4, std::byte{255});
    expect_pixels(color.get(), red_channels);
}

TEST_F(stencil_test, clears_stencil_without_clearing_depth)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::d24_unorm_s8_uint, 16, 8, 2, 1, nori::graphics::texture_usage::depth_stencil | nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(target);
    constexpr nori::graphics::stencil_op_desc equal{nori::graphics::stencil_op::keep, nori::graphics::stencil_op::keep, nori::graphics::stencil_op::keep, nori::graphics::compare_op::equal};
    const nori::graphics::unique_render_pipeline_handle pipeline{make_pipeline({.read_mask = 0xFF, .write_mask = 0, .front = equal, .back = equal}, nori::graphics::color_write_mask::all, nori::graphics::depth_desc{false, nori::graphics::compare_op::less})};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::render_pass_handle clear_depth{nori::graphics::begin_render_pass({.depth_stencil = {{target.get(), {nori::graphics::begin_op::clear, {.depth = 1.0f}}, {nori::graphics::begin_op::discard}, {nori::graphics::end_op::store}, {nori::graphics::end_op::discard}}}})};
    ASSERT_TRUE(nori::graphics::end_render_pass(clear_depth));

    const std::array clear_targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear, {.color = {0.0f, 0.0f, 1.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle clear_stencil{nori::graphics::begin_render_pass({.render_targets = clear_targets, .depth_stencil = {{target.get(), {nori::graphics::begin_op::load}, {nori::graphics::begin_op::clear, {.stencil = 7}}, {nori::graphics::end_op::store}, {nori::graphics::end_op::store}}}})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(clear_stencil)};
    commands->set_pipeline(pipeline.get());
    commands->set_stencil_reference(7);
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(clear_stencil));

    std::array<std::byte, 16> red_channels;
    red_channels.fill(std::byte{255});
    expect_pixels(color.get(), red_channels);
}
} // namespace
