#include <array>
#include <cstddef>
#include <span>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

#include "shader/multiple_targets_ps.hpp"
#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace nori::graphics
{
class pipeline_test : public testing::Test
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

    static unique_pipeline_handle make_pipeline(std::span<const texture_format> formats, std::span<const render_target_blend_desc> blends)
    {
        const unique_shader_handle vertex{create_shader(std::as_bytes(std::span{stencil_vs}))};
        const unique_shader_handle pixel{create_shader(std::as_bytes(std::span{multiple_targets_ps}))};
        return create_graphics_pipeline({
            .vertex_shader = vertex.get(),
            .pixel_shader = pixel.get(),
            .render_target_formats = formats,
            .topology = primitive_topology::triangle_list,
            .rasterizer = {fill_mode::solid, cull_mode::none, front_face::clockwise},
            .render_target_blends = blends,
            .sample_count = 1
        });
    }
};

TEST_F(pipeline_test, applies_each_render_target_write_mask)
{
    constexpr texture_desc desc{texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target | texture_usage::copy_source};
    const auto first{create_texture(desc)};
    ASSERT_TRUE(first);
    const auto second{create_texture(desc)};
    ASSERT_TRUE(second);

    constexpr std::array formats{texture_format::rgba8_unorm, texture_format::rgba8_unorm};
    constexpr std::array blends{
        render_target_blend_desc{.write_mask = color_write_mask::all},
        render_target_blend_desc{.write_mask = color_write_mask::none}
    };
    const auto pipeline{make_pipeline(formats, blends)};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(begin_frame());
    const begin_op_desc clear_green{begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}};
    const render_pass_handle pass{begin_render_pass({
        .render_targets = {{first->get(), clear_green, {end_op::store}}, {second->get(), clear_green, {end_op::store}}}
    })};
    command_encoder* const commands{begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->draw(3);
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(pass));

    const auto first_request{readback(first->get(), {1, 1, 1, 1})};
    ASSERT_TRUE(first_request);
    const auto second_request{readback(second->get(), {1, 1, 1, 1})};
    ASSERT_TRUE(second_request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));

    const readback_result first_pixel{poll(first_request->get())};
    ASSERT_EQ(first_pixel.status, readback_status::ready);
    ASSERT_EQ(first_pixel.value.data.size(), 4u);
    EXPECT_EQ(first_pixel.value.data[0], std::byte{255});
    EXPECT_EQ(first_pixel.value.data[1], std::byte{0});

    const readback_result second_pixel{poll(second_request->get())};
    ASSERT_EQ(second_pixel.status, readback_status::ready);
    ASSERT_EQ(second_pixel.value.data.size(), 4u);
    EXPECT_EQ(second_pixel.value.data[0], std::byte{0});
    EXPECT_EQ(second_pixel.value.data[1], std::byte{255});
}

TEST_F(pipeline_test, rejects_invalid_render_target_counts)
{
    std::array<texture_format, 9> formats;
    formats.fill(texture_format::rgba8_unorm);
    std::array<render_target_blend_desc, 9> blends;
    blends.fill({.write_mask = color_write_mask::all});

    const auto two_formats{std::span{formats}.first<2>()};
    EXPECT_FALSE(make_pipeline(two_formats, std::span{blends}.first<1>()));
    EXPECT_FALSE(make_pipeline(two_formats, std::span{blends}.first<3>()));
    EXPECT_FALSE(make_pipeline(formats, blends));
}

TEST_F(pipeline_test, rejects_missing_or_incompatible_shader_bindings)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target})};
    const auto sampled{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::shader_resource})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(sampled);

    const unique_shader_handle vertex{create_shader(std::as_bytes(std::span{stencil_vs}))};
    const unique_shader_handle pixel{create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);
    constexpr std::array bindings{
        shader_binding{shader_binding_type::constant_buffer, 0, shader_stage::pixel},
        shader_binding{shader_binding_type::texture_srv, 0, shader_stage::pixel}
    };
    constexpr std::array formats{texture_format::rgba8_unorm};
    constexpr std::array blends{render_target_blend_desc{.write_mask = color_write_mask::all}};
    const unique_pipeline_handle pipeline{create_graphics_pipeline({
        .vertex_shader = vertex.get(),
        .pixel_shader = pixel.get(),
        .bindings = bindings,
        .render_target_formats = formats,
        .topology = primitive_topology::triangle_list,
        .rasterizer = {fill_mode::solid, cull_mode::none, front_face::clockwise},
        .render_target_blends = blends,
        .sample_count = 1
    })};
    ASSERT_TRUE(pipeline);

    const render_pass_desc desc{.render_targets = {{color->get(), {begin_op::clear}, {end_op::store}}}};
    ASSERT_TRUE(begin_frame());
    const auto draw_with_bindings = [&](auto bind)
    {
        const auto pass{begin_render_pass(desc)};
        command_encoder* const commands{begin_encode(pass)};
        commands->set_pipeline(pipeline.get());
        bind(*commands);
        commands->draw(3);
        end_encode(commands);
        return end_render_pass(pass);
    };

    EXPECT_FALSE(draw_with_bindings([](command_encoder&) {}));
    EXPECT_FALSE(draw_with_bindings([&](command_encoder& commands)
    {
        commands.set_texture(1, sampled->get());
    }));
    EXPECT_FALSE(draw_with_bindings([&](command_encoder& commands)
    {
        commands.set_texture(0, sampled->get());
        commands.set_texture(1, sampled->get());
    }));
    EXPECT_TRUE(draw_with_bindings([&](command_encoder& commands)
    {
        constexpr std::array<std::byte, 16> constants{};
        commands.set_constant_buffer(0, constants);
        commands.set_texture(1, sampled->get());
    }));
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));
}

TEST_F(pipeline_test, rejects_draws_with_incompatible_render_targets)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target})};
    const auto other_format{create_texture({texture_format::rgba16_float, 4, 4, 1, 1, texture_usage::render_target})};
    const auto multisampled{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 4, texture_usage::render_target})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(other_format);
    ASSERT_TRUE(multisampled);

    const unique_shader_handle vertex{create_shader(std::as_bytes(std::span{stencil_vs}))};
    const unique_shader_handle pixel{create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);
    constexpr std::array formats{texture_format::rgba8_unorm};
    constexpr std::array blends{render_target_blend_desc{.write_mask = color_write_mask::all}};
    graphics_pipeline_desc desc{
        .vertex_shader = vertex.get(),
        .pixel_shader = pixel.get(),
        .render_target_formats = formats,
        .topology = primitive_topology::triangle_list,
        .rasterizer = {fill_mode::solid, cull_mode::none, front_face::clockwise},
        .render_target_blends = blends,
        .sample_count = 1
    };
    const unique_pipeline_handle color_pipeline{create_graphics_pipeline(desc)};
    desc.depth_stencil_format = texture_format::d32_float;
    desc.depth = depth_desc{true, comparison_function::less};
    const unique_pipeline_handle depth_pipeline{create_graphics_pipeline(desc)};
    ASSERT_TRUE(color_pipeline);
    ASSERT_TRUE(depth_pipeline);

    ASSERT_TRUE(begin_frame());
    const auto draw_to = [](texture_handle target, pipeline_handle pipeline)
    {
        const render_pass_handle pass{begin_render_pass({
            .render_targets = {{target, {begin_op::clear}, {end_op::store}}}
        })};
        command_encoder* const commands{begin_encode(pass)};
        commands->set_pipeline(pipeline);
        commands->draw(3);
        end_encode(commands);
        return end_render_pass(pass);
    };
    EXPECT_FALSE(draw_to(other_format->get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(multisampled->get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(color->get(), depth_pipeline.get()));
    EXPECT_TRUE(draw_to(color->get(), color_pipeline.get()));
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));
}
}
