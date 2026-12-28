#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/color_ps.hpp"
#include "shader/instance_vs.hpp"
#include "shader/move_instances_cs.hpp"
#include "shader/position_vs.hpp"
#include "shader/rotate_cs.hpp"
#include "shader/stencil_ps.hpp"

namespace
{
struct instance
{
    float x;
    float y;
    float dx;
    float dy;
};

class structured_buffer_test : public graphics_test_base
{
protected:
    static nori::graphics::unique_compute_pipeline_handle make_move_pipeline()
    {
        constexpr std::array bindings{
            nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_uav, 0, nori::graphics::shader_stage::compute}
        };
        const nori::graphics::unique_shader_handle shader{nori::graphics::create_shader(std::as_bytes(std::span{move_instances_cs}))};
        return nori::graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings});
    }

    static nori::graphics::unique_render_pipeline_handle make_point_pipeline(std::span<const std::byte> vs, std::span<const std::byte> ps, std::span<const nori::graphics::shader_binding> bindings, nori::graphics::input_layout layout = {})
    {
        const nori::graphics::unique_shader_handle vertex{nori::graphics::create_shader(vs)};
        const nori::graphics::unique_shader_handle pixel{nori::graphics::create_shader(ps)};
        constexpr std::array formats{nori::graphics::texture_format::rgba8_unorm};
        constexpr std::array blends{nori::graphics::render_target_blend_desc{.write_mask = nori::graphics::color_write_mask::all}};
        const nori::graphics::render_pipeline_desc desc{
            .vertex_shader = vertex.get(),
            .pixel_shader = pixel.get(),
            .bindings = bindings,
            .render_target_formats = formats,
            .layout = layout,
            .topology = nori::graphics::primitive_topology::point_list,
            .rasterizer = {nori::graphics::fill_mode::solid, nori::graphics::cull_mode::none, nori::graphics::front_face::clockwise},
            .render_target_blends = blends,
            .sample_count = 1
        };
        return nori::graphics::create_render_pipeline(desc);
    }

    static nori::graphics::render_pass_handle begin_draw(nori::graphics::texture_handle target)
    {
        const std::array targets{nori::graphics::render_target_desc{target, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        return nori::graphics::begin_render_pass({.render_targets = targets});
    }

    static void move_instances(nori::graphics::compute_pipeline_handle pipeline, nori::graphics::buffer_handle buffer, std::uint32_t groups, std::uint32_t dispatch_count)
    {
        const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
        nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
        ASSERT_NE(commands, nullptr);
        commands->set_pipeline(pipeline);
        commands->set_buffer(0, buffer);
        for (std::uint32_t i{0}; i < dispatch_count; ++i)
        {
            commands->dispatch(groups);
        }
        nori::graphics::end_encode(commands);
        ASSERT_TRUE(nori::graphics::end_compute_pass(pass));
    }

    static constexpr nori::graphics::texture_desc target_desc{nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source};
};

TEST_F(structured_buffer_test, draws_updated_instances_and_retains_views_until_completion)
{
    const nori::graphics::unique_compute_pipeline_handle compute{make_move_pipeline()};
    ASSERT_TRUE(compute);
    constexpr std::array bindings{nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_srv, 0, nori::graphics::shader_stage::vertex}};
    const nori::graphics::unique_render_pipeline_handle render{make_point_pipeline(std::as_bytes(std::span{instance_vs}), std::as_bytes(std::span{stencil_ps}), bindings)};
    ASSERT_TRUE(render);
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture(target_desc)};
    ASSERT_TRUE(target);

    std::array<instance, 65> initial{};
    initial.front() = {-0.75f, 0.75f, 0.5f, 0.0f};
    initial.back() = {0.75f, -0.75f, -0.5f, 0.0f};
    constexpr nori::graphics::buffer_desc desc{sizeof(initial), nori::graphics::buffer_usage::shader_resource | nori::graphics::buffer_usage::unordered_access, nori::graphics::buffer_access::gpu_only, sizeof(instance)};
    nori::graphics::unique_buffer_handle instances{nori::graphics::create_buffer(desc, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(instances);

    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), instances.get(), 2, 1));
    const nori::graphics::render_pass_handle pass{begin_draw(target.get())};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(render.get());
    commands->set_buffer(0, instances.get());
    commands->draw_instanced(1, 65);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    instances.reset();
    initial.fill({});
    const nori::graphics::unique_buffer_handle replacement{nori::graphics::create_buffer(desc, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(replacement);

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, 4, 4})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    expect_pixel(pixels.value, 0, 0, {0, 0, 0, 0});
    expect_pixel(pixels.value, 1, 0, {255, 0, 0, 255});
    expect_pixel(pixels.value, 2, 3, {255, 0, 0, 255});
    expect_pixel(pixels.value, 3, 3, {0, 0, 0, 0});
}

TEST_F(structured_buffer_test, uses_accumulated_positions_as_vertices_and_upload_buffer_as_pixel_input)
{
    const nori::graphics::unique_compute_pipeline_handle compute{make_move_pipeline()};
    ASSERT_TRUE(compute);
    constexpr std::array bindings{nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_srv, 0, nori::graphics::shader_stage::pixel}};
    constexpr std::array elements{nori::graphics::input_element{"POSITION", 0, nori::graphics::input_element_format::float2, 0}};
    const nori::graphics::unique_render_pipeline_handle render{make_point_pipeline(std::as_bytes(std::span{position_vs}), std::as_bytes(std::span{color_ps}), bindings, {sizeof(instance), elements})};
    ASSERT_TRUE(render);
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture(target_desc)};
    ASSERT_TRUE(target);

    constexpr std::array initial{instance{-0.75f, 0.75f, 0.5f, 0.0f}};
    const nori::graphics::unique_buffer_handle vertices{nori::graphics::create_buffer({sizeof(initial), nori::graphics::buffer_usage::vertex | nori::graphics::buffer_usage::unordered_access, nori::graphics::buffer_access::gpu_only, sizeof(instance)}, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(vertices);
    constexpr std::array color{0.0f, 1.0f, 0.0f, 1.0f};
    const nori::graphics::unique_buffer_handle colors{nori::graphics::create_buffer({sizeof(color), nori::graphics::buffer_usage::shader_resource, nori::graphics::buffer_access::cpu_write, sizeof(color)})};
    ASSERT_TRUE(colors);
    ASSERT_TRUE(nori::graphics::update(colors.get(), 0, std::as_bytes(std::span{color})));

    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), vertices.get(), 1, 2));
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), vertices.get(), 1, 1));
    const nori::graphics::render_pass_handle pass{begin_draw(target.get())};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(render.get());
    commands->set_vertex_buffer(vertices.get(), sizeof(instance));
    commands->set_buffer(0, colors.get());
    commands->draw(1);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {3, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixel{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixel.status, nori::graphics::readback_status::ready);
    expect_pixel(pixel.value, 0, 0, {0, 255, 0, 255});
}

TEST_F(structured_buffer_test, keeps_bindings_across_scissor_changes_until_replaced)
{
    constexpr std::array bindings{nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_srv, 0, nori::graphics::shader_stage::vertex}};
    const nori::graphics::unique_render_pipeline_handle pipeline{make_point_pipeline(std::as_bytes(std::span{instance_vs}), std::as_bytes(std::span{stencil_ps}), bindings)};
    ASSERT_TRUE(pipeline);
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture(target_desc)};
    ASSERT_TRUE(target);
    constexpr std::array top{instance{-0.75f, 0.75f}, instance{-0.25f, 0.75f}};
    constexpr std::array bottom{instance{-0.75f, -0.75f}, instance{-0.25f, -0.75f}};
    constexpr nori::graphics::buffer_desc desc{sizeof(top), nori::graphics::buffer_usage::shader_resource, nori::graphics::buffer_access::gpu_only, sizeof(instance)};
    const nori::graphics::unique_buffer_handle first{nori::graphics::create_buffer(desc, std::as_bytes(std::span{top}))};
    const nori::graphics::unique_buffer_handle second{nori::graphics::create_buffer(desc, std::as_bytes(std::span{bottom}))};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::render_pass_handle pass{begin_draw(target.get())};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_buffer(0, first.get());
    commands->set_scissor_rect({0, 0, 1, 4});
    commands->draw_instanced(1, 2);
    commands->set_scissor_rect({1, 0, 1, 4});
    commands->draw_instanced(1, 2);
    commands->set_buffer(0, second.get());
    commands->draw_instanced(1, 2);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, 2, 4})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    expect_pixel(pixels.value, 0, 0, {255, 0, 0, 255});
    expect_pixel(pixels.value, 1, 0, {255, 0, 0, 255});
    expect_pixel(pixels.value, 0, 3, {0, 0, 0, 0});
    expect_pixel(pixels.value, 1, 3, {255, 0, 0, 255});
}

TEST_F(structured_buffer_test, swaps_buffers_between_dispatches_with_a_texture_output)
{
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_uav, 1, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_srv, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_uav, 0, nori::graphics::shader_stage::compute}
    };
    const nori::graphics::unique_shader_handle shader{nori::graphics::create_shader(std::as_bytes(std::span{rotate_cs}))};
    const nori::graphics::unique_compute_pipeline_handle pipeline{nori::graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings})};
    ASSERT_TRUE(pipeline);
    constexpr std::array color{1.0f, 0.0f, 0.0f, 1.0f};
    constexpr nori::graphics::buffer_desc desc{sizeof(color), nori::graphics::buffer_usage::shader_resource | nori::graphics::buffer_usage::unordered_access, nori::graphics::buffer_access::gpu_only, sizeof(color)};
    const nori::graphics::unique_buffer_handle first{nori::graphics::create_buffer(desc, std::as_bytes(std::span{color}))};
    ASSERT_TRUE(first);
    const nori::graphics::unique_buffer_handle second{nori::graphics::create_buffer(desc)};
    ASSERT_TRUE(second);
    const nori::graphics::unique_texture_handle output{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::unordered_access | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(output);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, output.get());
    commands->set_buffer(1, first.get());
    commands->set_buffer(2, second.get());
    commands->dispatch(1);
    commands->set_buffer(1, second.get());
    commands->set_buffer(2, first.get());
    commands->dispatch(1);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_compute_pass(pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(output.get(), {0, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixel{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixel.status, nori::graphics::readback_status::ready);
    expect_pixel(pixel.value, 0, 0, {0, 255, 0, 255});
}

TEST_F(structured_buffer_test, rejects_unavailable_buffer_views)
{
    const nori::graphics::unique_compute_pipeline_handle pipeline{make_move_pipeline()};
    ASSERT_TRUE(pipeline);
    const nori::graphics::unique_buffer_handle input{nori::graphics::create_buffer({sizeof(instance), nori::graphics::buffer_usage::shader_resource, nori::graphics::buffer_access::gpu_only, sizeof(instance)})};
    ASSERT_TRUE(input);
    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_buffer(0, input.get());
    commands->dispatch(1);
    nori::graphics::end_encode(commands);
    EXPECT_FALSE(nori::graphics::end_compute_pass(pass));
    ASSERT_TRUE(nori::graphics::end_frame());
}

TEST_F(structured_buffer_test, rejects_buffer_uav_in_render_pipeline)
{
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_srv, 0, nori::graphics::shader_stage::vertex},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::buffer_uav, 0, nori::graphics::shader_stage::pixel}
    };
    EXPECT_FALSE(make_point_pipeline(std::as_bytes(std::span{instance_vs}), std::as_bytes(std::span{stencil_ps}), bindings));
}
} // namespace
