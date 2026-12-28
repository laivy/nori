#include "command_queue.hpp"
#include "resource/swap_chain.hpp"
#include "resource/swap_chain_manager.hpp"

namespace nori::graphics::resource
{
swap_chain_manager::swap_chain_manager(params args) :
    dxgi_factory_{args.dxgi_factory},
    queue_{args.queue},
    textures_{args.textures}
{
}

swap_chain_manager::~swap_chain_manager() = default;

unique_swap_chain_handle swap_chain_manager::create(swap_chain_desc desc)
{
    std::unique_ptr<swap_chain> chain{swap_chain::create({
        .desc = desc,
        .dxgi_factory = dxgi_factory_,
        .command_queue = queue_->d3d12_queue(),
        .textures = textures_,
    })};
    if (!chain)
    {
        return {};
    }
    return unique_swap_chain_handle{swap_chains_.emplace(std::move(chain)), {this}};
}

void swap_chain_manager::destroy(swap_chain_handle handle)
{
    std::unique_ptr<swap_chain>& chain{swap_chains_.at(handle)};
    if (chain->is_usable())
    {
        chain->destroy_back_buffers();
        queue_->release(std::move(chain));
    }
    swap_chains_.erase(handle);
}

texture_handle swap_chain_manager::back_buffer(swap_chain_handle handle) const
{
    return swap_chains_.at(handle)->back_buffer();
}

result<void> swap_chain_manager::resize(swap_chain_handle handle, std::uint32_t width, std::uint32_t height)
{
    if (queue_->is_frame_active())
    {
        return std::unexpected{error_code::frame_active};
    }

    const std::unique_ptr<swap_chain>& chain{swap_chains_.at(handle)};
    if (!chain->is_usable())
    {
        return std::unexpected{error_code::swap_chain_invalidated};
    }
    if (width == chain->width() && height == chain->height())
    {
        return {};
    }

    const result<std::uint64_t> res{queue_->submit()};
    if (!res)
    {
        return std::unexpected{res.error()};
    }
    if (!queue_->wait(*res))
    {
        return std::unexpected{error_code::synchronization_failed};
    }
    return chain->resize(width, height);
}

bool swap_chain_manager::wait_for_present_slots()
{
    for (auto& [_, chain] : swap_chains_)
    {
        if (!chain->is_usable())
        {
            continue;
        }
        if (!chain->wait_for_present_slot())
        {
            return false;
        }
    }
    return true;
}

bool swap_chain_manager::present(swap_chain_handle handle)
{
    return swap_chains_.at(handle)->present();
}
} // namespace nori::graphics::resource
