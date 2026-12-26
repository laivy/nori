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
namespace graphics = nori::graphics;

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
    static graphics::unique_compute_pipeline_handle make_move_pipeline()
    {
        constexpr std::array bindings{
            graphics::shader_binding{graphics::shader_binding_type::buffer_uav, 0, graphics::shader_stage::compute}
        };
        const graphics::unique_shader_handle shader{graphics::create_shader(std::as_bytes(std::span{move_instances_cs}))};
        return graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings});
    }

    static graphics::unique_render_pipeline_handle make_point_pipeline(std::span<const std::byte> vs, std::span<const std::byte> ps, std::span<const graphics::shader_binding> bindings, graphics::input_layout layout = {})
    {
        const graphics::unique_shader_handle vertex{graphics::create_shader(vs)};
        const graphics::unique_shader_handle pixel{graphics::create_shader(ps)};
        constexpr std::array formats{graphics::texture_format::rgba8_unorm};
        constexpr std::array blends{graphics::render_target_blend_desc{.write_mask = graphics::color_write_mask::all}};
        const graphics::render_pipeline_desc desc{
            .vertex_shader = vertex.get(),
            .pixel_shader = pixel.get(),
            .bindings = bindings,
            .render_target_formats = formats,
            .layout = layout,
            .topology = graphics::primitive_topology::point_list,
            .rasterizer = {graphics::fill_mode::solid, graphics::cull_mode::none, graphics::front_face::clockwise},
            .render_target_blends = blends,
            .sample_count = 1
        };
        return graphics::create_render_pipeline(desc);
    }

    static graphics::render_pass_handle begin_draw(graphics::texture_handle target)
    {
        const std::array targets{graphics::render_target_desc{target, {graphics::begin_op::clear}, {graphics::end_op::store}}};
        return graphics::begin_render_pass({.render_targets = targets});
    }

    static void move_instances(graphics::compute_pipeline_handle pipeline, graphics::buffer_handle buffer, std::uint32_t groups, std::uint32_t dispatch_count)
    {
        const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
        graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
        ASSERT_NE(commands, nullptr);
        commands->set_pipeline(pipeline);
        commands->set_buffer(0, buffer);
        for (std::uint32_t i{0}; i < dispatch_count; ++i)
        {
            commands->dispatch(groups);
        }
        graphics::end_encode(commands);
        ASSERT_TRUE(graphics::end_compute_pass(pass));
    }

    static constexpr graphics::texture_desc target_desc{graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, graphics::texture_usage::render_target | graphics::texture_usage::copy_source};
};

TEST_F(structured_buffer_test, draws_updated_instances_and_retains_views_until_completion)
{
    const graphics::unique_compute_pipeline_handle compute{make_move_pipeline()};
    ASSERT_TRUE(compute);
    constexpr std::array bindings{graphics::shader_binding{graphics::shader_binding_type::buffer_srv, 0, graphics::shader_stage::vertex}};
    const graphics::unique_render_pipeline_handle render{make_point_pipeline(std::as_bytes(std::span{instance_vs}), std::as_bytes(std::span{stencil_ps}), bindings)};
    ASSERT_TRUE(render);
    const auto target{graphics::create_texture(target_desc)};
    ASSERT_TRUE(target);

    std::array<instance, 65> initial{};
    initial.front() = {-0.75f, 0.75f, 0.5f, 0.0f};
    initial.back() = {0.75f, -0.75f, -0.5f, 0.0f};
    constexpr graphics::buffer_desc desc{sizeof(initial), graphics::buffer_usage::shader_resource | graphics::buffer_usage::unordered_access, graphics::buffer_access::gpu_only, sizeof(instance)};
    auto instances{graphics::create_buffer(desc, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(instances);

    ASSERT_TRUE(graphics::begin_frame());
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), instances->get(), 2, 1));
    const graphics::render_pass_handle pass{begin_draw(target->get())};
    graphics::render_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(render.get());
    commands->set_buffer(0, instances->get());
    commands->draw_instanced(1, 65);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_render_pass(pass));
    instances->reset();
    initial.fill({});
    const auto replacement{graphics::create_buffer(desc, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(replacement);

    const auto request{graphics::readback(target->get(), {0, 0, 4, 4})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));
    const graphics::readback_result pixels{graphics::poll(request->get())};
    ASSERT_EQ(pixels.status, graphics::readback_status::ready);
    expect_pixel(pixels.value, 0, 0, {0, 0, 0, 0});
    expect_pixel(pixels.value, 1, 0, {255, 0, 0, 255});
    expect_pixel(pixels.value, 2, 3, {255, 0, 0, 255});
    expect_pixel(pixels.value, 3, 3, {0, 0, 0, 0});
}

TEST_F(structured_buffer_test, uses_accumulated_positions_as_vertices_and_upload_buffer_as_pixel_input)
{
    const graphics::unique_compute_pipeline_handle compute{make_move_pipeline()};
    ASSERT_TRUE(compute);
    constexpr std::array bindings{graphics::shader_binding{graphics::shader_binding_type::buffer_srv, 0, graphics::shader_stage::pixel}};
    constexpr std::array elements{graphics::input_element{"POSITION", 0, graphics::input_element_format::float2, 0}};
    const graphics::unique_render_pipeline_handle render{make_point_pipeline(std::as_bytes(std::span{position_vs}), std::as_bytes(std::span{color_ps}), bindings, {sizeof(instance), elements})};
    ASSERT_TRUE(render);
    const auto target{graphics::create_texture(target_desc)};
    ASSERT_TRUE(target);

    constexpr std::array initial{instance{-0.75f, 0.75f, 0.5f, 0.0f}};
    const auto vertices{graphics::create_buffer({sizeof(initial), graphics::buffer_usage::vertex | graphics::buffer_usage::unordered_access, graphics::buffer_access::gpu_only, sizeof(instance)}, std::as_bytes(std::span{initial}))};
    ASSERT_TRUE(vertices);
    constexpr std::array color{0.0f, 1.0f, 0.0f, 1.0f};
    const auto colors{graphics::create_buffer({sizeof(color), graphics::buffer_usage::shader_resource, graphics::buffer_access::cpu_write, sizeof(color)})};
    ASSERT_TRUE(colors);
    ASSERT_TRUE(graphics::update(colors->get(), 0, std::as_bytes(std::span{color})));

    ASSERT_TRUE(graphics::begin_frame());
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), vertices->get(), 1, 2));
    ASSERT_NO_FATAL_FAILURE(move_instances(compute.get(), vertices->get(), 1, 1));
    const graphics::render_pass_handle pass{begin_draw(target->get())};
    graphics::render_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(render.get());
    commands->set_vertex_buffer(vertices->get(), sizeof(instance));
    commands->set_buffer(0, colors->get());
    commands->draw(1);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_render_pass(pass));

    const auto request{graphics::readback(target->get(), {3, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));
    const graphics::readback_result pixel{graphics::poll(request->get())};
    ASSERT_EQ(pixel.status, graphics::readback_status::ready);
    expect_pixel(pixel.value, 0, 0, {0, 255, 0, 255});
}

TEST_F(structured_buffer_test, swaps_buffers_between_dispatches_with_a_texture_output)
{
    constexpr std::array bindings{
        graphics::shader_binding{graphics::shader_binding_type::texture_uav, 1, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::buffer_srv, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::buffer_uav, 0, graphics::shader_stage::compute}
    };
    const graphics::unique_shader_handle shader{graphics::create_shader(std::as_bytes(std::span{rotate_cs}))};
    const graphics::unique_compute_pipeline_handle pipeline{graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings})};
    ASSERT_TRUE(pipeline);
    constexpr std::array color{1.0f, 0.0f, 0.0f, 1.0f};
    constexpr graphics::buffer_desc desc{sizeof(color), graphics::buffer_usage::shader_resource | graphics::buffer_usage::unordered_access, graphics::buffer_access::gpu_only, sizeof(color)};
    const auto first{graphics::create_buffer(desc, std::as_bytes(std::span{color}))};
    ASSERT_TRUE(first);
    const auto second{graphics::create_buffer(desc)};
    ASSERT_TRUE(second);
    const auto output{graphics::create_texture({graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, graphics::texture_usage::unordered_access | graphics::texture_usage::copy_source})};
    ASSERT_TRUE(output);

    ASSERT_TRUE(graphics::begin_frame());
    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, output->get());
    commands->set_buffer(1, first->get());
    commands->set_buffer(2, second->get());
    commands->dispatch(1);
    commands->set_buffer(1, second->get());
    commands->set_buffer(2, first->get());
    commands->dispatch(1);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_compute_pass(pass));

    const auto request{graphics::readback(output->get(), {0, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));
    const graphics::readback_result pixel{graphics::poll(request->get())};
    ASSERT_EQ(pixel.status, graphics::readback_status::ready);
    expect_pixel(pixel.value, 0, 0, {0, 255, 0, 255});
}

TEST_F(structured_buffer_test, rejects_unavailable_buffer_views)
{
    const graphics::unique_compute_pipeline_handle pipeline{make_move_pipeline()};
    ASSERT_TRUE(pipeline);
    const auto input{graphics::create_buffer({sizeof(instance), graphics::buffer_usage::shader_resource, graphics::buffer_access::gpu_only, sizeof(instance)})};
    ASSERT_TRUE(input);
    ASSERT_TRUE(graphics::begin_frame());
    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_buffer(0, input->get());
    commands->dispatch(1);
    graphics::end_encode(commands);
    EXPECT_FALSE(graphics::end_compute_pass(pass));
    ASSERT_TRUE(graphics::end_frame());
}

TEST_F(structured_buffer_test, rejects_buffer_uav_in_render_pipeline)
{
    constexpr std::array bindings{
        graphics::shader_binding{graphics::shader_binding_type::buffer_srv, 0, graphics::shader_stage::vertex},
        graphics::shader_binding{graphics::shader_binding_type::buffer_uav, 0, graphics::shader_stage::pixel}
    };
    EXPECT_FALSE(make_point_pipeline(std::as_bytes(std::span{instance_vs}), std::as_bytes(std::span{stencil_ps}), bindings));
}
} // namespace
