#include <array>
#include <cstddef>
#include <cstdint>

#include "graphics_test_helpers.hpp"

namespace
{
class submission_test : public graphics_test_base
{
};

TEST_F(submission_test, readback_after_render_pass)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(nori::graphics::begin_frame());

    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear, {.color = {1.0f, 0.0f, 0.0f, 1.0f}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    ASSERT_TRUE(pass);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));

    const nori::graphics::unique_readback_handle request{nori::graphics::readback(color.get(), {0, 0, 1, 1, 0})};
    ASSERT_TRUE(request);
    EXPECT_EQ(nori::graphics::poll(request.get()).status, nori::graphics::readback_status::pending);

    const nori::graphics::result<std::uint64_t> frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.data.size(), 4u);
    EXPECT_EQ(pixels.value.data[0], std::byte{255});
    EXPECT_EQ(pixels.value.data[1], std::byte{0});
    EXPECT_EQ(pixels.value.data[2], std::byte{0});
    EXPECT_EQ(pixels.value.data[3], std::byte{255});
}

TEST_F(submission_test, completed_fence_can_be_polled_and_waited_again)
{
    const auto submission{nori::graphics::submit()};
    ASSERT_TRUE(submission);
    ASSERT_TRUE(nori::graphics::wait(*submission));
    EXPECT_TRUE(nori::graphics::poll(*submission));
    EXPECT_TRUE(nori::graphics::wait(*submission));
}

TEST_F(submission_test, standalone_submit_during_frame_preserves_recording)
{
    const nori::graphics::unique_texture_handle color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 4, 4, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(color);
    ASSERT_TRUE(nori::graphics::begin_frame());

    const std::array targets{nori::graphics::render_target_desc{color.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_desc desc{.render_targets = targets};
    const nori::graphics::render_pass_handle first_pass{nori::graphics::begin_render_pass(desc)};
    ASSERT_TRUE(nori::graphics::end_render_pass(first_pass));

    const nori::graphics::result<std::uint64_t> submission{nori::graphics::submit()};
    ASSERT_FALSE(submission);
    EXPECT_EQ(submission.error(), nori::graphics::error_code::frame_active);

    const nori::graphics::render_pass_handle second_pass{nori::graphics::begin_render_pass(desc)};
    ASSERT_TRUE(nori::graphics::end_render_pass(second_pass));
    ASSERT_TRUE(nori::graphics::end_frame());
}
} // namespace
