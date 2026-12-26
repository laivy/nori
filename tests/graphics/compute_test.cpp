#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/accumulate_cs.hpp"
#include "shader/filter_cs.hpp"

namespace
{
namespace graphics = nori::graphics;

class compute_test : public graphics_test_base
{
protected:
    static graphics::unique_compute_pipeline_handle make_pipeline(std::span<const std::byte> bytecode, std::span<const graphics::shader_binding> bindings)
    {
        const graphics::unique_shader_handle shader{graphics::create_shader(bytecode)};
        return graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings});
    }
};

TEST_F(compute_test, samples_render_target_and_draws_output_in_same_frame)
{
    constexpr std::array bindings{
        graphics::shader_binding{graphics::shader_binding_type::texture_srv, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::texture_uav, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::sampler, 0, graphics::shader_stage::compute}
    };
    graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{filter_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const graphics::unique_sampler_handle sampler{graphics::create_sampler({})};
    ASSERT_TRUE(sampler);
    const auto input{graphics::create_texture({graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, graphics::texture_usage::render_target | graphics::texture_usage::shader_resource})};
    const auto output{graphics::create_texture({graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, graphics::texture_usage::unordered_access | graphics::texture_usage::shader_resource})};
    const auto target{graphics::create_texture({graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, graphics::texture_usage::render_target | graphics::texture_usage::copy_source})};
    ASSERT_TRUE(input);
    ASSERT_TRUE(output);
    ASSERT_TRUE(target);

    ASSERT_TRUE(graphics::begin_frame());
    const std::array sources{graphics::render_target_desc{input->get(), {graphics::begin_op::clear, {.color = {1, 0, 0, 1}}}, {graphics::end_op::store}}};
    ASSERT_TRUE(graphics::end_render_pass(graphics::begin_render_pass({.render_targets = sources})));

    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, input->get());
    commands->set_texture(1, output->get());
    commands->set_sampler(2, sampler.get());
    commands->dispatch(2, 2);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_compute_pass(pass));
    pipeline.reset();

    const std::array targets{graphics::render_target_desc{target->get(), {graphics::begin_op::clear}, {graphics::end_op::store}}};
    const graphics::render_pass_handle draw_pass{graphics::begin_render_pass({.render_targets = targets})};
    graphics::render_encoder* const draw{graphics::begin_encode(draw_pass)};
    draw->draw_texture({.texture = output->get()});
    graphics::end_encode(draw);
    ASSERT_TRUE(graphics::end_render_pass(draw_pass));

    const auto request{graphics::readback(target->get(), {12, 8, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));
    const graphics::readback_result pixel{graphics::poll(request->get())};
    ASSERT_EQ(pixel.status, graphics::readback_status::ready);
    ASSERT_EQ(pixel.value.data.size(), 4u);
    EXPECT_EQ(pixel.value.data[0], std::byte{0});
    EXPECT_EQ(pixel.value.data[1], std::byte{0});
    EXPECT_EQ(pixel.value.data[2], std::byte{255});
    EXPECT_EQ(pixel.value.data[3], std::byte{255});
}

TEST_F(compute_test, swaps_input_and_output_between_dispatches)
{
    constexpr std::array bindings{
        graphics::shader_binding{graphics::shader_binding_type::texture_uav, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::sampler, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::texture_srv, 0, graphics::shader_stage::compute}
    };
    const graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{filter_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const graphics::unique_sampler_handle sampler{graphics::create_sampler({})};
    ASSERT_TRUE(sampler);
    constexpr graphics::texture_desc desc{graphics::texture_format::rgba8_unorm, 2, 2, 2, 1, graphics::texture_usage::unordered_access | graphics::texture_usage::shader_resource | graphics::texture_usage::copy_destination | graphics::texture_usage::copy_source};
    const auto first{graphics::create_texture(desc)};
    const auto second{graphics::create_texture(desc)};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    ASSERT_TRUE(graphics::begin_frame());
    constexpr std::array<std::uint8_t, 4> color{10, 20, 30, 255};
    constexpr std::array pixels{color, color, color, color};
    ASSERT_TRUE(graphics::update(first->get(), {0, 0, 2, 2}, {std::as_bytes(std::span{pixels}), 8}));
    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, second->get());
    commands->set_sampler(1, sampler.get());
    commands->set_texture(2, first->get());
    commands->dispatch(1);
    commands->set_texture(0, first->get());
    commands->set_texture(2, second->get());
    commands->dispatch(1);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_compute_pass(pass));
    const auto source{graphics::readback(first->get(), {0, 0, 1, 1})};
    const auto filtered{graphics::readback(second->get(), {0, 0, 1, 1})};
    ASSERT_TRUE(source);
    ASSERT_TRUE(filtered);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));

    const graphics::readback_result original{graphics::poll(source->get())};
    const graphics::readback_result swapped{graphics::poll(filtered->get())};
    ASSERT_EQ(original.status, graphics::readback_status::ready);
    ASSERT_EQ(swapped.status, graphics::readback_status::ready);
    ASSERT_EQ(original.value.data.size(), 4u);
    ASSERT_EQ(swapped.value.data.size(), 4u);
    EXPECT_EQ(original.value.data[0], std::byte{30});
    EXPECT_EQ(original.value.data[1], std::byte{10});
    EXPECT_EQ(original.value.data[2], std::byte{20});
    EXPECT_EQ(swapped.value.data[0], std::byte{20});
    EXPECT_EQ(swapped.value.data[1], std::byte{30});
    EXPECT_EQ(swapped.value.data[2], std::byte{10});
}

TEST_F(compute_test, orders_uav_access_across_dispatches_encoders_and_passes)
{
    constexpr std::array bindings{
        graphics::shader_binding{graphics::shader_binding_type::constant_buffer, 0, graphics::shader_stage::compute},
        graphics::shader_binding{graphics::shader_binding_type::texture_uav, 0, graphics::shader_stage::compute}
    };
    const graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{accumulate_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const auto output{graphics::create_texture({graphics::texture_format::r32_float, 1, 1, 1, 1, graphics::texture_usage::unordered_access | graphics::texture_usage::copy_destination | graphics::texture_usage::copy_source})};
    ASSERT_TRUE(output);
    constexpr std::array initial{0.0f};
    constexpr std::array last{4.0f};
    const auto constant{graphics::create_buffer({256, graphics::buffer_usage::constant, graphics::buffer_access::gpu_only}, std::as_bytes(std::span{last}))};
    ASSERT_TRUE(constant);

    ASSERT_TRUE(graphics::begin_frame());
    ASSERT_TRUE(graphics::update(output->get(), {0, 0, 1, 1}, {std::as_bytes(std::span{initial}), 4}));
    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const second{graphics::begin_encode(pass)};
    graphics::compute_encoder* const first{graphics::begin_encode(pass)};
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);

    std::array increment{1.0f};
    first->set_pipeline(pipeline.get());
    first->set_texture(1, output->get());
    first->set_constant_buffer(0, std::as_bytes(std::span{increment}));
    first->dispatch(1);
    first->dispatch(1);
    increment[0] = 2.0f;
    first->set_constant_buffer(0, std::as_bytes(std::span{increment}));
    first->dispatch(1);
    graphics::end_encode(first);

    increment[0] = 3.0f;
    const auto upload{graphics::create_frame_upload_buffer(graphics::buffer_usage::constant, std::as_bytes(std::span{increment}))};
    ASSERT_TRUE(upload);
    second->set_pipeline(pipeline.get());
    second->set_texture(1, output->get());
    second->set_constant_buffer(0, *upload);
    second->dispatch(1);
    graphics::end_encode(second);
    ASSERT_TRUE(graphics::end_compute_pass(pass));

    const graphics::compute_pass_handle next{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(next)};
    commands->set_pipeline(pipeline.get());
    commands->set_texture(1, output->get());
    commands->set_constant_buffer(0, constant->get());
    commands->dispatch(1);
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_compute_pass(next));

    const auto request{graphics::readback(output->get(), {0, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));
    const graphics::readback_result pixel{graphics::poll(request->get())};
    ASSERT_EQ(pixel.status, graphics::readback_status::ready);
    ASSERT_EQ(pixel.value.data.size(), sizeof(float));
    float value{};
    std::memcpy(&value, pixel.value.data.data(), sizeof(value));
    EXPECT_EQ(value, 42.0f);
}

TEST_F(compute_test, waits_for_active_encoders_and_expires_passes)
{
    ASSERT_TRUE(graphics::begin_frame());
    const graphics::compute_pass_handle pass{graphics::begin_compute_pass()};
    graphics::compute_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    EXPECT_FALSE(graphics::end_compute_pass(pass));
    EXPECT_EQ(graphics::end_frame(), std::unexpected{graphics::error_code::encoder_active});
    graphics::end_encode(commands);
    EXPECT_TRUE(graphics::end_compute_pass(pass));
    EXPECT_FALSE(graphics::end_compute_pass(pass));
    EXPECT_EQ(graphics::begin_encode(pass), nullptr);
    const graphics::compute_pass_handle unfinished{graphics::begin_compute_pass()};
    ASSERT_TRUE(graphics::end_frame());
    EXPECT_EQ(graphics::begin_encode(unfinished), nullptr);
}

TEST_F(compute_test, rejects_unsupported_uav_textures)
{
    constexpr graphics::texture_usage usage{graphics::texture_usage::unordered_access};
    EXPECT_EQ(graphics::create_texture({graphics::texture_format::rgba8_unorm, 4, 4, 1, 4, usage}), std::unexpected{graphics::error_code::unsupported});
    EXPECT_EQ(graphics::create_texture({graphics::texture_format::d32_float, 4, 4, 1, 1, usage}), std::unexpected{graphics::error_code::unsupported});
    EXPECT_EQ(graphics::create_texture({graphics::texture_format::bc7_unorm, 4, 4, 1, 1, usage}), std::unexpected{graphics::error_code::unsupported});
}
} // namespace
