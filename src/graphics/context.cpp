#include <utility>

#include <directx/d3d12.h>
#include <dxgi1_6.h>

#include <nori/core/abort.hpp>

#include "command_manager.hpp"
#include "command_queue.hpp"
#include "context.hpp"
#include "descriptor_allocator.hpp"
#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/swap_chain_manager.hpp"
#include "resource/texture_manager.hpp"
#include "text/manager.hpp"
#include "transfer/manager.hpp"
#include "upload_manager.hpp"

namespace
{
Microsoft::WRL::ComPtr<IDXGIFactory4> create_dxgi_factory()
{
    UINT flags{0};
#ifndef NDEBUG
    Microsoft::WRL::ComPtr<ID3D12Debug> debug_controller;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug_controller))))
    {
        debug_controller->EnableDebugLayer();
        flags |= DXGI_CREATE_FACTORY_DEBUG;
    }
#endif
    Microsoft::WRL::ComPtr<IDXGIFactory4> dxgi_factory;
    if (FAILED(CreateDXGIFactory2(flags, IID_PPV_ARGS(&dxgi_factory))))
    {
        return {};
    }
    return dxgi_factory;
}

Microsoft::WRL::ComPtr<ID3D12Device> create_device(IDXGIFactory4* dxgi_factory)
{
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    for (std::uint32_t index{0}; dxgi_factory->EnumAdapters1(index, &adapter) != DXGI_ERROR_NOT_FOUND; ++index)
    {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        Microsoft::WRL::ComPtr<ID3D12Device> device;
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
            SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))))
        {
            return device;
        }
    }
    if (FAILED(dxgi_factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))))
    {
        return {};
    }
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))))
    {
        return {};
    }
    return device;
}
} // namespace

namespace nori::graphics
{
context::~context()
{
    commands_.reset();
    if (queue_)
    {
        queue_->discard();
        if (!queue_->wait_idle() && !queue_->is_device_removed())
        {
            core::abort("gpu shutdown synchronization failed");
        }
    }
}

std::unique_ptr<context> context::create()
{
    std::unique_ptr<context> ctx{new context{}};
    ctx->dxgi_factory_ = create_dxgi_factory();
    if (!ctx->dxgi_factory_)
    {
        return nullptr;
    }
    ctx->device_ = create_device(ctx->dxgi_factory_.Get());
    if (!ctx->device_)
    {
        return nullptr;
    }
    ctx->descriptors_ = descriptor_allocator::create(ctx->device_.Get());
    if (!ctx->descriptors_)
    {
        return nullptr;
    }
    ctx->queue_ = command_queue::create(ctx->device_.Get());
    if (!ctx->queue_)
    {
        return nullptr;
    }
    ctx->uploads_ = std::make_unique<upload_manager>(upload_manager::params{
        .device = ctx->device_.Get(),
        .queue = ctx->queue_.get(),
    });
    ctx->buffers_ = std::make_unique<resource::buffer_manager>(resource::buffer_manager::params{
        .device = ctx->device_.Get(),
        .descriptors = ctx->descriptors_.get(),
        .queue = ctx->queue_.get(),
        .uploads = ctx->uploads_.get(),
    });
    ctx->textures_ = std::make_unique<resource::texture_manager>(resource::texture_manager::params{
        .device = ctx->device_.Get(),
        .descriptors = ctx->descriptors_.get(),
        .queue = ctx->queue_.get(),
        .uploads = ctx->uploads_.get(),
    });
    ctx->samplers_ = std::make_unique<resource::sampler_manager>(resource::sampler_manager::params{
        .device = ctx->device_.Get(),
        .descriptors = ctx->descriptors_.get(),
        .queue = ctx->queue_.get(),
    });
    ctx->pipelines_ = std::make_unique<resource::pipeline_manager>(resource::pipeline_manager::params{
        .device = ctx->device_.Get(),
        .queue = ctx->queue_.get(),
    });
    ctx->swap_chains_ = std::make_unique<resource::swap_chain_manager>(resource::swap_chain_manager::params{
        .dxgi_factory = ctx->dxgi_factory_.Get(),
        .queue = ctx->queue_.get(),
        .textures = ctx->textures_.get(),
    });
    ctx->transfers_ = std::make_unique<transfer::manager>(transfer::manager::params{
        .device = ctx->device_.Get(),
        .descriptors = ctx->descriptors_.get(),
        .queue = ctx->queue_.get(),
        .buffers = ctx->buffers_.get(),
        .textures = ctx->textures_.get(),
    });
    ctx->texts_ = text::manager::create({
        .buffers = ctx->buffers_.get(),
        .textures = ctx->textures_.get(),
        .samplers = ctx->samplers_.get(),
        .pipelines = ctx->pipelines_.get(),
    });
    if (!ctx->texts_)
    {
        return nullptr;
    }
    ctx->commands_ = std::make_unique<command_manager>();
    ctx->renderer_ = std::make_unique<rendering::renderer>(rendering::renderer::params{
        .descriptors = ctx->descriptors_.get(),
        .queue = ctx->queue_.get(),
        .buffers = ctx->buffers_.get(),
        .textures = ctx->textures_.get(),
        .samplers = ctx->samplers_.get(),
        .pipelines = ctx->pipelines_.get(),
        .texts = ctx->texts_.get(),
    });
    return ctx;
}

ID3D12Device* context::device() const
{
    return device_.Get();
}

descriptor_allocator* context::descriptors()
{
    return descriptors_.get();
}

command_queue* context::queue()
{
    return queue_.get();
}

resource::buffer_manager* context::buffers()
{
    return buffers_.get();
}

resource::texture_manager* context::textures()
{
    return textures_.get();
}

resource::sampler_manager* context::samplers()
{
    return samplers_.get();
}

resource::pipeline_manager* context::pipelines()
{
    return pipelines_.get();
}

resource::swap_chain_manager* context::swap_chains()
{
    return swap_chains_.get();
}

transfer::manager* context::transfers()
{
    return transfers_.get();
}

text::manager* context::texts()
{
    return texts_.get();
}

command_manager* context::commands()
{
    return commands_.get();
}
} // namespace nori::graphics
