#include "imgui_test_helpers.hpp"

namespace
{
class lifetime_test : public imgui_test_base
{
protected:
    static void SetUpTestSuite()
    {
    }

    static void TearDownTestSuite()
    {
    }
};

TEST_F(lifetime_test, shutdown_with_recorded_ui)
{
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddText({8, 8}, IM_COL32_WHITE, "Recorded UI");
    finish_ui();
    nori::graphics::imgui::shutdown();
    EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);
    nori::graphics::shutdown();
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
        auto request_res{nori::graphics::readback(color_, {16, 16, 1, 1, 0})};
        ASSERT_TRUE(request_res);
        const nori::graphics::readback_handle request{request_res->release()};
        const std::optional<nori::graphics::texture_readback> pixels{await_readback(request)};
        ASSERT_TRUE(pixels);
        ASSERT_GE(pixels->data.size(), 4u);
        EXPECT_EQ(pixels->data[0], std::byte{255});
        EXPECT_EQ(pixels->data[1], std::byte{0});
        EXPECT_EQ(pixels->data[2], std::byte{0});
        EXPECT_EQ(pixels->data[3], std::byte{255});
        nori::graphics::destroy(request);
        nori::graphics::imgui::shutdown();
        ASSERT_TRUE(nori::graphics::imgui::initialize(window_));
        ImGui::GetIO().IniFilename = nullptr;
    }
}

TEST_F(lifetime_test, graphics_frames_continue_after_imgui_shutdown)
{
    nori::graphics::imgui::shutdown();
    EXPECT_FALSE(nori::graphics::imgui::process_window_message(window_, WM_NULL, 0, 0));
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(finish_frame());
    ASSERT_TRUE(nori::graphics::imgui::initialize(window_));
    ImGui::GetIO().IniFilename = nullptr;
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    finish_ui();
    ASSERT_TRUE(finish_frame());
}
} // namespace
