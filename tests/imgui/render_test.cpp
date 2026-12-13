#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <thread>
#include <utility>

#include <nori/graphics/win32.hpp>

#include "imgui_test_helpers.hpp"

namespace
{
class render_test : public imgui_test_base
{
};

TEST_F(render_test, main_draw_callback)
{
    const ImGuiIO& io{ImGui::GetIO()};
    EXPECT_NE(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable, 0);
    EXPECT_NE(io.BackendFlags & ImGuiBackendFlags_RendererHasViewports, 0);
    EXPECT_NE(io.BackendFlags & ImGuiBackendFlags_RendererHasTextures, 0);

    struct frame_probe
    {
        bool called;
    };

    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    frame_probe probe{false};
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddRectFilled({8, 8}, {32, 32}, IM_COL32(255, 0, 0, 255));
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddCallback([](const ImDrawList*, const ImDrawCmd* command)
    {
        frame_probe& data{*static_cast<frame_probe*>(command->UserCallbackData)};
        data.called = true;
    }, &probe);
    EXPECT_FALSE(probe.called);
    finish_ui();
    EXPECT_TRUE(probe.called);
    ASSERT_TRUE(finish_frame());
}

TEST_F(render_test, render_settings_selected_at_pass_begin)
{
    ASSERT_TRUE(start_frame());
    auto alternate_res{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 512, 512, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(alternate_res);
    const nori::graphics::texture_handle alternate{alternate_res->release()};
    const std::array targets{nori::graphics::render_target_desc{alternate, {nori::graphics::begin_op::clear, {.color = {0, 1, 0, 1}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_desc desc{.render_targets = targets};
    ASSERT_TRUE(nori::graphics::imgui::begin_render_pass(desc));
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddRectFilled({8, 8}, {32, 32}, IM_COL32(255, 0, 0, 255));
    finish_ui();
    const std::uint32_t inside_x{static_cast<std::uint32_t>(20.0f * 512 / ImGui::GetDrawData()->DisplaySize.x)};
    const std::uint32_t inside_y{static_cast<std::uint32_t>(20.0f * 512 / ImGui::GetDrawData()->DisplaySize.y)};
    const auto ticket{nori::graphics::readback(alternate, {0, 0, 512, 512, 0})};
    ASSERT_TRUE(ticket);
    const auto frame{finish_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));
    const nori::graphics::readback_result snapshot{nori::graphics::poll(ticket->get())};
    ASSERT_EQ(snapshot.status, nori::graphics::readback_status::ready);
    const nori::graphics::texture_readback& pixels{snapshot.value};
    const auto channel = [&pixels](std::size_t x, std::size_t y, std::size_t component)
    {
        return std::to_integer<unsigned>(pixels.data[y * pixels.row_pitch + x * 4 + component]);
    };
    EXPECT_EQ(channel(inside_x, inside_y, 0), 255u);
    EXPECT_EQ(channel(inside_x, inside_y, 1), 0u);
    EXPECT_EQ(channel(500, 500, 0), 0u);
    EXPECT_EQ(channel(500, 500, 1), 255u);
    nori::graphics::destroy(alternate);
}

TEST_F(render_test, back_buffer_uses_resized_texture_dimensions)
{
    auto chain_res{nori::graphics::create_swap_chain(nori::graphics::swap_chain_desc{window_, false})};
    ASSERT_TRUE(chain_res);
    const nori::graphics::swap_chain_handle chain{chain_res->release()};
    const std::array<std::array<std::uint32_t, 2>, 3> sizes{{{256, 256}, {128, 96}, {0, 0}}};
    for (const auto& size : sizes)
    {
        ASSERT_TRUE(nori::graphics::resize(chain, size[0], size[1]));
        ASSERT_TRUE(start_frame());
        const nori::graphics::texture_handle screen{nori::graphics::back_buffer(chain)};
        const std::array targets{nori::graphics::render_target_desc{screen, {nori::graphics::begin_op::clear, {.color = {0, 1, 0, 1}}}, {nori::graphics::end_op::store}}};
        ASSERT_TRUE(nori::graphics::imgui::begin_render_pass({.render_targets = targets}));
        const std::uint32_t width{size[0] == 0 ? 256u : size[0]};
        const std::uint32_t height{size[1] == 0 ? 256u : size[1]};
        ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddRectFilled({8, 8}, {32, 32}, IM_COL32(255, 0, 0, 255));
        finish_ui();
        auto ticket_res{nori::graphics::readback(screen, {0, 0, width, height})};
        ASSERT_TRUE(ticket_res);
        const nori::graphics::readback_handle ticket{ticket_res->release()};
        ASSERT_TRUE(finish_frame());
        ASSERT_TRUE(nori::graphics::present(chain));
        const std::optional<nori::graphics::texture_readback> pixels{await_readback(ticket)};
        ASSERT_TRUE(pixels);
        EXPECT_EQ(pixels->width, width);
        EXPECT_EQ(pixels->height, height);
        const auto channel = [&pixels](std::size_t x, std::size_t y, std::size_t component)
        {
            return std::to_integer<unsigned>(pixels->data[y * pixels->row_pitch + x * 4 + component]);
        };
        EXPECT_EQ(channel(20u * width / 256u, 20u * height / 256u, 0), 255u);
        EXPECT_EQ(channel(20u * width / 256u, 20u * height / 256u, 1), 0u);
        EXPECT_EQ(channel(width - 1, height - 1, 0), 0u);
        EXPECT_EQ(channel(width - 1, height - 1, 1), 255u);
        nori::graphics::destroy(ticket);
    }
    nori::graphics::destroy(chain);
}

TEST_F(render_test, scene_pass_before_ui)
{
    ASSERT_TRUE(start_frame());
    const nori::graphics::render_pass_handle first_scene_pass{nori::graphics::begin_render_pass(ui_pass())};
    ASSERT_TRUE(first_scene_pass);
    ASSERT_TRUE(nori::graphics::end_render_pass(first_scene_pass));
    const nori::graphics::render_pass_handle second_scene_pass{nori::graphics::begin_render_pass(ui_pass())};
    ASSERT_TRUE(second_scene_pass);
    nori::graphics::command_encoder* const commands{nori::graphics::begin_encode(second_scene_pass)};
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(second_scene_pass));
    ASSERT_TRUE(begin_ui());
    finish_ui();
    ASSERT_TRUE(finish_frame());
}

TEST_F(render_test, resize_is_rejected_during_frame)
{
    const auto chain{nori::graphics::create_swap_chain(nori::graphics::swap_chain_desc{window_, false})};
    ASSERT_TRUE(chain);
    ASSERT_TRUE(start_frame());
    const nori::graphics::render_pass_handle first_pass{nori::graphics::begin_render_pass(ui_pass())};
    ASSERT_TRUE(nori::graphics::end_render_pass(first_pass));

    const auto resized{nori::graphics::resize(chain->get(), 128, 96)};
    ASSERT_FALSE(resized);
    EXPECT_EQ(resized.error(), nori::graphics::error_code::frame_active);

    const nori::graphics::render_pass_handle second_pass{nori::graphics::begin_render_pass(ui_pass())};
    ASSERT_TRUE(nori::graphics::end_render_pass(second_pass));
    ASSERT_TRUE(finish_frame());
    ASSERT_TRUE(nori::graphics::resize(chain->get(), 128, 96));
}

TEST_F(render_test, incompatible_targets_leave_frame_ready_for_ui)
{
    const auto hdr{nori::graphics::create_texture({nori::graphics::texture_format::rgba16_float, 256, 256, 1, 1, nori::graphics::texture_usage::render_target})};
    const auto multisampled{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 256, 256, 1, 4, nori::graphics::texture_usage::render_target})};
    const auto multisampled_depth{nori::graphics::create_texture({nori::graphics::texture_format::d32_float, 256, 256, 1, 4, nori::graphics::texture_usage::depth_stencil})};
    const auto second_color{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 256, 256, 1, 1, nori::graphics::texture_usage::render_target})};
    ASSERT_TRUE(hdr);
    ASSERT_TRUE(multisampled);
    ASSERT_TRUE(multisampled_depth);
    ASSERT_TRUE(second_color);

    ASSERT_TRUE(start_frame());
    std::array targets{
        nori::graphics::render_target_desc{hdr->get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}},
        nori::graphics::render_target_desc{second_color->get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}
    };
    const nori::graphics::render_pass_desc single_target_pass{.render_targets = std::span{targets}.first<1>()};
    ASSERT_FALSE(nori::graphics::imgui::begin_render_pass(single_target_pass));
    targets.front().target = multisampled->get();
    ASSERT_FALSE(nori::graphics::imgui::begin_render_pass(single_target_pass));
    targets.front().target = color_;
    ASSERT_FALSE(nori::graphics::imgui::begin_render_pass({.render_targets = targets}));

    nori::graphics::render_pass_desc mixed_samples{ui_pass()};
    mixed_samples.depth_stencil->target = multisampled_depth->get();
    ASSERT_FALSE(nori::graphics::imgui::begin_render_pass(mixed_samples));

    ASSERT_TRUE(begin_ui());
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddRectFilled({8, 8}, {32, 32}, IM_COL32(255, 0, 0, 255));
    finish_ui();
    ASSERT_TRUE(finish_frame());

    const auto request{nori::graphics::readback(color_, {16, 16, 1, 1, 0})};
    ASSERT_TRUE(request);
    const std::optional<nori::graphics::texture_readback> pixels{await_readback(request->get())};
    ASSERT_TRUE(pixels);
    ASSERT_GE(pixels->data.size(), 4u);
    EXPECT_EQ(pixels->data[0], std::byte{255});
    EXPECT_EQ(pixels->data[1], std::byte{0});
    EXPECT_EQ(pixels->data[2], std::byte{0});
}

TEST_F(render_test, ui_copy_then_scene_preserves_order_until_frame_submission)
{
    auto copied_res{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::copy_source | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(copied_res);
    const nori::graphics::texture_handle copied{copied_res->release()};
    ASSERT_TRUE(start_frame());
    const std::array ui_targets{nori::graphics::render_target_desc{color_, {nori::graphics::begin_op::clear, {.color = {1, 0, 0, 1}}}, {nori::graphics::end_op::store}}};
    ASSERT_TRUE(nori::graphics::imgui::begin_render_pass({.render_targets = ui_targets, .depth_stencil = {{depth_, {nori::graphics::begin_op::clear, {.depth = 1.0f}}, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}, {nori::graphics::end_op::store}}}}));
    finish_ui();
    ASSERT_TRUE(nori::graphics::copy(color_, {0, 0, 1, 1}, copied, {0, 0, 1, 1}));
    auto snapshot_res{nori::graphics::readback(copied, {0, 0, 1, 1})};
    ASSERT_TRUE(snapshot_res);
    const nori::graphics::readback_handle snapshot{snapshot_res->release()};
    EXPECT_EQ(nori::graphics::poll(snapshot).status, nori::graphics::readback_status::pending);
    const std::array scene_targets{nori::graphics::render_target_desc{color_, {nori::graphics::begin_op::clear, {.color = {0, 1, 0, 1}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle scene{nori::graphics::begin_render_pass({.render_targets = scene_targets, .depth_stencil = {{depth_, {nori::graphics::begin_op::clear, {.depth = 1.0f}}, {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}, {nori::graphics::end_op::store}}}})};
    ASSERT_TRUE(nori::graphics::end_render_pass(scene));
    EXPECT_EQ(nori::graphics::poll(snapshot).status, nori::graphics::readback_status::pending);
    ASSERT_TRUE(finish_frame());
    const nori::graphics::readback_result red{poll_until_complete(snapshot)};
    ASSERT_EQ(red.status, nori::graphics::readback_status::ready);
    EXPECT_EQ(std::to_integer<unsigned>(red.value.data[0]), 255u);
    EXPECT_EQ(std::to_integer<unsigned>(red.value.data[1]), 0u);
    auto current_res{nori::graphics::readback(color_, {0, 0, 1, 1})};
    ASSERT_TRUE(current_res);
    const nori::graphics::readback_handle current{current_res->release()};
    const std::optional<nori::graphics::texture_readback> green{await_readback(current)};
    ASSERT_TRUE(green);
    EXPECT_EQ(std::to_integer<unsigned>(green->data[0]), 0u);
    EXPECT_EQ(std::to_integer<unsigned>(green->data[1]), 255u);
    nori::graphics::destroy(current);
    nori::graphics::destroy(snapshot);
    nori::graphics::destroy(copied);
}

TEST_F(render_test, font_growth_with_minimized_main_viewport)
{
    ImGui::GetPlatformIO().Platform_ShowWindow = [](ImGuiViewport*)
    {
    };
    for (int index{0}; index < 6; ++index)
    {
        SCOPED_TRACE(index);
        ASSERT_TRUE(start_frame());
        ASSERT_TRUE(begin_ui());
        if (index == 1)
        {
            ImTextureData* const atlas{ImGui::GetIO().Fonts->TexData};
            ASSERT_NE(ImGui::GetIO().Fonts->AddCustomRect(atlas->Width, atlas->Height), ImFontAtlasRectId_Invalid);
        }
        ImGuiViewport* const main_viewport{ImGui::GetMainViewport()};
        ImGui::SetNextWindowPos(main_viewport->Pos + ImVec2{main_viewport->Size.x + 100.0f, 0});
        ImGui::SetNextWindowSize({128, 128});
        ImGui::Begin("Font growth viewport", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::TextUnformatted("Font growth");
        ImGui::End();
        main_viewport->Flags |= ImGuiViewportFlags_IsMinimized;
        finish_ui();
        EXPECT_EQ(ImGui::GetDrawData()->DisplaySize.x, 0.0f);
        ASSERT_TRUE(finish_frame());
        EXPECT_GT(ImGui::GetPlatformIO().Viewports.Size, 1);
        EXPECT_EQ(ImGui::GetIO().Fonts->TexData->Status, ImTextureStatus_OK);
    }
}

TEST_F(render_test, graphics_only_frames_skip_viewports)
{
    ImGui::GetPlatformIO().Platform_ShowWindow = [](ImGuiViewport*)
    {
    };
    int platform_draws{0};
    for (int index{0}; index < 8; ++index)
    {
        SCOPED_TRACE(index);
        ASSERT_TRUE(start_frame());
        const int previous_draws{platform_draws};
        if (index % 4 == 3)
        {
            // graphics만 사용하는 frame에서 이전 viewport draw data 재생 방지 검증
            ASSERT_TRUE(finish_frame());
            EXPECT_EQ(platform_draws, previous_draws);
            continue;
        }
        ASSERT_TRUE(begin_ui());
        ImGuiViewport* const main_viewport{ImGui::GetMainViewport()};
        ImGui::SetNextWindowPos(main_viewport->Pos + ImVec2{main_viewport->Size.x + 100.0f, 0});
        ImGui::SetNextWindowSize({128, 128});
        ImGui::Begin("Skipped viewport", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::TextUnformatted("Frame lifecycle");
        ImGui::GetWindowDrawList()->AddCallback([](const ImDrawList*, const ImDrawCmd* command)
        {
            ++*static_cast<int*>(command->UserCallbackData);
        }, &platform_draws);
        ImGui::End();
        finish_ui();
        ASSERT_TRUE(finish_frame());
        if (index > 0)
        {
            EXPECT_GT(platform_draws, previous_draws);
        }
    }
}

TEST_F(render_test, offscreen_preview_pixels)
{
    auto preview_texture_res{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 32, 32, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::shader_resource})};
    ASSERT_TRUE(preview_texture_res);
    const nori::graphics::texture_handle preview_texture{preview_texture_res->release()};
    ASSERT_TRUE(start_frame());
    const std::array targets{nori::graphics::render_target_desc{preview_texture, {nori::graphics::begin_op::clear, {.color = {1, 0, 0, 1}}}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle preview_pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    ASSERT_TRUE(preview_pass);
    ASSERT_TRUE(nori::graphics::end_render_pass(preview_pass));
    ASSERT_TRUE(begin_ui());
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({128, 128});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
    ImGui::Begin("Preview", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
    const ImVec2 preview_size{ImGui::GetContentRegionAvail()};
    EXPECT_GT(preview_size.x, 0);
    EXPECT_GT(preview_size.y, 0);
    ImGui::Image(nori::graphics::imgui::texture_id(preview_texture), {96, 96});
    ImGui::End();
    ImGui::PopStyleVar();
    finish_ui();
    ASSERT_TRUE(finish_frame());
    auto request_res{nori::graphics::readback(color_, {32, 32, 1, 1, 0})};
    ASSERT_TRUE(request_res);
    const nori::graphics::readback_handle request{request_res->release()};
    const std::optional<nori::graphics::texture_readback> pixels{await_readback(request)};
    ASSERT_TRUE(pixels);
    ASSERT_GE(pixels->data.size(), 4u);
    EXPECT_EQ(std::to_integer<unsigned>(pixels->data[0]), 255u);
    EXPECT_EQ(std::to_integer<unsigned>(pixels->data[1]), 0u);
    EXPECT_EQ(std::to_integer<unsigned>(pixels->data[2]), 0u);
    nori::graphics::destroy(request);
    nori::graphics::destroy(preview_texture);
}

TEST_F(render_test, depthless_target_pixels_and_clipping)
{
    target_.depth_stencil.reset();
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    ImDrawList* const list{ImGui::GetForegroundDrawList(ImGui::GetMainViewport())};
    list->PushClipRect({8, 8}, {24, 24});
    list->AddRectFilled({0, 0}, {64, 64}, IM_COL32(255, 0, 0, 128));
    list->PopClipRect();
    finish_ui();
    ASSERT_TRUE(finish_frame());
    auto ticket_res{nori::graphics::readback(color_, {0, 0, 64, 64, 0})};
    ASSERT_TRUE(ticket_res);
    const nori::graphics::readback_handle ticket{ticket_res->release()};
    const std::optional<nori::graphics::texture_readback> pixels{await_readback(ticket)};
    ASSERT_TRUE(pixels);
    const auto channel = [&pixels](std::size_t x, std::size_t y, std::size_t component)
    {
        return std::to_integer<unsigned>(pixels->data[y * pixels->row_pitch + x * 4 + component]);
    };
    EXPECT_NEAR(channel(16, 16, 0), 128u, 1);
    EXPECT_NEAR(channel(16, 16, 3), 128u, 1);
    EXPECT_EQ(channel(0, 0, 0), 0u);
    EXPECT_EQ(channel(40, 40, 0), 0u);
    nori::graphics::destroy(ticket);
}

TEST_F(render_test, graphics_only_frame_does_not_replay_main_ui)
{
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    int calls{0};
    ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->AddCallback([](const ImDrawList*, const ImDrawCmd* cmd)
    {
        ++*static_cast<int*>(cmd->UserCallbackData);
    }, &calls);
    finish_ui();
    ASSERT_TRUE(finish_frame());
    EXPECT_EQ(calls, 1);
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(finish_frame());
    EXPECT_EQ(calls, 1);
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    finish_ui();
    ASSERT_TRUE(finish_frame());
    EXPECT_EQ(calls, 1);
}

TEST_F(render_test, large_geometry_and_vertex_offsets)
{
    ASSERT_TRUE(start_frame());
    ASSERT_TRUE(begin_ui());
    ImDrawList* const list{ImGui::GetForegroundDrawList(ImGui::GetMainViewport())};
    for (int index{0}; index < 70000; ++index)
    {
        list->AddRectFilled({8, 8}, {16, 16}, IM_COL32(0, 255, 0, 255));
    }
    list->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState, nullptr);
    list->AddRectFilled({32, 32}, {48, 48}, IM_COL32(255, 0, 0, 255));
    finish_ui();
    ASSERT_TRUE(finish_frame());
    auto ticket_res{nori::graphics::readback(color_, {40, 40, 1, 1, 0})};
    ASSERT_TRUE(ticket_res);
    const nori::graphics::readback_handle ticket{ticket_res->release()};
    const std::optional<nori::graphics::texture_readback> pixels{await_readback(ticket)};
    ASSERT_TRUE(pixels);
    EXPECT_EQ(std::to_integer<unsigned>(pixels->data[0]), 255u);
    EXPECT_EQ(std::to_integer<unsigned>(pixels->data[1]), 0u);
    nori::graphics::destroy(ticket);
}

TEST_F(render_test, detached_preview_submission_and_resize)
{
    ImGui::GetPlatformIO().Platform_ShowWindow = [](ImGuiViewport*)
    {
    };
    auto preview_res{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 32, 32, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_source})};
    ASSERT_TRUE(preview_res);
    const nori::graphics::texture_handle preview{preview_res->release()};
    for (int index{0}; index < 4; ++index)
    {
        SCOPED_TRACE(index);
        ASSERT_TRUE(start_frame());
        const std::array targets{nori::graphics::render_target_desc{preview, {nori::graphics::begin_op::clear, {.color = {1, 0, 0, 1}}}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle preview_pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        ASSERT_TRUE(preview_pass);
        ASSERT_TRUE(nori::graphics::end_render_pass(preview_pass));
        ASSERT_TRUE(begin_ui());
        bool called{false};
        ImGuiViewport* const main{ImGui::GetMainViewport()};
        ImGui::SetNextWindowPos(main->Pos + ImVec2{main->Size.x + 100, 0});
        ImGui::SetNextWindowSize({128.0f + 16.0f * index, 128.0f + 16.0f * index});
        ImGui::Begin("Detached preview", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::Image(nori::graphics::imgui::texture_id(preview), {64, 64});
        ImGui::GetWindowDrawList()->AddCallback([](const ImDrawList*, const ImDrawCmd* cmd)
        {
            *static_cast<bool*>(cmd->UserCallbackData) = true;
        }, &called);
        ImGui::End();
        finish_ui();
        EXPECT_FALSE(called);
        ASSERT_TRUE(finish_frame());
        if (index > 0)
        {
            EXPECT_TRUE(called);
        }
        EXPECT_GT(ImGui::GetPlatformIO().Viewports.Size, 1);
        auto ticket_res{nori::graphics::readback(preview, {0, 0, 1, 1, 0})};
        ASSERT_TRUE(ticket_res);
        const nori::graphics::readback_handle ticket{ticket_res->release()};
        const std::optional<nori::graphics::texture_readback> pixels{await_readback(ticket)};
        ASSERT_TRUE(pixels);
        EXPECT_EQ(std::to_integer<unsigned>(pixels->data[0]), 255u);
        EXPECT_EQ(std::to_integer<unsigned>(pixels->data[1]), 0u);
        nori::graphics::destroy(ticket);
    }
    nori::graphics::destroy(preview);
}
} // namespace
