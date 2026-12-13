#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

#include <gtest/gtest.h>

#include <imgui.h>

#include <nori/graphics.hpp>
#include <nori/graphics/imgui.hpp>
#include <nori/graphics/imgui_win32.hpp>

namespace
{
class shared_graphics_device_test : public testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        if (!nori::graphics::initialize())
        {
            GTEST_SKIP() << "graphics device unavailable, skipping GPU tests";
        }
        nori::graphics::shutdown();
    }

    static void TearDownTestSuite()
    {
    }
};

nori::graphics::readback_result poll_until_complete(nori::graphics::readback_handle handle)
{
    const std::chrono::steady_clock::time_point deadline{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
    while (true)
    {
        nori::graphics::readback_result result{nori::graphics::poll(handle)};
        if (result.status != nori::graphics::readback_status::pending || std::chrono::steady_clock::now() >= deadline)
        {
            return result;
        }
        std::this_thread::yield();
    }
}

class imgui_test_base : public shared_graphics_device_test
{
protected:
    imgui_test_base() :
        window_{nullptr},
        color_{},
        depth_{},
        color_targets_{},
        target_{}
    {
    }

    void SetUp() override
    {
        const WNDCLASSW window_class{.lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(nullptr), .lpszClassName = L"NoriImGuiTests"};
        ASSERT_NE(RegisterClassW(&window_class), 0);
        window_ = CreateWindowExW(0, window_class.lpszClassName, L"Nori ImGui tests", WS_POPUP, 0, 0, 256, 256, nullptr, nullptr, window_class.hInstance, nullptr);
        ASSERT_NE(window_, nullptr);
        ASSERT_TRUE(nori::graphics::initialize());
        EXPECT_FALSE(nori::graphics::imgui::process_window_message(window_, WM_NULL, 0, 0));
        ASSERT_TRUE(nori::graphics::imgui::initialize(window_));
        ImGui::GetIO().IniFilename = nullptr;
        auto color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 256, 256, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
        ASSERT_TRUE(color);
        color_ = color->release();
        auto depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 256, 256, 1, 1, nori::graphics::texture_usage::depth_stencil})};
        ASSERT_TRUE(depth);
        depth_ = depth->release();
        color_targets_ = {nori::graphics::render_target_desc{color_, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        target_ = {
            .render_targets = color_targets_,
            .depth_stencil = {{depth_, {nori::graphics::begin_op::clear, {.depth = 1.0f}}, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}, {nori::graphics::end_op::store}}}
        };
    }

    void TearDown() override
    {
        nori::graphics::imgui::shutdown();
        nori::graphics::shutdown();
        if (window_)
        {
            EXPECT_TRUE(DestroyWindow(window_));
        }
        EXPECT_TRUE(UnregisterClassW(L"NoriImGuiTests", GetModuleHandleW(nullptr)));
    }

    bool start_frame()
    {
        return nori::graphics::begin_frame();
    }

    bool begin_ui()
    {
        return nori::graphics::imgui::begin_render_pass(ui_pass());
    }

    nori::graphics::render_pass_desc ui_pass() const
    {
        return target_;
    }

    void finish_ui()
    {
        nori::graphics::imgui::end_render_pass();
    }

    nori::graphics::result<std::uint64_t> finish_frame()
    {
        return nori::graphics::end_frame();
    }

    HWND window_;
    nori::graphics::texture_handle color_;
    nori::graphics::texture_handle depth_;
    std::array<nori::graphics::render_target_desc, 1> color_targets_;
    nori::graphics::render_pass_desc target_;
};

std::optional<nori::graphics::texture_readback> await_readback(nori::graphics::readback_handle request)
{
    if (!nori::graphics::submit())
    {
        return std::nullopt;
    }
    const std::chrono::steady_clock::time_point deadline{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
    do
    {
        nori::graphics::readback_result status{nori::graphics::poll(request)};
        if (status.status == nori::graphics::readback_status::failed)
        {
            return std::nullopt;
        }
        if (status.status == nori::graphics::readback_status::ready)
        {
            return std::move(status.value);
        }
        std::this_thread::yield();
    } while (std::chrono::steady_clock::now() < deadline);
    return std::nullopt;
}
} // namespace
