#include <array>
#include <cstddef>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/comparison_ps.hpp"
#include "shader/stencil_vs.hpp"

namespace
{
class sampler_test : public graphics_test_base
{
protected:
    static void expect_samples(nori::graphics::sampler_desc desc, std::array<int, 4> left, std::array<int, 4> right)
    {
        const nori::graphics::unique_texture_handle depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 2, 1, 1, 1, nori::graphics::texture_usage::depth_stencil | nori::graphics::texture_usage::shader_resource})};
        const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 2, 1, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
        ASSERT_TRUE(depth);
        ASSERT_TRUE(color);
        const nori::graphics::unique_sampler_handle comparison{nori::graphics::create_sampler(desc)};
        const nori::graphics::unique_sampler_handle point{nori::graphics::create_sampler({})};
        ASSERT_TRUE(comparison);
        ASSERT_TRUE(point);

        const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(std::as_bytes(std::span{stencil_vs}))};
        const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(std::as_bytes(std::span{comparison_ps}))};
        ASSERT_TRUE(vertex);
        ASSERT_TRUE(pixel);
        const nori::graphics::unique_render_pipeline_handle write_depth{nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .depth_stencil_format = nori::graphics::texture_format::d32_float, .topology = nori::graphics::primitive_topology::triangle_list, .depth = nori::graphics::depth_desc{true, nori::graphics::compare_op::less}, .sample_count = 1})};
        ASSERT_TRUE(write_depth);
        constexpr std::array bindings{
            nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_srv, 0, nori::graphics::shader_stage::pixel},
            nori::graphics::shader_binding{nori::graphics::shader_binding_type::sampler, 0, nori::graphics::shader_stage::pixel},
            nori::graphics::shader_binding{nori::graphics::shader_binding_type::sampler, 1, nori::graphics::shader_stage::pixel}
        };
        constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
        constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
        const nori::graphics::unique_render_pipeline_handle sample_depth{nori::graphics::create_render_pipeline({.vertex_shader = vertex.get(), .pixel_shader = pixel.get(), .bindings = bindings, .render_target_formats = formats, .topology = nori::graphics::primitive_topology::triangle_list, .render_target_blends = blends, .sample_count = 1})};
        ASSERT_TRUE(sample_depth);

        ASSERT_TRUE(nori::graphics::begin_frame());
        const nori::graphics::depth_stencil_desc target{
            .target = depth.get(),
            .depth_begin = {nori::graphics::begin_op::clear, {.depth = 1.0f}},
            .depth_end = {nori::graphics::end_op::store}
        };
        const nori::graphics::render_pass_handle depth_pass{nori::graphics::begin_render_pass({.depth_stencil = target})};
        nori::graphics::render_encoder* const writer{nori::graphics::begin_encode(depth_pass)};
        writer->set_pipeline(write_depth.get());
        writer->set_scissor_rect({0, 0, 1, 1});
        writer->draw(3);
        nori::graphics::end_encode(writer);
        ASSERT_TRUE(nori::graphics::end_render_pass(depth_pass));

        const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::discard}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle color_pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::render_encoder* const reader{nori::graphics::begin_encode(color_pass)};
        reader->set_pipeline(sample_depth.get());
        reader->set_texture(0, depth.get());
        reader->set_sampler(1, comparison.get());
        reader->set_sampler(2, point.get());
        reader->draw(3);
        nori::graphics::end_encode(reader);
        ASSERT_TRUE(nori::graphics::end_render_pass(color_pass));

        const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {0, 0, 2, 1})};
        ASSERT_TRUE(request);
        const auto frame{nori::graphics::end_frame()};
        ASSERT_TRUE(frame);
        ASSERT_TRUE(nori::graphics::wait(*frame));
        const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
        ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
        expect_pixel(pixels.value, 0, 0, left);
        expect_pixel(pixels.value, 1, 0, right);
    }
};

TEST_F(sampler_test, compares_reference_to_point_sampled_depth)
{
    expect_samples({.comparison = nori::graphics::compare_op::less_equal}, {0, 255, 0, 128}, {255, 255, 255, 255});
    expect_samples({.comparison = nori::graphics::compare_op::greater_equal}, {255, 255, 255, 128}, {0, 0, 255, 255});
}

TEST_F(sampler_test, filters_comparison_results_linearly)
{
    expect_samples({.min_filter = nori::graphics::sampler_filter::linear,
                       .mag_filter = nori::graphics::sampler_filter::linear,
                       .comparison = nori::graphics::compare_op::less_equal},
        {64, 255, 64, 128}, {191, 255, 191, 255});
}

TEST_F(sampler_test, distinguishes_never_from_an_ordinary_sampler)
{
    expect_samples({.comparison = nori::graphics::compare_op::never}, {0, 0, 0, 128}, {0, 0, 0, 255});
}
} // namespace
