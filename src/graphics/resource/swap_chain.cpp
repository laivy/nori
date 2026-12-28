#include <cstddef>
#include <utility>

#include "resource/swap_chain.hpp"
#include "resource/texture_manager.hpp"

namespace
{
constexpr std::uint32_t maximum_frame_latency{1};

bool supports_tearing(IDXGIFactory4* dxgi_factory)
{
    Microsoft::WRL::ComPtr<IDXGIFactory5> factory;
    if (FAILED(dxgi_factory->QueryInterface(IID_PPV_ARGS(&factory))))
    {
        return false;
    }

    BOOL supported{FALSE};
    return SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &supported, sizeof(supported))) && supported;
}

void unregister_back_buffers(nori::graphics::resource::texture_manager* textures, std::array<nori::graphics::unique_texture_handle, nori::graphics::frames_in_flight>& buffers)
{
    for (auto& handle : buffers)
    {
        if (handle)
        {
            textures->release_back_buffer(std::move(handle));
        }
    }
}
} // namespace

namespace nori::graphics::resource
{
swap_chain::~swap_chain()
{
    unregister_back_buffers(textures_, back_buffers_);
    if (frame_latency_wait_handle_)
    {
        CloseHandle(frame_latency_wait_handle_);
    }
}

std::unique_ptr<swap_chain> swap_chain::create(params args)
{
    RECT rect{};
    if (!GetClientRect(args.desc.hwnd, &rect))
    {
        return nullptr;
    }

    const bool allow_tearing{!args.desc.vsync && supports_tearing(args.dxgi_factory)};
    const UINT flags{DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (allow_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u)};
    const DXGI_SWAP_CHAIN_DESC1 dxgi_desc{
        .Width = static_cast<std::uint32_t>(rect.right - rect.left),
        .Height = static_cast<std::uint32_t>(rect.bottom - rect.top),
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {
            .Count = 1
        },
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
        .BufferCount = frames_in_flight,
        .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
        .Flags = flags
    };
    Microsoft::WRL::ComPtr<IDXGISwapChain1> base_swap_chain;
    if (FAILED(args.dxgi_factory->CreateSwapChainForHwnd(args.command_queue, args.desc.hwnd, &dxgi_desc, nullptr, nullptr, &base_swap_chain)))
    {
        return nullptr;
    }
    Microsoft::WRL::ComPtr<IDXGISwapChain4> dxgi_swap_chain;
    if (FAILED(base_swap_chain.As(&dxgi_swap_chain)))
    {
        return nullptr;
    }
    if (FAILED(dxgi_swap_chain->SetMaximumFrameLatency(maximum_frame_latency)))
    {
        return nullptr;
    }

    std::unique_ptr<swap_chain> chain{new swap_chain{std::move(dxgi_swap_chain), args.textures, args.desc.vsync, allow_tearing}};
    if (!chain->frame_latency_wait_handle_ || WaitForSingleObject(chain->frame_latency_wait_handle_, INFINITE) != WAIT_OBJECT_0)
    {
        return nullptr;
    }
    if (!chain->register_back_buffers())
    {
        return nullptr;
    }
    return chain;
}

texture_handle swap_chain::back_buffer() const
{
    return back_buffers_[back_buffer_index_].get();
}

void swap_chain::destroy_back_buffers()
{
    back_buffers_ = {};
}

result<void> swap_chain::resize(std::uint32_t width, std::uint32_t height)
{
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(dxgi_swap_chain_->GetDesc(&desc)))
    {
        return std::unexpected{error_code::swap_chain_resize_failed};
    }

    is_usable_ = false;
    unregister_back_buffers(textures_, back_buffers_);

    if (FAILED(dxgi_swap_chain_->ResizeBuffers(desc.BufferCount, width, height, desc.BufferDesc.Format, desc.Flags)))
    {
        return std::unexpected{error_code::swap_chain_invalidated};
    }

    if (!register_back_buffers())
    {
        return std::unexpected{error_code::swap_chain_invalidated};
    }
    return {};
}

bool swap_chain::wait_for_present_slot()
{
    if (!needs_frame_latency_wait_)
    {
        return true;
    }
    if (WaitForSingleObject(frame_latency_wait_handle_, INFINITE) != WAIT_OBJECT_0)
    {
        return false;
    }
    needs_frame_latency_wait_ = false;
    return true;
}

bool swap_chain::present()
{
    if (!is_usable_)
    {
        return false;
    }
    if (!wait_for_present_slot())
    {
        return false;
    }

    const UINT sync_interval{vsync_ ? 1u : 0u};
    const UINT flags{!vsync_ && allow_tearing_ ? DXGI_PRESENT_ALLOW_TEARING : 0u};
    if (FAILED(dxgi_swap_chain_->Present(sync_interval, flags)))
    {
        return false;
    }

    back_buffer_index_ = dxgi_swap_chain_->GetCurrentBackBufferIndex();
    needs_frame_latency_wait_ = true;
    return true;
}

bool swap_chain::is_usable() const
{
    return is_usable_;
}

std::uint32_t swap_chain::width() const
{
    return width_;
}

std::uint32_t swap_chain::height() const
{
    return height_;
}

swap_chain::swap_chain(Microsoft::WRL::ComPtr<IDXGISwapChain4> dxgi_swap_chain, texture_manager* textures, bool vsync, bool allow_tearing) :
    dxgi_swap_chain_{std::move(dxgi_swap_chain)},
    textures_{textures},
    back_buffers_{},
    back_buffer_index_{0},
    width_{0},
    height_{0},
    is_usable_{false},
    frame_latency_wait_handle_{dxgi_swap_chain_->GetFrameLatencyWaitableObject()},
    needs_frame_latency_wait_{false},
    vsync_{vsync},
    allow_tearing_{allow_tearing}
{
}

bool swap_chain::register_back_buffers()
{
    for (std::size_t i{0}; i < back_buffers_.size(); ++i)
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
        if (FAILED(dxgi_swap_chain_->GetBuffer(static_cast<UINT>(i), IID_PPV_ARGS(&buffer))))
        {
            unregister_back_buffers(textures_, back_buffers_);
            return false;
        }
        back_buffers_[i] = textures_->create_back_buffer(std::move(buffer));
        if (!back_buffers_[i])
        {
            unregister_back_buffers(textures_, back_buffers_);
            return false;
        }
    }

    const texture& tex{textures_->at(back_buffers_.front().get())};
    width_ = tex.width;
    height_ = tex.height;
    back_buffer_index_ = dxgi_swap_chain_->GetCurrentBackBufferIndex();
    is_usable_ = true;
    return true;
}
} // namespace nori::graphics::resource
