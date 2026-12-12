#include "imgui_test_helpers.hpp"

namespace nori::graphics::imgui
{
TEST_F(lifetime_test, shutdown_with_recorded_ui)
{
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddText({8, 8}, IM_COL32_WHITE, "Recorded UI");
    finish_ui();
    shutdown();
    EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);
    graphics::shutdown();
}

TEST_F(lifetime_test, repeated_initialization_preserves_rendering)
{
    for (int index{0}; index < 2; ++index)
    {
        SCOPED_TRACE(index);
        ASSERT_TRUE(start_frame());
        ASSERT_TRUE(begin_ui());
        ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddRectFilled({8, 8}, {32, 32}, IM_COL32(255, 0, 0, 255));
        finish_ui();
        ASSERT_TRUE(finish_frame());
        auto request_res{graphics::readback(color_, {16, 16, 1, 1, 0})};
        ASSERT_TRUE(request_res);
        const auto request{request_res->release()};
        const auto pixels{await_readback(request)};
        ASSERT_TRUE(pixels);
        ASSERT_GE(pixels->data.size(), 4u);
        EXPECT_EQ(pixels->data[0], std::byte{255});
        EXPECT_EQ(pixels->data[1], std::byte{0});
        EXPECT_EQ(pixels->data[2], std::byte{0});
        EXPECT_EQ(pixels->data[3], std::byte{255});
        graphics::destroy(request);
        shutdown();
        ASSERT_TRUE(initialize(window_));
        ImGui::GetIO().IniFilename = nullptr;
    }
}

TEST_F(lifetime_test, graphics_frames_continue_after_imgui_shutdown)
{
    shutdown();
    EXPECT_FALSE(process_window_message(window_, WM_NULL, 0, 0));
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(finish_frame());
    ASSERT_TRUE(initialize(window_));
    ImGui::GetIO().IniFilename = nullptr;
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    finish_ui();
    ASSERT_TRUE(finish_frame());
}
} // namespace nori::graphics::imgui
