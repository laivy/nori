#include <cstddef>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

namespace nori::graphics
{
class resolve_test : public testing::Test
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

TEST_F(resolve_test, preserves_partial_sample_coverage)
{
    const auto msaa_color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 4, texture_usage::render_target})};
    ASSERT_TRUE(msaa_color);
    const auto resolved_color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::copy_source})};
    ASSERT_TRUE(resolved_color);

    ASSERT_TRUE(begin_frame());
    const render_pass_handle pass{begin_render_pass({
        .render_targets = {{msaa_color->get(), {begin_op::clear, {.color = {0.0f, 0.0f, 0.0f, 1.0f}}}, {end_op::store}}}
    })};
    command_encoder* const commands{begin_encode(pass)};
    commands->draw_rect({.position = {2.0f, 1.0f}, .size = {6.5f, 6.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}});
    end_encode(commands);
    ASSERT_TRUE(end_render_pass(pass));

    ASSERT_TRUE(resolve(msaa_color->get(), resolved_color->get()));
    const auto request{readback(resolved_color->get(), {7, 4, 3, 1})};
    ASSERT_TRUE(request);
    const auto frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));

    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 12u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    const unsigned edge_red{std::to_integer<unsigned>(pixels.value.data[4])};
    EXPECT_GT(edge_red, 0u);
    EXPECT_LT(edge_red, 255u);
    EXPECT_EQ(pixels.value.data[8], std::byte{0});
}

TEST_F(resolve_test, rejects_incompatible_textures)
{
    const auto msaa_color{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 4, texture_usage::render_target})};
    ASSERT_TRUE(msaa_color);
    const auto single_sample{create_texture({texture_format::rgba8_unorm, 16, 8, 1, 1, texture_usage::render_target})};
    ASSERT_TRUE(single_sample);
    const auto different_size{create_texture({texture_format::rgba8_unorm, 8, 8, 1, 1, texture_usage::render_target})};
    ASSERT_TRUE(different_size);
    const auto different_format{create_texture({texture_format::rgba16_float, 16, 8, 1, 1, texture_usage::render_target})};
    ASSERT_TRUE(different_format);

    EXPECT_EQ(resolve(single_sample->get(), single_sample->get()), std::unexpected{error_code::invalid_argument});
    EXPECT_EQ(resolve(msaa_color->get(), msaa_color->get()), std::unexpected{error_code::invalid_argument});
    EXPECT_EQ(resolve(msaa_color->get(), different_size->get()), std::unexpected{error_code::invalid_argument});
    EXPECT_EQ(resolve(msaa_color->get(), different_format->get()), std::unexpected{error_code::invalid_argument});
}
}
