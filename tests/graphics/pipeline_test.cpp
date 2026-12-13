#include <array>
#include <cstddef>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/multiple_targets_ps.hpp"
#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace
{
class pipeline_test : public graphics_test_base
{
protected:
    static nori::graphics::unique_pipeline_handle make_pipeline(std::span<const nori::graphics::texture_format> formats, std::span<const nori::graphics::render_target_blend_desc> blends)
    {
        const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
        const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{multiple_targets_ps}))};
        return nori::graphics::create_graphics_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .render_target_blends = blends, .sample_count = 1});
    }
};

TEST_F(pipeline_test, applies_each_render_target_write_mask)
{
    constexpr nori::graphics::texture_desc desc{nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source};
    const auto first{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(first);
    const auto second{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(second);

    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm, nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{
        nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all},
        nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::none}
    };
    const nori::graphics::unique_pipeline_handle pipeline{make_pipeline(formats, blends)};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::begin_op_desc clear_green{nori::graphics::begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}};
    const std::array targets{
        nori::graphics::render_target_desc{first->get(), clear_green, {nori::graphics::end_op::store}},
        nori::graphics::render_target_desc{second->get(), clear_green, {nori::graphics::end_op::store}}
    };
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::command_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const auto first_request{nori::graphics::readback(first->get(), {1, 1, 1, 1})};
    ASSERT_TRUE(first_request);
    const auto second_request{nori::graphics::readback(second->get(), {1, 1, 1, 1})};
    ASSERT_TRUE(second_request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result first_pixel{nori::graphics::poll(first_request->get())};
    ASSERT_EQ(first_pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(first_pixel.value.data.size(), 4u);
    EXPECT_EQ(first_pixel.value.data[0], std::byte{255});
    EXPECT_EQ(first_pixel.value.data[1], std::byte{0});

    const nori::graphics::readback_result second_pixel{nori::graphics::poll(second_request->get())};
    ASSERT_EQ(second_pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(second_pixel.value.data.size(), 4u);
    EXPECT_EQ(second_pixel.value.data[0], std::byte{0});
    EXPECT_EQ(second_pixel.value.data[1], std::byte{255});
}

TEST_F(pipeline_test, rejects_invalid_render_target_counts)
{
    std::array<nori::graphics::texture_format, 9> formats;
    formats.fill(nori::graphics::texture_format::rgba8_unorm);
    std::array<nori::graphics::render_target_blend_desc, 9> blends;
    blends.fill({.write_mask = nori::graphics::color_write_mask::all});

    const std::span<const nori::graphics::texture_format, 2> two_formats{std::span{formats}.first<2>()};
    EXPECT_FALSE(make_pipeline(two_formats, std::span{blends}.first<1>()));
    EXPECT_FALSE(make_pipeline(two_formats, std::span{blends}.first<3>()));
    EXPECT_FALSE(make_pipeline(formats, blends));
}

TEST_F(pipeline_test, rejects_missing_or_incompatible_shader_bindings)
{
    const auto color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const auto sampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(sampled);

    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
    const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::constant_buffer, 0, nori::graphics::shader_stage::pixel},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_srv, 0, nori::graphics::shader_stage::pixel}
    };
    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
    const nori::graphics::unique_pipeline_handle pipeline{nori::graphics::create_graphics_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .bindings = bindings, .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .render_target_blends = blends, .sample_count = 1})};
    ASSERT_TRUE(pipeline);

    const std::array targets{nori::graphics::render_target_desc{color->get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_desc desc{.render_targets = targets};
    ASSERT_TRUE(nori::graphics::begin_frame());
    const auto draw_with_bindings = [&](auto bind)
    {
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass(desc)};
        nori::graphics::command_encoder* const commands{nori::graphics::begin_encode(pass)};
        commands->set_pipeline(pipeline.get());
        bind(*commands);
        commands->draw(3);
        nori::graphics::end_encode(commands);
        return nori::graphics::end_render_pass(pass);
    };

    EXPECT_FALSE(draw_with_bindings([](nori::graphics::command_encoder&)
    {
    }));
    EXPECT_FALSE(draw_with_bindings([&](nori::graphics::command_encoder& commands)
    {
        commands.set_texture(1, sampled->get());
    }));
    EXPECT_FALSE(draw_with_bindings([&](nori::graphics::command_encoder& commands)
    {
        commands.set_texture(0, sampled->get());
        commands.set_texture(1, sampled->get());
    }));
    EXPECT_TRUE(draw_with_bindings([&](nori::graphics::command_encoder& commands)
    {
        constexpr std::array<std::byte, 16> constants{};
        commands.set_constant_buffer(0, constants);
        commands.set_texture(1, sampled->get());
    }));
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
}

TEST_F(pipeline_test, rejects_draws_with_incompatible_render_targets)
{
    const auto color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const auto other_format{nori::graphics::create_texture({nori::graphics::texture_format::rgba16_float, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const auto multisampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 4, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(other_format);
    ASSERT_TRUE(multisampled);

    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
    const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);
    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
    nori::graphics::graphics_pipeline_desc desc{
        .vertex_shader = vertex.get(),
        .pixel_shader = pixel.get(),
        .render_target_formats = formats,
        .topology = nori::graphics::primitive_topology::triangle_list,
        .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise},
        .render_target_blends = blends,
        .sample_count = 1
    };
    const nori::graphics::unique_pipeline_handle color_pipeline{nori::graphics::create_graphics_pipeline(desc)};
    desc.depth_stencil_format = nori::graphics::texture_format::d32_float;
    desc.depth = nori::graphics::depth_desc{true, nori::graphics::comparison_function::less};
    const nori::graphics::unique_pipeline_handle depth_pipeline{nori::graphics::create_graphics_pipeline(desc)};
    ASSERT_TRUE(color_pipeline);
    ASSERT_TRUE(depth_pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const auto draw_to = [](nori::graphics::texture_handle target, nori::graphics::pipeline_handle pipeline)
    {
        const std::array targets{nori::graphics::render_target_desc{target, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::command_encoder* const commands{nori::graphics::begin_encode(pass)};
        commands->set_pipeline(pipeline);
        commands->draw(3);
        nori::graphics::end_encode(commands);
        return nori::graphics::end_render_pass(pass);
    };
    EXPECT_FALSE(draw_to(other_format->get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(multisampled->get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(color->get(), depth_pipeline.get()));
    EXPECT_TRUE(draw_to(color->get(), color_pipeline.get()));
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
}
} // namespace
