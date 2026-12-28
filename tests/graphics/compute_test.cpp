#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>

#include "graphics_test_helpers.hpp"
#include "shader/accumulate_cs.hpp"
#include "shader/filter_cs.hpp"

namespace
{
class compute_test : public graphics_test_base
{
protected:
    static nori::graphics::unique_compute_pipeline_handle make_pipeline(std::span<const std::byte> bytecode, std::span<const nori::graphics::shader_binding> bindings)
    {
        const nori::graphics::unique_shader_handle shader{nori::graphics::create_shader(bytecode)};
        return nori::graphics::create_compute_pipeline({.compute_shader = shader.get(), .bindings = bindings});
    }
};

TEST_F(compute_test, samples_render_target_and_draws_output_in_same_frame)
{
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_srv, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_uav, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::sampler, 0, nori::graphics::shader_stage::compute}
    };
    nori::graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{filter_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const nori::graphics::unique_sampler_handle sampler{nori::graphics::create_sampler({})};
    ASSERT_TRUE(sampler);
    const nori::graphics::unique_texture_handle input{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle output{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, nori::graphics::texture_usage::unordered_access | nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 13, 9, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(input);
    ASSERT_TRUE(output);
    ASSERT_TRUE(target);

    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array sources{nori::graphics::render_target_desc{input.get(), {nori::graphics::begin_op::clear, {.color = {1, 0, 0, 1}}}, {nori::graphics::end_op::store}}};
    ASSERT_TRUE(nori::graphics::end_render_pass(nori::graphics::begin_render_pass({.render_targets = sources})));

    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, input.get());
    commands->set_texture(1, output.get());
    commands->set_sampler(2, sampler.get());
    commands->dispatch(2, 2);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_compute_pass(pass));
    pipeline.reset();

    const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle draw_pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const draw{nori::graphics::begin_encode(draw_pass)};
    draw->draw_texture({.texture = output.get()});
    nori::graphics::end_encode(draw);
    ASSERT_TRUE(nori::graphics::end_render_pass(draw_pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {12, 8, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixel{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixel.value.data.size(), 4u);
    EXPECT_EQ(pixel.value.data[0], std::byte{0});
    EXPECT_EQ(pixel.value.data[1], std::byte{0});
    EXPECT_EQ(pixel.value.data[2], std::byte{255});
    EXPECT_EQ(pixel.value.data[3], std::byte{255});
}

TEST_F(compute_test, swaps_input_and_output_between_dispatches)
{
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_uav, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::sampler, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_srv, 0, nori::graphics::shader_stage::compute}
    };
    const nori::graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{filter_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const nori::graphics::unique_sampler_handle sampler{nori::graphics::create_sampler({})};
    ASSERT_TRUE(sampler);
    constexpr nori::graphics::texture_desc desc{nori::graphics::texture_format::rgba8_unorm, 2, 2, 2, 1, nori::graphics::texture_usage::unordered_access | nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination | nori::graphics::texture_usage::copy_source};
    const nori::graphics::unique_texture_handle first{nori::graphics::create_texture(desc)};
    const nori::graphics::unique_texture_handle second{nori::graphics::create_texture(desc)};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    ASSERT_TRUE(nori::graphics::begin_frame());
    constexpr std::array<std::uint8_t, 4> color{10, 20, 30, 255};
    constexpr std::array pixels{color, color, color, color};
    ASSERT_TRUE(nori::graphics::update(first.get(), {0, 0, 2, 2}, {std::as_bytes(std::span{pixels}), 8}));
    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
    commands->set_pipeline(pipeline.get());
    commands->set_texture(0, second.get());
    commands->set_sampler(1, sampler.get());
    commands->set_texture(2, first.get());
    commands->dispatch(1);
    commands->set_texture(0, first.get());
    commands->set_texture(2, second.get());
    commands->dispatch(1);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_compute_pass(pass));
    const nori::graphics::unique_readback_handle source{nori::graphics::readback(first.get(), {0, 0, 1, 1})};
    const nori::graphics::unique_readback_handle filtered{nori::graphics::readback(second.get(), {0, 0, 1, 1})};
    ASSERT_TRUE(source);
    ASSERT_TRUE(filtered);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result original{nori::graphics::poll(source.get())};
    const nori::graphics::readback_result swapped{nori::graphics::poll(filtered.get())};
    ASSERT_EQ(original.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(swapped.status, nori::graphics::readback_status::ready);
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
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::constant_buffer, 0, nori::graphics::shader_stage::compute},
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_uav, 0, nori::graphics::shader_stage::compute}
    };
    const nori::graphics::unique_compute_pipeline_handle pipeline{make_pipeline(std::as_bytes(std::span{accumulate_cs}), bindings)};
    ASSERT_TRUE(pipeline);
    const nori::graphics::unique_texture_handle output{nori::graphics::create_texture({nori::graphics::texture_format::r32_float, 1, 1, 1, 1, nori::graphics::texture_usage::unordered_access | nori::graphics::texture_usage::copy_destination | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(output);
    constexpr std::array initial{0.0f};
    constexpr std::array last{4.0f};
    const nori::graphics::unique_buffer_handle constant{nori::graphics::create_buffer({256, nori::graphics::buffer_usage::constant, nori::graphics::buffer_access::gpu_only}, std::as_bytes(std::span{last}))};
    ASSERT_TRUE(constant);

    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(output.get(), {0, 0, 1, 1}, {std::as_bytes(std::span{initial}), 4}));
    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const second{nori::graphics::begin_encode(pass)};
    nori::graphics::compute_encoder* const first{nori::graphics::begin_encode(pass)};
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);

    std::array increment{1.0f};
    first->set_pipeline(pipeline.get());
    first->set_texture(1, output.get());
    first->set_constant_buffer(0, std::as_bytes(std::span{increment}));
    first->dispatch(1);
    first->dispatch(1);
    increment[0] = 2.0f;
    first->set_constant_buffer(0, std::as_bytes(std::span{increment}));
    first->dispatch(1);
    nori::graphics::end_encode(first);

    increment[0] = 3.0f;
    const auto upload{nori::graphics::create_frame_upload_buffer(nori::graphics::buffer_usage::constant, std::as_bytes(std::span{increment}))};
    ASSERT_TRUE(upload);
    second->set_pipeline(pipeline.get());
    second->set_texture(1, output.get());
    second->set_constant_buffer(0, *upload);
    second->dispatch(1);
    nori::graphics::end_encode(second);
    ASSERT_TRUE(nori::graphics::end_compute_pass(pass));

    const nori::graphics::compute_pass_handle next{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(next)};
    commands->set_pipeline(pipeline.get());
    commands->set_texture(1, output.get());
    commands->set_constant_buffer(0, constant.get());
    commands->dispatch(1);
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_compute_pass(next));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(output.get(), {0, 0, 1, 1})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result pixel{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixel.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixel.value.data.size(), sizeof(float));
    float value{};
    std::memcpy(&value, pixel.value.data.data(), sizeof(value));
    EXPECT_EQ(value, 42.0f);
}

TEST_F(compute_test, waits_for_active_encoders_and_expires_passes)
{
    ASSERT_TRUE(nori::graphics::begin_frame());
    const nori::graphics::compute_pass_handle pass{nori::graphics::begin_compute_pass()};
    nori::graphics::compute_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    EXPECT_FALSE(nori::graphics::end_compute_pass(pass));
    EXPECT_EQ(nori::graphics::end_frame(), std::unexpected{nori::graphics::error_code::encoder_active});
    nori::graphics::end_encode(commands);
    EXPECT_TRUE(nori::graphics::end_compute_pass(pass));
    EXPECT_FALSE(nori::graphics::end_compute_pass(pass));
    EXPECT_EQ(nori::graphics::begin_encode(pass), nullptr);
    const nori::graphics::compute_pass_handle unfinished{nori::graphics::begin_compute_pass()};
    ASSERT_TRUE(nori::graphics::end_frame());
    EXPECT_EQ(nori::graphics::begin_encode(unfinished), nullptr);
}

TEST_F(compute_test, rejects_non_compute_binding_visibility)
{
    constexpr std::array bindings{
        nori::graphics::shader_binding{nori::graphics::shader_binding_type::texture_srv, 0, nori::graphics::shader_stage::pixel}
    };
    EXPECT_FALSE(make_pipeline(std::as_bytes(std::span{filter_cs}), bindings));
}

TEST_F(compute_test, rejects_unsupported_uav_textures)
{
    constexpr nori::graphics::texture_usage usage{nori::graphics::texture_usage::unordered_access};
    EXPECT_FALSE(nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 4, usage}));
    EXPECT_FALSE(nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 4, 4, 1, 1, usage}));
    EXPECT_FALSE(nori::graphics::create_texture({nori::graphics::texture_format::bc7_unorm, 4, 4, 1, 1, usage}));
}
} // namespace
