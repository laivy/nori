#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace
{
class render_pass_test : public graphics_test_base
{
};

TEST_F(render_pass_test, rejects_mixed_sample_counts_without_recording)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const nori::graphics::unique_texture_handle multisampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 4, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(multisampled);
    const nori::graphics::unique_texture_handle depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 16, 8, 1, 1, nori::graphics::texture_usage::depth_stencil})};
    ASSERT_TRUE(depth);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array prepare_color_targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle prepare_color{nori::graphics::begin_render_pass({.render_targets = prepare_color_targets})};
    ASSERT_TRUE(nori::graphics::end_render_pass(prepare_color));

    const nori::graphics::begin_op_desc clear_red{nori::graphics::begin_op::clear, {.color = {1.0f, 0.0f, 0.0f, 1.0f}}};
    const std::array mixed_color_targets{
        nori::graphics::render_target_desc{color.get(), clear_red, {nori::graphics::end_op::store}},
        nori::graphics::render_target_desc{multisampled.get(), clear_red, {nori::graphics::end_op::store}}
    };
    const nori::graphics::render_pass_handle mixed_colors{nori::graphics::begin_render_pass({.render_targets = mixed_color_targets})};
    EXPECT_FALSE(nori::graphics::end_render_pass(mixed_colors));

    const nori::graphics::depth_stencil_desc clear_depth{
        .target = depth.get(),
        .depth_begin = {nori::graphics::begin_op::clear, {.depth = 1.0f}},
        .depth_end = {nori::graphics::end_op::store}
    };
    const std::array mixed_depth_targets{nori::graphics::render_target_desc{multisampled.get(), clear_red, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle mixed_depth{nori::graphics::begin_render_pass({.render_targets = mixed_depth_targets, .depth_stencil = clear_depth})};
    EXPECT_FALSE(nori::graphics::end_render_pass(mixed_depth));

    const std::array valid_targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::load}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle valid_pass{nori::graphics::begin_render_pass({.render_targets = valid_targets, .depth_stencil = clear_depth})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(valid_pass)};
    commands->draw_rect({.position = {0.0f, 0.0f}, .size = {1.0f, 1.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(valid_pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {0, 0, 2, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 8u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
    EXPECT_EQ(pixels.value.data[4], std::byte{0});
    EXPECT_EQ(pixels.value.data[5], std::byte{255});
}

TEST_F(render_pass_test, rejects_incompatible_texture_usage)
{
    const nori::graphics::unique_texture_handle sampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(sampled);
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 16, 8, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(color);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array targets{nori::graphics::render_target_desc{sampled.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle invalid_color{nori::graphics::begin_render_pass({.render_targets = targets})};
    EXPECT_FALSE(nori::graphics::end_render_pass(invalid_color));

    const nori::graphics::render_pass_handle invalid_depth{nori::graphics::begin_render_pass({.depth_stencil = {{.target = color.get(), .depth_begin = {nori::graphics::begin_op::clear, {.depth = 1.0f}}, .depth_end = {nori::graphics::end_op::store}}}})};
    EXPECT_FALSE(nori::graphics::end_render_pass(invalid_depth));
    ASSERT_TRUE(nori::graphics::end_frame());
}

TEST_F(render_pass_test, rejects_more_than_eight_color_targets)
{
    constexpr std::size_t target_count{9};
    std::array<nori::graphics::unique_texture_handle, target_count> targets;
    std::array<nori::graphics::render_target_desc, target_count> render_targets{};
    for (std::size_t i{0}; i < targets.size(); ++i)
    {
        targets[i] = nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target});
        ASSERT_TRUE(targets[i]);
        render_targets[i] = {targets[i].get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}};
    }

    ASSERT_TRUE(nori::graphics::begin_frame());
    EXPECT_FALSE(nori::graphics::end_render_pass(nori::graphics::begin_render_pass({.render_targets = render_targets})));
    EXPECT_TRUE(nori::graphics::end_render_pass(nori::graphics::begin_render_pass({.render_targets = std::span{render_targets}.first<8>()})));
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
}

TEST_F(render_pass_test, color_discard_preserves_other_mips)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 2, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(color);
    constexpr std::array green{std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255}};
    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(color.get(), {0, 0, 1, 1, 1}, {green, 4}));

    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::discard}, {nori::graphics::end_op::discard}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {0, 0, 1, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    EXPECT_TRUE(std::ranges::equal(pixels.value.data, green));
}

TEST_F(render_pass_test, waits_for_encoders_and_consumes_finished_passes)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_desc desc{.render_targets = targets};

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass(desc)};
    nori::graphics::render_encoder* const first{nori::graphics::begin_encode(pass)};
    nori::graphics::render_encoder* const second{nori::graphics::begin_encode(pass)};
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    first->draw_rect({.position = {0.0f, 0.0f}, .size = {2.0f, 2.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}});
    nori::graphics::end_encode(first);
    EXPECT_FALSE(nori::graphics::end_render_pass(pass));
    EXPECT_EQ(nori::graphics::end_frame(), std::unexpected{nori::graphics::error_code::encoder_active});
    second->draw_rect({.position = {2.0f, 0.0f}, .size = {2.0f, 2.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    nori::graphics::end_encode(second);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const nori::graphics::render_pass_handle unfinished{nori::graphics::begin_render_pass(desc)};
    EXPECT_FALSE(nori::graphics::end_render_pass(pass));
    EXPECT_EQ(nori::graphics::begin_encode(pass), nullptr);
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {1, 1, 2, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    EXPECT_EQ(nori::graphics::begin_encode(unfinished), nullptr);

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    constexpr std::array expected{
        std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255},
        std::byte{255}, std::byte{0}, std::byte{0}, std::byte{255}
    };
    EXPECT_TRUE(std::ranges::equal(pixels.value.data, expected));
}

TEST_F(render_pass_test, pipeline_can_be_destroyed_after_end_render_pass)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
    const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);

    constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
    constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
    nori::graphics::unique_render_pipeline_handle pipeline{nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise}, .render_target_blends = blends, .sample_count = 1})};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->draw(3);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    pipeline.reset();

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {1, 1, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 4u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
}
} // namespace
