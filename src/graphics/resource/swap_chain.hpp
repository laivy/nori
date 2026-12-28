#pragma once
#include <array>
#include <cstdint>
#include <memory>

#include <Windows.h>
#include <directx/d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <nori/graphics/error_code.hpp>
#include <nori/graphics/swap_chain.hpp>
#include <nori/graphics/texture.hpp>
#include <nori/graphics/win32.hpp>

#include "config.hpp"

namespace nori::graphics::resource
{
class texture_manager;

class swap_chain
{
public:
    struct params
    {
        swap_chain_desc desc;
        IDXGIFactory4* dxgi_factory;
        ID3D12CommandQueue* command_queue;
        texture_manager* textures;
    };

    ~swap_chain();

    swap_chain(const swap_chain&) = delete;
    swap_chain(swap_chain&&) = delete;
    swap_chain& operator=(const swap_chain&) = delete;
    swap_chain& operator=(swap_chain&&) = delete;

    static std::unique_ptr<swap_chain> create(params args);

    texture_handle back_buffer() const;
    void destroy_back_buffers();
    result<void> resize(std::uint32_t width, std::uint32_t height);

    bool wait_for_present_slot();
    bool present();

    bool is_usable() const;
    std::uint32_t width() const;
    std::uint32_t height() const;

private:
    swap_chain(Microsoft::WRL::ComPtr<IDXGISwapChain4> dxgi_swap_chain, texture_manager* textures, bool vsync, bool allow_tearing);

    bool register_back_buffers();

    Microsoft::WRL::ComPtr<IDXGISwapChain4> dxgi_swap_chain_;
    texture_manager* const textures_;

    std::array<unique_texture_handle, frames_in_flight> back_buffers_;
    std::uint32_t back_buffer_index_;
    std::uint32_t width_;
    std::uint32_t height_;
    bool is_usable_;

    HANDLE frame_latency_wait_handle_;
    bool needs_frame_latency_wait_;

    bool vsync_;
    bool allow_tearing_;
};
} // namespace nori::graphics::resource
