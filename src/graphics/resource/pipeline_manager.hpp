#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <nori/core/slot_map.hpp>
#include <nori/graphics/pipeline.hpp>

#include "resource/render_target_signature.hpp"

namespace nori::graphics
{
class command_queue;
} // namespace nori::graphics

namespace nori::graphics::resource
{
struct render_pipeline
{
    std::vector<shader_binding> bindings;
    render_target_signature targets;
    std::uint32_t vertex_stride;
    primitive_topology topology;

    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_state;
};

struct compute_pipeline
{
    std::vector<shader_binding> bindings;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_state;
};

struct shader
{
    std::vector<std::byte> bytecode;
};

class pipeline_manager
{
public:
    struct params
    {
        ID3D12Device* device;
        command_queue* queue;
    };

    explicit pipeline_manager(params args);

    pipeline_manager(const pipeline_manager&) = delete;
    pipeline_manager(pipeline_manager&&) = delete;
    pipeline_manager& operator=(const pipeline_manager&) = delete;
    pipeline_manager& operator=(pipeline_manager&&) = delete;

    shader_handle create_shader(std::span<const std::byte> bytecode);
    void destroy(shader_handle handle);

    render_pipeline_handle create_pipeline(const render_pipeline_desc& desc, std::optional<std::uint32_t> pixel_buffer_register = std::nullopt);
    void destroy(render_pipeline_handle handle);
    void bind(render_pipeline_handle handle, ID3D12GraphicsCommandList* command_list) const;

    compute_pipeline_handle create_pipeline(const compute_pipeline_desc& desc);
    void destroy(compute_pipeline_handle handle);
    void bind(compute_pipeline_handle handle, ID3D12GraphicsCommandList* command_list) const;

    const render_pipeline& at(render_pipeline_handle handle) const;
    const compute_pipeline& at(compute_pipeline_handle handle) const;

private:
    std::optional<render_pipeline> create_render_pipeline_resource(const render_pipeline_desc& desc, std::optional<std::uint32_t> pixel_buffer_register) const;

    ID3D12Device* const device_;
    command_queue* const queue_;
    core::slot_map<shader_handle, shader> shaders_;
    core::slot_map<render_pipeline_handle, render_pipeline> render_pipelines_;
    core::slot_map<compute_pipeline_handle, compute_pipeline> compute_pipelines_;
};

Microsoft::WRL::ComPtr<ID3D12RootSignature> create_root_signature(ID3D12Device* device, const D3D12_ROOT_SIGNATURE_DESC& desc);

inline constexpr render_target_blend_desc premultiplied_alpha_blend{
    true,
    blend_factor::one,
    blend_factor::inverse_source_alpha,
    blend_op::add,
    blend_factor::one,
    blend_factor::inverse_source_alpha,
    blend_op::add,
    color_write_mask::all
};
} // namespace nori::graphics::resource
