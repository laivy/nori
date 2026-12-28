#include <array>
#include <cstddef>
#include <cstring>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/multiple_targets_ps.hpp"
#include "shader/sloped_depth_vs.hpp"
#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace
{
class pipeline_test : public graphics_test_base
{
protected:
    static nori::graphics::unique_render_pipeline_handle make_pipeline(std::span<const nori::graphics::texture_format> formats, std::span<const nori::graphics::render_target_blend_desc> blends)
    {
        const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
        const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{multiple_targets_ps}))};
        return nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .render_target_blends = blends, .sample_count = 1});
    }
};

TEST_F(pipeline_test, applies_each_render_target_write_mask)
{
    constexpr nori::graphics::texture_desc desc{nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source};
    const nori::graphics::unique_texture_handle first{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(first);
    const nori::graphics::unique_texture_handle second{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(second);

    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm, nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{
        nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all},
        nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::none}
    };
    const nori::graphics::unique_render_pipeline_handle pipeline{make_pipeline(formats, blends)};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::begin_op_desc clear_green{nori::graphics::begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}};
    const std::array targets{
        nori::graphics::render_target_desc{first.get(), clear_green, {nori::graphics::end_op::store}},
        nori::graphics::render_target_desc{second.get(), clear_green, {nori::graphics::end_op::store}}
    };
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const nori::graphics::unique_readback_handle first_request{nori::graphics::readback(first.get(), {1, 1, 1, 1})};
    ASSERT_TRUE(first_request);
    const nori::graphics::unique_readback_handle second_request{nori::graphics::readback(second.get(), {1, 1, 1, 1})};
    ASSERT_TRUE(second_request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result first_pixel{nori::graphics::poll(first_request.get())};
    ASSERT_EQ(first_pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(first_pixel.value.data.size(), 4u);
    EXPECT_EQ(first_pixel.value.data[0], std::byte{255});
    EXPECT_EQ(first_pixel.value.data[1], std::byte{0});

    const nori::graphics::readback_result second_pixel{nori::graphics::poll(second_request.get())};
    ASSERT_EQ(second_pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(second_pixel.value.data.size(), 4u);
    EXPECT_EQ(second_pixel.value.data[0], std::byte{0});
    EXPECT_EQ(second_pixel.value.data[1], std::byte{255});
}

void expect_drawn_depth(std::span<const std::byte> vertex_bytecode, nori::graphics::rasterizer_desc rasterizer, float expected)
{
    const nori::graphics::unique_texture_handle depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 2, 1, 1, 1, nori::graphics::texture_usage::depth_stencil | nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::r32_float, 2, 1, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(depth);
    ASSERT_TRUE(color);

    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(vertex_bytecode)};
    ASSERT_TRUE(vertex);
    const nori::graphics::unique_render_pipeline_handle pipeline{nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .depth_stencil_format = nori::graphics::texture_format::d32_float, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = rasterizer, .depth = nori::graphics::depth_desc{true, nori::graphics::compare_op::less}, .sample_count = 1})};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::depth_stencil_desc target{
        .target = depth.get(),
        .depth_begin = {nori::graphics::begin_op::clear, {.depth = 1.0f}},
        .depth_end = {nori::graphics::end_op::store}
    };
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.depth_stencil = target})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->set_scissor_rect({0, 0, 1, 1});
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    constexpr nori::graphics::texture_region region{0, 0, 2, 1};
    ASSERT_TRUE(nori::graphics::blit(depth.get(), region, color.get(), region, nori::graphics::blit_filter::point));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), region)};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    std::array<float, 2> depths;
    ASSERT_EQ(pixels.value.data.size(), sizeof(depths));
    std::memcpy(depths.data(), pixels.value.data.data(), sizeof(depths));
    EXPECT_FLOAT_EQ(depths[0], expected);
    EXPECT_FLOAT_EQ(depths[1], 1.0f);
}

TEST_F(pipeline_test, writes_sampleable_depth_without_a_pixel_shader)
{
    expect_drawn_depth(std::as_bytes(std::span{stencil_vs}), {}, 0.5f);
}

TEST_F(pipeline_test, applies_signed_depth_bias)
{
    const std::span<const std::byte> vertex{std::as_bytes(std::span{stencil_vs})};
    constexpr int bias{1 << 20};
    expect_drawn_depth(vertex, {.depth_bias = bias}, 0.5625f);
    expect_drawn_depth(vertex, {.depth_bias = -bias}, 0.4375f);
}

TEST_F(pipeline_test, clamps_depth_bias_in_both_directions)
{
    const std::span<const std::byte> vertex{std::as_bytes(std::span{stencil_vs})};
    constexpr int bias{1 << 20};
    expect_drawn_depth(vertex, {.depth_bias = bias, .depth_bias_clamp = 0.03125f}, 0.53125f);
    expect_drawn_depth(vertex, {.depth_bias = -bias, .depth_bias_clamp = -0.03125f}, 0.46875f);
}

TEST_F(pipeline_test, scales_depth_bias_by_triangle_slope)
{
    const std::span<const std::byte> vertex{std::as_bytes(std::span{sloped_depth_vs})};
    expect_drawn_depth(vertex, {}, 0.3125f);
    expect_drawn_depth(vertex, {.slope_scaled_depth_bias = 2.0f}, 0.5625f);
}

TEST_F(pipeline_test, rejects_missing_pixel_shader_unless_only_depth_stencil_is_bound)
{
    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
    ASSERT_TRUE(vertex);
    nori::graphics::render_pipeline_desc desc{
        .vertex_shader = vertex.get(),
        .topology = nori::graphics::primitive_topology::triangle_list,
        .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise},
        .sample_count = 1
    };
    EXPECT_FALSE(nori::graphics::create_render_pipeline(desc));

    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
    desc.render_target_formats = formats;
    desc.render_target_blends = blends;
    desc.depth_stencil_format = nori::graphics::texture_format::d32_float;
    EXPECT_FALSE(nori::graphics::create_render_pipeline(desc));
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
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const nori::graphics::unique_texture_handle sampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::shader_resource})};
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
    const nori::graphics::unique_render_pipeline_handle pipeline{nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .bindings = bindings, .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .render_target_blends = blends, .sample_count = 1})};
    ASSERT_TRUE(pipeline);

    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_desc desc{.render_targets = targets};
    ASSERT_TRUE(nori::graphics::begin_frame());
    const auto draw_with_bindings = [&](auto bind)
    {
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass(desc)};
        nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
        commands->set_pipeline(pipeline.get());
        bind(*commands);
        commands->draw(3);
        nori::graphics::end_encode(commands);
        return nori::graphics::end_render_pass(pass);
    };

    EXPECT_FALSE(draw_with_bindings([](nori::graphics::render_encoder&)
    {
    }));
    EXPECT_FALSE(draw_with_bindings([&](nori::graphics::render_encoder& commands)
    {
        commands.set_texture(1, sampled.get());
    }));
    EXPECT_FALSE(draw_with_bindings([&](nori::graphics::render_encoder& commands)
    {
        commands.set_texture(0, sampled.get());
        commands.set_texture(1, sampled.get());
    }));
    EXPECT_TRUE(draw_with_bindings([&](nori::graphics::render_encoder& commands)
    {
        constexpr std::array<std::byte, 16> constants{};
        commands.set_constant_buffer(0, constants);
        commands.set_texture(1, sampled.get());
    }));
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
}

TEST_F(pipeline_test, rejects_draws_with_incompatible_render_targets)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const nori::graphics::unique_texture_handle other_format{nori::graphics::create_texture({nori::graphics::texture_format::rgba16_float, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    const nori::graphics::unique_texture_handle multisampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 4, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(other_format);
    ASSERT_TRUE(multisampled);

    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
    const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);
    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
    nori::graphics::render_pipeline_desc desc{
        .vertex_shader = vertex.get(),
        .pixel_shader = pixel.get(),
        .render_target_formats = formats,
        .topology = nori::graphics::primitive_topology::triangle_list,
        .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise},
        .render_target_blends = blends,
        .sample_count = 1
    };
    const nori::graphics::unique_render_pipeline_handle color_pipeline{nori::graphics::create_render_pipeline(desc)};
    desc.depth_stencil_format = nori::graphics::texture_format::d32_float;
    desc.depth = nori::graphics::depth_desc{true, nori::graphics::compare_op::less};
    const nori::graphics::unique_render_pipeline_handle depth_pipeline{nori::graphics::create_render_pipeline(desc)};
    ASSERT_TRUE(color_pipeline);
    ASSERT_TRUE(depth_pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const auto draw_to = [](nori::graphics::texture_handle target, nori::graphics::render_pipeline_handle pipeline)
    {
        const std::array targets{nori::graphics::render_target_desc{target, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
        commands->set_pipeline(pipeline);
        commands->draw(3);
        nori::graphics::end_encode(commands);
        return nori::graphics::end_render_pass(pass);
    };
    EXPECT_FALSE(draw_to(other_format.get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(multisampled.get(), color_pipeline.get()));
    EXPECT_FALSE(draw_to(color.get(), depth_pipeline.get()));
    EXPECT_TRUE(draw_to(color.get(), color_pipeline.get()));
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
}
} // namespace
