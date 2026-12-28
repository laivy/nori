#pragma once
#include <cstdint>
#include <memory>

#include <wrl/client.h>

#include <nori/graphics/compute_pass.hpp>
#include <nori/graphics/error_code.hpp>
#include <nori/graphics/render_pass.hpp>
#include <nori/graphics/swap_chain.hpp>

struct IDXGIFactory4;
struct ID3D12Device;

namespace nori::graphics::resource
{
class buffer_manager;
class pipeline_manager;
class sampler_manager;
class swap_chain_manager;
class texture_manager;
} // namespace nori::graphics::resource

namespace nori::graphics::rendering
{
class renderer;
} // namespace nori::graphics::rendering

namespace nori::graphics::text
{
class manager;
} // namespace nori::graphics::text

namespace nori::graphics::transfer
{
class manager;
} // namespace nori::graphics::transfer

namespace nori::graphics
{
class command_manager;
class command_queue;
class descriptor_allocator;
class upload_manager;

class context
{
public:
    ~context();

    context(const context&) = delete;
    context(context&&) = delete;
    context& operator=(const context&) = delete;
    context& operator=(context&&) = delete;

    static std::unique_ptr<context> create();

    bool begin_frame();
    result<std::uint64_t> end_frame();

    bool end_render_pass(render_pass_handle handle);
    bool end_compute_pass(compute_pass_handle handle);

#ifdef NORI_ENABLE_IMGUI
    bool begin_imgui_render_pass(const render_pass_desc& desc);
    void end_imgui_render_pass();
#endif

    bool present(swap_chain_handle handle);

    ID3D12Device* device() const;
    descriptor_allocator* descriptors();
    command_queue* queue();

    resource::buffer_manager* buffers();
    resource::texture_manager* textures();
    resource::sampler_manager* samplers();
    resource::pipeline_manager* pipelines();
    resource::swap_chain_manager* swap_chains();

    transfer::manager* transfers();
    text::manager* texts();
    command_manager* commands();

private:
    context() = default;

#ifdef NORI_ENABLE_IMGUI
    void render_imgui_platform_windows();
#endif

    Microsoft::WRL::ComPtr<IDXGIFactory4> dxgi_factory_;
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    std::unique_ptr<descriptor_allocator> descriptors_;
    std::unique_ptr<command_queue> queue_;
    std::unique_ptr<upload_manager> uploads_;

    std::unique_ptr<resource::buffer_manager> buffers_;
    std::unique_ptr<resource::texture_manager> textures_;
    std::unique_ptr<resource::sampler_manager> samplers_;
    std::unique_ptr<resource::pipeline_manager> pipelines_;
    std::unique_ptr<resource::swap_chain_manager> swap_chains_;

    std::unique_ptr<transfer::manager> transfers_;
    std::unique_ptr<text::manager> texts_;
    std::unique_ptr<command_manager> commands_;
    std::unique_ptr<rendering::renderer> renderer_;
};

context* ctx();
} // namespace nori::graphics
