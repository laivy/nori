#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace nori::graphics
{
namespace
{
class stencil_test : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!initialize())
        {
            GTEST_SKIP() << "graphics device unavailable";
        }
    }

    void TearDown() override
    {
        shutdown();
    }

    static unique_pipeline_handle make_pipeline(stencil_desc stencil, color_write_mask write_mask, std::optional<depth_desc> depth = std::nullopt)
    {
        const unique_shader_handle vertex{create_shader(std::as_bytes(std::span{stencil_vs}))};
        const unique_shader_handle pixel{create_shader(std::as_bytes(std::span{stencil_ps}))};
        const std::array formats{texture_format::rgba8_unorm};
        const std::array blends{render_target_blend_desc{.write_mask = write_mask}};
        return create_graphics_pipeline({
            .vertex_shader = vertex.get(),
            .pixel_shader = pixel.get(),
            .render_target_formats = formats,
            .depth_stencil_format = texture_format::d24_unorm_s8_uint,
            .topology = primitive_topology::triangle_list,
            .rasterizer = {fill_mode::solid, cull_mode::none, front_face::clockwise},
            .depth = depth,
            .stencil = stencil,
            .render_target_blends = blends,
            .sample_count = 1
        });
    }

    static void expect_pixels(texture_handle color, std::span<const std::byte> red_channels)
    {
        const auto request{readback(color, {0, 0, 16, 1})};
        ASSERT_TRUE(request);
        const auto frame{end_frame()};
        ASSERT_TRUE(frame);
        ASSERT_TRUE(wait(*frame));
        const readback_result pixels{poll(request->get())};
        ASSERT_EQ(pixels.status, readback_status::ready);
        ASSERT_EQ(pixels.value.data.size(), red_channels.size() * 4);
        for (std::size_t x{0}; x < red_channels.size(); ++x)
        {
            EXPECT_EQ(pixels.value.data[x * 4], red_channels[x]) << "x = " << x;
        }
    }
};

TEST_F(stencil_test, stores_mask_when_depth_is_discarded)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const auto target{create_texture({texture_format::d24_unorm_s8_uint, 16, 8, 1, 1, texture_usage::depth_stencil})};
    ASSERT_TRUE(target);
    constexpr stencil_op_desc replace{stencil_op::keep, stencil_op::keep, stencil_op::replace, comparison_function::always};
    constexpr stencil_op_desc equal{stencil_op::keep, stencil_op::keep, stencil_op::keep, comparison_function::equal};
    const auto write_stencil{make_pipeline({.read_mask = 0xff, .write_mask = 0x03, .front = replace, .back = replace}, color_write_mask::none)};
    ASSERT_TRUE(write_stencil);
    const auto test_stencil{make_pipeline({.read_mask = 0x83, .write_mask = 0, .front = equal, .back = equal}, color_write_mask::all)};
    ASSERT_TRUE(test_stencil);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle write_pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::discard}, {end_op::discard}}},
        .depth_stencil = {{target->get(), {begin_op::clear, {.depth = 1.0f}}, {begin_op::clear}, {end_op::discard}, {end_op::store}}}
    })};
    command_encoder* commands{begin_encode(write_pass)};
    commands->set_pipeline(write_stencil.get());
    commands->set_scissor_rect({0, 0, 4, 8});
    commands->set_stencil_reference(0x81);
    commands->draw(3);
    commands->set_scissor_rect({4, 0, 4, 8});
    commands->set_stencil_reference(0x82);
    commands->draw(3);
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(write_pass));

    const render_pass_handle test_pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::clear, {.color = {0.0f, 0.0f, 1.0f, 1.0f}}}, {end_op::store}}},
        .depth_stencil = {{target->get(), {begin_op::discard}, {begin_op::load}, {end_op::discard}, {end_op::store}}}
    })};
    commands = begin_encode(test_pass);
    commands->set_pipeline(test_stencil.get());
    commands->set_stencil_reference(0x41);
    commands->draw(3);
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(test_pass));

    std::array<std::byte, 16> red_channels{};
    std::fill_n(red_channels.begin(), 4, std::byte{255});
    expect_pixels(color->get(), red_channels);
}

TEST_F(stencil_test, clears_stencil_without_clearing_depth)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const auto target{create_texture({texture_format::d24_unorm_s8_uint, 16, 8, 2, 1, texture_usage::depth_stencil | texture_usage::shader_resource})};
    ASSERT_TRUE(target);
    constexpr stencil_op_desc equal{stencil_op::keep, stencil_op::keep, stencil_op::keep, comparison_function::equal};
    const auto pipeline{make_pipeline({.read_mask = 0xff, .write_mask = 0, .front = equal, .back = equal}, color_write_mask::all, depth_desc{false, comparison_function::less})};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle clear_depth{begin_render_pass({
        .depth_stencil = {{target->get(), {begin_op::clear, {.depth = 1.0f}}, {begin_op::discard}, {end_op::store}, {end_op::discard}}}
    })};
    ASSERT_TRUE(end_render_pass(clear_depth));

    const render_pass_handle clear_stencil{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::clear, {.color = {0.0f, 0.0f, 1.0f, 1.0f}}}, {end_op::store}}},
        .depth_stencil = {{target->get(), {begin_op::load}, {begin_op::clear, {.stencil = 7}}, {end_op::store}, {end_op::store}}}
    })};
    command_encoder* const commands{begin_encode(clear_stencil)};
    commands->set_pipeline(pipeline.get());
    commands->set_stencil_reference(7);
    commands->draw(3);
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(clear_stencil));

    std::array<std::byte, 16> red_channels;
    red_channels.fill(std::byte{255});
    expect_pixels(color->get(), red_channels);
}
}
}
