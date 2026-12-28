#include <utility>

#include "command_manager.hpp"
#include "command_queue.hpp"
#include "context.hpp"
#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/swap_chain_manager.hpp"

namespace nori::graphics
{
bool context::begin_frame()
{
    if (!queue_->is_usable() || !swap_chains_->wait_for_present_slots())
    {
        return false;
    }
    if (!queue_->begin_frame())
    {
        return false;
    }
    buffers_->begin_frame();
    return true;
}

result<std::uint64_t> context::end_frame()
{
    if (!commands_->end_frame())
    {
        return std::unexpected{error_code::encoder_active};
    }
    if (const result<void> res{queue_->execute()}; !res)
    {
        return std::unexpected{res.error()};
    }
#ifdef NORI_ENABLE_IMGUI
    render_imgui_platform_windows();
#endif
    return queue_->end_frame();
}

bool context::end_render_pass(render_pass_handle handle)
{
    std::optional<command_manager::render_pass> pass{commands_->end_render_pass(handle)};
    return pass && renderer_->render(std::move(pass->targets), pass->buffers);
}

bool context::end_compute_pass(compute_pass_handle handle)
{
    const std::optional<command_manager::compute_pass> pass{commands_->end_compute_pass(handle)};
    return pass && renderer_->compute(pass->buffers);
}

bool context::present(swap_chain_handle handle)
{
    return queue_->is_usable() && !queue_->is_frame_active() && swap_chains_->present(handle);
}
} // namespace nori::graphics
