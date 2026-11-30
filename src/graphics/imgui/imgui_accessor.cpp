#include <memory>
#include <utility>

#include <nori/core/abort.hpp>
#include <nori/graphics/imgui.hpp>

#include "context.hpp"
#include "imgui_context.hpp"
#include "rendering/renderer.hpp"
#include "resource/texture_manager.hpp"

namespace
{
std::unique_ptr<nori::graphics::imgui::context> instance;
} // namespace

namespace nori::graphics
{
bool context::begin_imgui_render_pass(const render_pass_desc& desc)
{
    const resource::render_target_info info{renderer_->make_render_target_info(desc)};
    const resource::render_target_signature& signature{info.signature};
    if (signature.render_target_formats.size() != 1 || signature.render_target_formats.front() != imgui::color_format || signature.sample_count != 1)
    {
        return false;
    }
    if (desc.depth_stencil)
    {
        if (signature.depth_stencil_format != imgui::depth_format)
        {
            return false;
        }
        if (textures_->at(desc.depth_stencil->target).sample_count != signature.sample_count)
        {
            return false;
        }
    }

    renderer_->begin_render_pass(desc, info);
    instance->begin_frame(info.size);
    return true;
}

void context::end_imgui_render_pass()
{
    instance->end_frame(renderer_->command_list());
    renderer_->end_render_pass();
}

bool context::render_imgui_platform_windows()
{
    return instance && instance->render_platform_windows();
}
} // namespace nori::graphics

namespace nori::graphics::imgui
{
bool initialize(HWND hwnd)
{
    graphics::context* const ctx{graphics::ctx()};
    command_queue* const commands{ctx->queue()};
    if (!commands->wait_idle())
    {
        return false;
    }

    commands->collect();
    std::unique_ptr<context> created{context::create({hwnd, ctx->device(), commands->native(), ctx->descriptors()})};
    if (!created)
    {
        return false;
    }

    instance = std::move(created);
    return true;
}

void shutdown() noexcept
{
    if (!instance)
    {
        return;
    }

    graphics::context* const ctx{graphics::ctx()};
    command_queue* const commands{ctx->queue()};
    if (!commands->wait_idle())
    {
        core::abort("imgui shutdown gpu synchronization failed");
    }
    commands->collect();
    instance.reset();
}

bool process_window_message(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param)
{
    return instance && instance->process_window_message(hwnd, message, w_param, l_param);
}

bool begin_render_pass(const graphics::render_pass_desc& desc)
{
    return graphics::ctx()->begin_imgui_render_pass(desc);
}

void end_render_pass()
{
    graphics::ctx()->end_imgui_render_pass();
}

ImTextureID texture_id(texture_handle handle) noexcept
{
    return graphics::ctx()->textures()->srv(handle).ptr;
}
} // namespace nori::graphics::imgui
