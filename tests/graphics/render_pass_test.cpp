#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

#include "shader/stencil_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace nori::graphics
{
class render_pass_test : public testing::Test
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
};

TEST_F(render_pass_test, rejects_mixed_sample_counts_without_recording)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const auto multisampled{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 4, texture_usage::render_target})};
    ASSERT_TRUE(multisampled);
    const auto depth{create_texture({texture_format::d32_float, 16, 8, 1, 1, texture_usage::depth_stencil})};
    ASSERT_TRUE(depth);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle prepare_color{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}}, {end_op::store}}}
    })};
    ASSERT_TRUE(end_render_pass(prepare_color));

    const begin_op_desc clear_red{begin_op::clear, {.color = {1.0f, 0.0f, 0.0f, 1.0f}}};
    const render_pass_handle mixed_colors{begin_render_pass({
        .render_targets = {{color->get(), clear_red, {end_op::store}}, {multisampled->get(), clear_red, {end_op::store}}}
    })};
    EXPECT_FALSE(end_render_pass(mixed_colors));

    const depth_stencil_desc clear_depth{
        .target = depth->get(),
        .depth_begin = {begin_op::clear, {.depth = 1.0f}},
        .depth_end = {end_op::store}
    };
    const render_pass_handle mixed_depth{begin_render_pass({
        .render_targets = {{multisampled->get(), clear_red, {end_op::store}}},
        .depth_stencil = clear_depth
    })};
    EXPECT_FALSE(end_render_pass(mixed_depth));

    const render_pass_handle valid_pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::load}, {end_op::store}}},
        .depth_stencil = clear_depth
    })};
    command_encoder* const commands{begin_encode(valid_pass)};
    commands->draw_rect({.position = {0.0f, 0.0f}, .size = {1.0f, 1.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(valid_pass));

    const auto request{readback(color->get(), {0, 0, 2, 1})};
    ASSERT_TRUE(request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));
    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 8u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
    EXPECT_EQ(pixels.value.data[4], std::byte{0});
    EXPECT_EQ(pixels.value.data[5], std::byte{255});
}

TEST_F(render_pass_test, rejects_incompatible_texture_usage)
{
    const auto sampled{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::shader_resource})};
    ASSERT_TRUE(sampled);
    const auto color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::render_target})};
    ASSERT_TRUE(color);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle invalid_color{begin_render_pass({
        .render_targets = {{sampled->get(), {begin_op::clear}, {end_op::store}}}
    })};
    EXPECT_FALSE(end_render_pass(invalid_color));

    const render_pass_handle invalid_depth{begin_render_pass({
        .depth_stencil = {{.target = color->get(), .depth_begin = {begin_op::clear, {.depth = 1.0f}}, .depth_end = {end_op::store}}}
    })};
    EXPECT_FALSE(end_render_pass(invalid_depth));
    ASSERT_TRUE(end_frame());
}

TEST_F(render_pass_test, rejects_more_than_eight_color_targets)
{
    render_pass_desc desc{};
    std::array<unique_texture_handle, 9> targets;
    for (auto& target : targets)
    {
        auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target})};
        ASSERT_TRUE(color);
        target = std::move(*color);
        desc.render_targets.push_back({target.get(), {begin_op::clear}, {end_op::store}});
    }

    ASSERT_TRUE(begin_frame());
    EXPECT_FALSE(end_render_pass(begin_render_pass(desc)));
    desc.render_targets.pop_back();
    EXPECT_TRUE(end_render_pass(begin_render_pass(desc)));
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));
}

TEST_F(render_pass_test, color_discard_preserves_other_mips)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 2, 1,
        texture_usage::render_target | texture_usage::copy_source | texture_usage::copy_destination})};
    ASSERT_TRUE(color);
    constexpr std::array green{std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255}};
    ASSERT_TRUE(begin_frame());
    ASSERT_TRUE(update(color->get(), {0, 0, 1, 1, 1}, {green, 4}));

    const render_pass_handle pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::discard}, {end_op::discard}}}
    })};
    ASSERT_TRUE(end_render_pass(pass));
    const auto request{readback(color->get(), {0, 0, 1, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));

    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    EXPECT_TRUE(std::ranges::equal(pixels.value.data, green));
}

TEST_F(render_pass_test, waits_for_encoders_and_consumes_finished_passes)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1,
        texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const render_pass_desc desc{.render_targets = {{color->get(), {begin_op::clear}, {end_op::store}}}};

    ASSERT_TRUE(begin_frame());
    const render_pass_handle pass{begin_render_pass(desc)};
    command_encoder* const first{begin_encode(pass)};
    command_encoder* const second{begin_encode(pass)};
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    first->draw_rect({.position = {0.0f, 0.0f}, .size = {2.0f, 2.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}});
    end_encode(first);
    EXPECT_FALSE(end_render_pass(pass));
    EXPECT_EQ(end_frame(), std::unexpected{error_code::encoder_active});
    second->draw_rect({.position = {2.0f, 0.0f}, .size = {2.0f, 2.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    end_encode(second);
    ASSERT_TRUE(end_render_pass(pass));

    const render_pass_handle unfinished{begin_render_pass(desc)};
    EXPECT_FALSE(end_render_pass(pass));
    EXPECT_EQ(begin_encode(pass), nullptr);
    const auto request{readback(color->get(), {1, 1, 2, 1})};
    ASSERT_TRUE(request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));
    EXPECT_EQ(begin_encode(unfinished), nullptr);

    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    constexpr std::array expected{
        std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255},
        std::byte{255}, std::byte{0}, std::byte{0}, std::byte{255}
    };
    EXPECT_TRUE(std::ranges::equal(pixels.value.data, expected));
}

TEST_F(render_pass_test, pipeline_can_be_destroyed_after_end_render_pass)
{
    const auto color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    const unique_shader_handle vertex{create_shader(std::as_bytes(std::span{stencil_vs}))};
    const unique_shader_handle pixel{create_shader(std::as_bytes(std::span{stencil_ps}))};
    ASSERT_TRUE(vertex);
    ASSERT_TRUE(pixel);

    constexpr std::array formats{texture_format::rgba8_unorm};
    constexpr std::array blends{render_target_blend_desc{.write_mask = color_write_mask::all}};
    unique_pipeline_handle pipeline{create_graphics_pipeline({
        .vertex_shader = vertex.get(),
        .pixel_shader = pixel.get(),
        .render_target_formats = formats,
        .topology = primitive_topology::triangle_list,
        .rasterizer = {fill_mode::solid, cull_mode::none, front_face::clockwise},
        .render_target_blends = blends,
        .sample_count = 1
    })};
    ASSERT_TRUE(pipeline);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::clear, {.color = {0.0f, 1.0f, 0.0f, 1.0f}}}, {end_op::store}}}
    })};
    command_encoder* const commands{begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->draw(3);
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(pass));
    pipeline.reset();

    const auto request{readback(color->get(), {1, 1, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));

    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 4u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
}
}
