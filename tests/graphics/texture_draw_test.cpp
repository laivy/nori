#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>

#include "graphics_test_helpers.hpp"

namespace
{
using pixel = std::array<std::uint8_t, 4>;

constexpr pixel red{255, 0, 0, 255};
constexpr pixel green{0, 255, 0, 255};
constexpr pixel blue{0, 0, 255, 255};
constexpr pixel white{255, 255, 255, 255};
constexpr pixel yellow{255, 255, 0, 255};

class texture_draw_test : public graphics_test_base
{
protected:
    template <typename Draw>
    void render(Draw draw)
    {
        const nori::graphics::unique_texture_handle image{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 2, 2, 2, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
        const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 8, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
        ASSERT_TRUE(image);
        ASSERT_TRUE(target);
        ASSERT_TRUE(nori::graphics::begin_frame());
        constexpr std::array texels{red, green, blue, white};
        ASSERT_TRUE(nori::graphics::update(image.get(), {0, 0, 2, 2}, {std::as_bytes(std::span{texels}), 8}));
        ASSERT_TRUE(nori::graphics::update(image.get(), {0, 0, 1, 1, 1}, {std::as_bytes(std::span{yellow}), 4}));

        const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
        draw(*commands, image.get());
        nori::graphics::end_encode(commands);
        ASSERT_TRUE(nori::graphics::end_render_pass(pass));
        const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, 8, 4})};
        ASSERT_TRUE(request);
        const auto frame{nori::graphics::end_frame()};
        ASSERT_TRUE(frame);
        ASSERT_TRUE(nori::graphics::wait(*frame));
        nori::graphics::readback_result result{nori::graphics::poll(request.get())};
        ASSERT_EQ(result.status, nori::graphics::readback_status::ready);
        pixels_ = std::move(result.value);
    }

    void expect_pixel(std::size_t x, std::size_t y, pixel expected) const
    {
        graphics_test_base::expect_pixel(pixels_, x, y, {expected[0], expected[1], expected[2], expected[3]});
    }

private:
    nori::graphics::texture_readback pixels_;
};

TEST_F(texture_draw_test, draws_at_native_size_and_isolates_scaled_atlas_regions_and_mips)
{
    ASSERT_NO_FATAL_FAILURE(render([](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.draw_texture({.texture = image, .position = {1, 1}});
        commands.draw_texture({.texture = image, .position = {3, 0}, .size = {4, 4}, .source = nori::graphics::texture_region{1, 0, 1, 1}});
        commands.draw_texture({.texture = image, .position = {7, 0}, .source = nori::graphics::texture_region{0, 0, 1, 1, 1}});
    }));
    expect_pixel(0, 1, {});
    expect_pixel(1, 1, red);
    expect_pixel(2, 1, green);
    expect_pixel(1, 2, blue);
    expect_pixel(2, 2, white);
    expect_pixel(3, 3, green);
    expect_pixel(6, 0, green);
    expect_pixel(7, 0, yellow);
    expect_pixel(7, 1, {});
}

TEST_F(texture_draw_test, rotates_clockwise_about_local_origin_and_flips_each_axis)
{
    ASSERT_NO_FATAL_FAILURE(render([](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.draw_texture({.texture = image, .origin = {1, 1}, .rotation = std::numbers::pi_v<float> / 2});
        commands.draw_texture({.texture = image, .position = {2, 0}, .flip_x = true});
        commands.draw_texture({.texture = image, .position = {4, 0}, .flip_y = true});
    }));
    expect_pixel(0, 0, blue);
    expect_pixel(1, 0, red);
    expect_pixel(0, 1, white);
    expect_pixel(1, 1, green);
    expect_pixel(2, 0, green);
    expect_pixel(3, 0, red);
    expect_pixel(4, 0, blue);
    expect_pixel(4, 1, red);
}

TEST_F(texture_draw_test, distinguishes_point_sampling_from_default_linear_filtering)
{
    const nori::graphics::unique_sampler_handle point{nori::graphics::create_sampler({nori::graphics::sampler_filter::point, nori::graphics::sampler_filter::point, nori::graphics::sampler_filter::point, nori::graphics::sampler_address_mode::clamp, nori::graphics::sampler_address_mode::clamp, nori::graphics::sampler_address_mode::clamp})};
    ASSERT_TRUE(point);
    ASSERT_NO_FATAL_FAILURE(render([&](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.draw_texture({.texture = image, .size = {4, 4}, .sampler = point.get()});
        commands.draw_texture({.texture = image, .position = {4, 0}, .size = {4, 4}});
    }));
    expect_pixel(1, 0, red);
    expect_pixel(5, 0, {191, 64, 0, 255});
}

TEST_F(texture_draw_test, blends_tinted_texels_in_draw_order_and_respects_scissor)
{
    ASSERT_NO_FATAL_FAILURE(render([](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.draw_rect({.size = {3, 2}, .color = {0, 0, 1, 1}});
        commands.set_scissor_rect({0, 0, 2, 2});
        commands.draw_texture({.texture = image, .size = {3, 2}, .source = nori::graphics::texture_region{1, 1, 1, 1}, .color = nori::math::vec4{1, 0, 0, 0.5f}});
        commands.draw_rect({.size = {1, 1}, .color = {0, 1, 0, 1}});
    }));
    expect_pixel(0, 0, green);
    expect_pixel(1, 0, {128, 0, 128, 255});
    expect_pixel(2, 0, blue);
}

TEST_F(texture_draw_test, combines_target_space_clips_with_the_current_scissor)
{
    ASSERT_NO_FATAL_FAILURE(render([](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.set_scissor_rect({1, 0, 4, 4});
        commands.push_transform(nori::math::translation_matrix_2d({2, 0}));
        commands.push_clip_rect({3, 0, 3, 4});
        commands.draw_texture({.texture = image, .size = {6, 2}, .source = nori::graphics::texture_region{0, 0, 1, 1}});
        commands.set_scissor_rect({4, 0, 4, 4});
        commands.draw_texture({.texture = image, .position = {0, 2}, .size = {6, 2}, .source = nori::graphics::texture_region{1, 0, 1, 1}});
        commands.pop_clip_rect();
        commands.draw_rect({{0, 3}, {6, 1}, {0, 0, 1, 1}});
        commands.pop_transform();
    }));
    expect_pixel(2, 0, {});
    expect_pixel(3, 0, red);
    expect_pixel(4, 0, red);
    expect_pixel(5, 0, {});
    expect_pixel(3, 2, {});
    expect_pixel(4, 2, green);
    expect_pixel(5, 2, green);
    expect_pixel(6, 2, {});
    expect_pixel(3, 3, {});
    expect_pixel(7, 3, blue);
}

TEST_F(texture_draw_test, rejects_invalid_regions_unsampleable_images_and_feedback)
{
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 2, 2, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle image{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 2, 2, 1, 1, nori::graphics::texture_usage::shader_resource})};
    const nori::graphics::unique_texture_handle output{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 2, 2, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(target);
    ASSERT_TRUE(image);
    ASSERT_TRUE(output);
    ASSERT_TRUE(nori::graphics::begin_frame());
    const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const auto draw = [&](nori::graphics::texture_draw_desc desc)
    {
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
        commands->draw_texture(desc);
        nori::graphics::end_encode(commands);
        return nori::graphics::end_render_pass(pass);
    };
    EXPECT_FALSE(draw({.texture = image.get(), .source = nori::graphics::texture_region{1, 0, 2, 2}}));
    EXPECT_FALSE(draw({.texture = image.get(), .source = nori::graphics::texture_region{0, 0, 1, 1, 1}}));
    EXPECT_FALSE(draw({.texture = output.get()}));
    EXPECT_FALSE(draw({.texture = target.get()}));
    ASSERT_TRUE(nori::graphics::end_frame());
}

TEST_F(texture_draw_test, applies_local_rotation_before_nested_reflection_and_translation)
{
    ASSERT_NO_FATAL_FAILURE(render([](nori::graphics::render_encoder& commands, nori::graphics::texture_handle image)
    {
        commands.push_transform(nori::math::translation_matrix_2d({6, 1}));
        commands.push_transform(nori::math::scale_matrix_2d({-1, 1}));
        commands.draw_texture({.texture = image, .origin = {1, 1}, .rotation = std::numbers::pi_v<float> / 2});
        commands.pop_transform();
        commands.draw_texture({.texture = image});
        commands.pop_transform();
        commands.draw_texture({.texture = image});
    }));
    expect_pixel(4, 1, red);
    expect_pixel(5, 1, blue);
    expect_pixel(4, 2, green);
    expect_pixel(5, 2, white);
    expect_pixel(6, 1, red);
    expect_pixel(7, 2, white);
    expect_pixel(0, 0, red);
    expect_pixel(1, 1, white);
}
} // namespace
