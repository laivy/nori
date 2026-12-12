#include <cstddef>
#include <cstdint>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>

namespace nori::graphics
{
class submission_test : public testing::Test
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

TEST_F(submission_test, readback_after_render_pass)
{
    const result<unique_texture_handle> color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target | texture_usage::copy_source})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(begin_frame());

    const render_pass_handle pass{begin_render_pass({
        .render_targets = {{color->get(), {begin_op::clear, {.color = {1.0f, 0.0f, 0.0f, 1.0f}}}, {end_op::store}}}
    })};
    ASSERT_TRUE(pass);
    ASSERT_TRUE(end_render_pass(pass));

    const result<unique_readback_handle> request{readback(color->get(), {0, 0, 1, 1, 0})};
    ASSERT_TRUE(request);
    EXPECT_EQ(poll(request->get()).status, readback_status::pending);

    const result<std::uint64_t> frame{end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(wait(*frame));

    const readback_result pixels{poll(request->get())};
    ASSERT_EQ(pixels.status, readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 4u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
    EXPECT_EQ(pixels.value.data[2], std::byte{0});
    EXPECT_EQ(pixels.value.data[3], std::byte{255});
}

TEST_F(submission_test, standalone_submit_during_frame_preserves_recording)
{
    const result<unique_texture_handle> color{create_texture({texture_format::rgba8_unorm, 4, 4, 1, 1, texture_usage::render_target})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(begin_frame());

    const render_pass_desc desc{.render_targets = {{color->get(), {begin_op::clear}, {end_op::store}}}};
    const render_pass_handle first_pass{begin_render_pass(desc)};
    ASSERT_TRUE(end_render_pass(first_pass));

    const result<std::uint64_t> submission{submit()};
    ASSERT_FALSE(submission);
    EXPECT_EQ(submission.error(), error_code::frame_active);

    const render_pass_handle second_pass{begin_render_pass(desc)};
    ASSERT_TRUE(end_render_pass(second_pass));
    ASSERT_TRUE(end_frame());
}
}
