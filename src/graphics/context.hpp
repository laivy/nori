#pragma once
#include <cstdint>
#include <memory>
#include <span>

#include <wrl/client.h>

#include <nori/graphics/buffer.hpp>
#include <nori/graphics/compute_pass.hpp>
#include <nori/graphics/error_code.hpp>
#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/render_pass.hpp>
#include <nori/graphics/sampler.hpp>
#include <nori/graphics/swap_chain.hpp>
#include <nori/graphics/texture.hpp>
#include <nori/graphics/transfer.hpp>
#include <nori/graphics/win32.hpp>
#include <nori/resource/image.hpp>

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

    render_pass_handle begin_render_pass(const render_pass_desc& desc);
    bool end_render_pass(render_pass_handle handle);

    compute_pass_handle begin_compute_pass();
    bool end_compute_pass(compute_pass_handle handle);

#ifdef NORI_ENABLE_IMGUI
    bool begin_imgui_render_pass(const render_pass_desc& desc);
    void end_imgui_render_pass();
#endif

    bool present(swap_chain_handle handle);

    result<std::uint64_t> submit();
    bool poll(std::uint64_t fence_value);
    bool wait(std::uint64_t fence_value);

    ID3D12Device* device() const;
    descriptor_allocator* descriptors();
    command_queue* queue();
    resource::texture_manager* textures();
    text::manager* texts();
    command_manager* commands();

    result<swap_chain_handle> create_swap_chain(swap_chain_desc desc);
    void destroy(swap_chain_handle handle);
    texture_handle back_buffer(swap_chain_handle handle) const;
    result<void> resize_swap_chain(swap_chain_handle handle, std::uint32_t width, std::uint32_t height);

    result<texture_handle> create_texture(texture_desc desc);
    result<texture_handle> create_texture(nori::resource::image_view image);
    void destroy(texture_handle handle);
    result<void> update_texture(texture_handle handle, texture_region region, texture_data data);

    result<buffer_handle> create_buffer(buffer_desc desc, std::span<const std::byte> initial_data);
    void destroy(buffer_handle handle);
    result<void> update_buffer(buffer_handle handle, std::uint64_t offset, std::span<const std::byte> data);
    result<frame_upload_buffer_view> create_frame_upload_buffer(buffer_usage usage, std::span<const std::byte> data);

    shader_handle create_shader(std::span<const std::byte> bytecode);
    void destroy(shader_handle handle);
    render_pipeline_handle create_render_pipeline(const render_pipeline_desc& desc);
    void destroy(render_pipeline_handle handle);
    compute_pipeline_handle create_compute_pipeline(const compute_pipeline_desc& desc);
    void destroy(compute_pipeline_handle handle);

    sampler_handle create_sampler(sampler_desc desc);
    void destroy(sampler_handle handle);

    result<void> copy_buffer(buffer_handle source, std::uint64_t source_offset, buffer_handle destination, std::uint64_t destination_offset, std::uint64_t size);
    result<void> copy_texture(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region);
    result<void> blit_texture(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region, blit_filter filter);
    result<void> resolve_texture(texture_handle source, texture_handle destination);
    result<void> generate_mips(texture_handle texture);

    result<readback_handle> read_texture(texture_handle texture, texture_region region);
    void destroy(readback_handle handle);
    readback_result poll(readback_handle handle);

private:
    struct params;

    explicit context(params args);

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
