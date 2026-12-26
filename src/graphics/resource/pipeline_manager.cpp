#include <algorithm>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <directx/d3dx12.h>

#include "command_queue.hpp"
#include "compare_op.hpp"
#include "format.hpp"
#include "resource/pipeline_manager.hpp"

namespace
{
constexpr D3D12_SHADER_VISIBILITY shader_visibility(nori::graphics::shader_stage stage)
{
    switch (std::to_underlying(stage))
    {
    case std::to_underlying(nori::graphics::shader_stage::vertex):
    {
        return D3D12_SHADER_VISIBILITY_VERTEX;
    }
    case std::to_underlying(nori::graphics::shader_stage::pixel):
    {
        return D3D12_SHADER_VISIBILITY_PIXEL;
    }
    case std::to_underlying(nori::graphics::shader_stage::compute):
    case std::to_underlying(nori::graphics::shader_stage::vertex | nori::graphics::shader_stage::pixel):
    {
        return D3D12_SHADER_VISIBILITY_ALL;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_DESCRIPTOR_RANGE_TYPE descriptor_type(nori::graphics::shader_binding_type type)
{
    switch (type)
    {
    case nori::graphics::shader_binding_type::buffer_srv:
    case nori::graphics::shader_binding_type::texture_srv:
    {
        return D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    }
    case nori::graphics::shader_binding_type::buffer_uav:
    case nori::graphics::shader_binding_type::texture_uav:
    {
        return D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
    }
    case nori::graphics::shader_binding_type::sampler:
    {
        return D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
    }
    default:
        std::unreachable();
    }
}

Microsoft::WRL::ComPtr<ID3D12RootSignature> build_root_signature(ID3D12Device* device, std::span<const nori::graphics::shader_binding> bindings, D3D12_ROOT_SIGNATURE_FLAGS flags, std::optional<std::uint32_t> pixel_buffer_register = std::nullopt)
{
    std::vector<D3D12_ROOT_PARAMETER> parameters;
    std::vector<D3D12_DESCRIPTOR_RANGE> ranges;
    parameters.reserve(bindings.size() + pixel_buffer_register.has_value());
    ranges.reserve(bindings.size());
    for (const auto& binding : bindings)
    {
        const D3D12_SHADER_VISIBILITY visibility{shader_visibility(binding.visibility)};
        CD3DX12_ROOT_PARAMETER parameter;
        if (binding.type == nori::graphics::shader_binding_type::constant_buffer)
        {
            parameter.InitAsConstantBufferView(binding.shader_register, 0, visibility);
        }
        else
        {
            ranges.push_back(CD3DX12_DESCRIPTOR_RANGE{descriptor_type(binding.type), 1, binding.shader_register});
            parameter.InitAsDescriptorTable(1, &ranges.back(), visibility);
        }
        parameters.push_back(parameter);
    }
    if (pixel_buffer_register)
    {
        CD3DX12_ROOT_PARAMETER parameter;
        parameter.InitAsShaderResourceView(*pixel_buffer_register, 0, D3D12_SHADER_VISIBILITY_PIXEL);
        parameters.push_back(parameter);
    }

    const CD3DX12_ROOT_SIGNATURE_DESC desc{static_cast<UINT>(parameters.size()), parameters.data(), 0, nullptr, flags};
    return nori::graphics::resource::create_root_signature(device, desc);
}

constexpr D3D12_PRIMITIVE_TOPOLOGY_TYPE topology_type(nori::graphics::primitive_topology topology)
{
    switch (topology)
    {
    case nori::graphics::primitive_topology::point_list:
    {
        return D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
    }
    case nori::graphics::primitive_topology::line_list:
    case nori::graphics::primitive_topology::line_strip:
    {
        return D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
    }
    case nori::graphics::primitive_topology::triangle_list:
    case nori::graphics::primitive_topology::triangle_strip:
    {
        return D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_STENCIL_OP to_stencil_op(nori::graphics::stencil_op value)
{
    switch (value)
    {
    case nori::graphics::stencil_op::keep:
    {
        return D3D12_STENCIL_OP_KEEP;
    }
    case nori::graphics::stencil_op::zero:
    {
        return D3D12_STENCIL_OP_ZERO;
    }
    case nori::graphics::stencil_op::replace:
    {
        return D3D12_STENCIL_OP_REPLACE;
    }
    case nori::graphics::stencil_op::increment_saturate:
    {
        return D3D12_STENCIL_OP_INCR_SAT;
    }
    case nori::graphics::stencil_op::decrement_saturate:
    {
        return D3D12_STENCIL_OP_DECR_SAT;
    }
    case nori::graphics::stencil_op::invert:
    {
        return D3D12_STENCIL_OP_INVERT;
    }
    case nori::graphics::stencil_op::increment:
    {
        return D3D12_STENCIL_OP_INCR;
    }
    case nori::graphics::stencil_op::decrement:
    {
        return D3D12_STENCIL_OP_DECR;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_DEPTH_STENCILOP_DESC to_stencil_face(const nori::graphics::stencil_op_desc& desc)
{
    return D3D12_DEPTH_STENCILOP_DESC{to_stencil_op(desc.fail_op), to_stencil_op(desc.depth_fail_op), to_stencil_op(desc.pass_op), to_compare_op(desc.comparison)};
}

constexpr D3D12_BLEND to_blend(nori::graphics::blend_factor value)
{
    switch (value)
    {
    case nori::graphics::blend_factor::zero:
    {
        return D3D12_BLEND_ZERO;
    }
    case nori::graphics::blend_factor::one:
    {
        return D3D12_BLEND_ONE;
    }
    case nori::graphics::blend_factor::source_alpha:
    {
        return D3D12_BLEND_SRC_ALPHA;
    }
    case nori::graphics::blend_factor::inverse_source_alpha:
    {
        return D3D12_BLEND_INV_SRC_ALPHA;
    }
    case nori::graphics::blend_factor::destination_alpha:
    {
        return D3D12_BLEND_DEST_ALPHA;
    }
    case nori::graphics::blend_factor::inverse_destination_alpha:
    {
        return D3D12_BLEND_INV_DEST_ALPHA;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_BLEND_OP to_blend_op(nori::graphics::blend_op value)
{
    switch (value)
    {
    case nori::graphics::blend_op::add:
    {
        return D3D12_BLEND_OP_ADD;
    }
    case nori::graphics::blend_op::subtract:
    {
        return D3D12_BLEND_OP_SUBTRACT;
    }
    case nori::graphics::blend_op::reverse_subtract:
    {
        return D3D12_BLEND_OP_REV_SUBTRACT;
    }
    case nori::graphics::blend_op::minimum:
    {
        return D3D12_BLEND_OP_MIN;
    }
    case nori::graphics::blend_op::maximum:
    {
        return D3D12_BLEND_OP_MAX;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_CULL_MODE to_cull_mode(nori::graphics::cull_mode value)
{
    switch (value)
    {
    case nori::graphics::cull_mode::none:
    {
        return D3D12_CULL_MODE_NONE;
    }
    case nori::graphics::cull_mode::front:
    {
        return D3D12_CULL_MODE_FRONT;
    }
    case nori::graphics::cull_mode::back:
    {
        return D3D12_CULL_MODE_BACK;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_FILL_MODE to_fill_mode(nori::graphics::fill_mode value)
{
    switch (value)
    {
    case nori::graphics::fill_mode::solid:
    {
        return D3D12_FILL_MODE_SOLID;
    }
    case nori::graphics::fill_mode::wireframe:
    {
        return D3D12_FILL_MODE_WIREFRAME;
    }
    default:
        std::unreachable();
    }
}

constexpr BOOL is_counter_clockwise(nori::graphics::front_face value)
{
    switch (value)
    {
    case nori::graphics::front_face::clockwise:
    {
        return FALSE;
    }
    case nori::graphics::front_face::counter_clockwise:
    {
        return TRUE;
    }
    default:
        std::unreachable();
    }
}

bool is_valid_render_pipeline_desc(const nori::graphics::render_pipeline_desc& desc)
{
    if (std::ranges::any_of(desc.bindings, [](const nori::graphics::shader_binding& binding)
    {
        return binding.type == nori::graphics::shader_binding_type::buffer_uav ||
            binding.type == nori::graphics::shader_binding_type::texture_uav ||
            (binding.visibility & nori::graphics::shader_stage::compute) != nori::graphics::shader_stage::none;
    }))
    {
        return false;
    }
    const std::size_t render_target_count{desc.render_target_formats.size()};
    if (render_target_count > D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT || desc.render_target_blends.size() != render_target_count)
    {
        return false;
    }
    if (!desc.pixel_shader && (render_target_count != 0 || !desc.depth_stencil_format))
    {
        return false;
    }
    return !desc.stencil || (desc.depth_stencil_format && nori::graphics::has_stencil(*desc.depth_stencil_format));
}

CD3DX12_DEPTH_STENCIL_DESC make_depth_stencil_desc(const nori::graphics::render_pipeline_desc& desc)
{
    CD3DX12_DEPTH_STENCIL_DESC depth_stencil{D3D12_DEFAULT};
    depth_stencil.DepthEnable = desc.depth.has_value();
    depth_stencil.DepthWriteMask = desc.depth && desc.depth->write_enabled ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    depth_stencil.DepthFunc = to_compare_op(desc.depth ? desc.depth->comparison : nori::graphics::compare_op::always);
    depth_stencil.StencilEnable = desc.stencil.has_value();
    if (desc.stencil)
    {
        depth_stencil.StencilReadMask = desc.stencil->read_mask;
        depth_stencil.StencilWriteMask = desc.stencil->write_mask;
        depth_stencil.FrontFace = to_stencil_face(desc.stencil->front);
        depth_stencil.BackFace = to_stencil_face(desc.stencil->back);
    }
    return depth_stencil;
}

CD3DX12_BLEND_DESC make_blend_desc(std::span<const nori::graphics::render_target_blend_desc> blends)
{
    CD3DX12_BLEND_DESC blend{D3D12_DEFAULT};
    blend.IndependentBlendEnable = blends.size() > 1;
    for (std::size_t index{0}; index < blends.size(); ++index)
    {
        const nori::graphics::render_target_blend_desc& source{blends[index]};
        D3D12_RENDER_TARGET_BLEND_DESC& target{blend.RenderTarget[index]};
        target.BlendEnable = source.enabled;
        target.SrcBlend = to_blend(source.source_color);
        target.DestBlend = to_blend(source.destination_color);
        target.BlendOp = to_blend_op(source.color_operation);
        target.SrcBlendAlpha = to_blend(source.source_alpha);
        target.DestBlendAlpha = to_blend(source.destination_alpha);
        target.BlendOpAlpha = to_blend_op(source.alpha_operation);
        target.RenderTargetWriteMask = static_cast<UINT8>(source.write_mask);
    }
    return blend;
}

CD3DX12_RASTERIZER_DESC make_rasterizer_desc(nori::graphics::rasterizer_desc desc)
{
    CD3DX12_RASTERIZER_DESC rasterizer{D3D12_DEFAULT};
    rasterizer.FillMode = to_fill_mode(desc.fill);
    rasterizer.CullMode = to_cull_mode(desc.cull);
    rasterizer.FrontCounterClockwise = is_counter_clockwise(desc.front);
    rasterizer.DepthBias = desc.depth_bias;
    rasterizer.DepthBiasClamp = desc.depth_bias_clamp;
    rasterizer.SlopeScaledDepthBias = desc.slope_scaled_depth_bias;
    return rasterizer;
}
} // namespace

namespace nori::graphics::resource
{
pipeline_manager::pipeline_manager(params args) :
    device_{args.device},
    queue_{args.queue}
{
}

shader_handle pipeline_manager::create_shader(std::span<const std::byte> bytecode)
{
    return shaders_.emplace(shader{.bytecode = std::vector{std::from_range, bytecode}});
}

void pipeline_manager::destroy(shader_handle handle)
{
    shaders_.erase(handle);
}

render_pipeline_handle pipeline_manager::create_pipeline(const render_pipeline_desc& desc, std::optional<std::uint32_t> pixel_buffer_register)
{
    std::optional<render_pipeline> created{create_render_pipeline_resource(desc, pixel_buffer_register)};
    if (!created)
    {
        return {};
    }
    return render_pipelines_.emplace(std::move(*created));
}

void pipeline_manager::destroy(render_pipeline_handle handle)
{
    queue_->release(std::move(render_pipelines_.at(handle)));
    render_pipelines_.erase(handle);
}

void pipeline_manager::bind(render_pipeline_handle handle, ID3D12GraphicsCommandList* command_list) const
{
    const render_pipeline& entry{render_pipelines_.at(handle)};
    command_list->SetGraphicsRootSignature(entry.root_signature.Get());
    command_list->SetPipelineState(entry.pipeline_state.Get());
}

compute_pipeline_handle pipeline_manager::create_pipeline(const compute_pipeline_desc& desc)
{
    if (std::ranges::any_of(desc.bindings, [](const shader_binding& binding)
    {
        return binding.visibility != shader_stage::compute;
    }))
    {
        return {};
    }
    compute_pipeline created{
        .bindings = {desc.bindings.begin(), desc.bindings.end()},
        .root_signature = build_root_signature(device_, desc.bindings, D3D12_ROOT_SIGNATURE_FLAG_NONE)
    };
    if (!created.root_signature)
    {
        return {};
    }

    const shader& cs{shaders_.at(desc.compute_shader)};
    const D3D12_COMPUTE_PIPELINE_STATE_DESC state{
        .pRootSignature = created.root_signature.Get(),
        .CS = {.pShaderBytecode = cs.bytecode.data(), .BytecodeLength = cs.bytecode.size()}
    };
    if (FAILED(device_->CreateComputePipelineState(&state, IID_PPV_ARGS(&created.pipeline_state))))
    {
        return {};
    }
    return compute_pipelines_.emplace(std::move(created));
}

void pipeline_manager::destroy(compute_pipeline_handle handle)
{
    queue_->release(std::move(compute_pipelines_.at(handle)));
    compute_pipelines_.erase(handle);
}

void pipeline_manager::bind(compute_pipeline_handle handle, ID3D12GraphicsCommandList* command_list) const
{
    const compute_pipeline& entry{compute_pipelines_.at(handle)};
    command_list->SetComputeRootSignature(entry.root_signature.Get());
    command_list->SetPipelineState(entry.pipeline_state.Get());
}

const render_pipeline& pipeline_manager::at(render_pipeline_handle handle) const
{
    return render_pipelines_.at(handle);
}

const compute_pipeline& pipeline_manager::at(compute_pipeline_handle handle) const
{
    return compute_pipelines_.at(handle);
}

std::optional<render_pipeline> pipeline_manager::create_render_pipeline_resource(const render_pipeline_desc& desc, std::optional<std::uint32_t> pixel_buffer_register) const
{
    if (!is_valid_render_pipeline_desc(desc))
    {
        return std::nullopt;
    }

    const D3D12_ROOT_SIGNATURE_FLAGS flags{D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT | D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS};
    render_pipeline created{
        .bindings = {desc.bindings.begin(), desc.bindings.end()},
        .targets = {
            {desc.render_target_formats.begin(), desc.render_target_formats.end()},
            desc.depth_stencil_format,
            desc.sample_count
        },
        .vertex_stride = desc.layout.stride,
        .topology = desc.topology,
        .root_signature = build_root_signature(device_, desc.bindings, flags, pixel_buffer_register)
    };
    if (!created.root_signature)
    {
        return std::nullopt;
    }

    std::vector<std::string> semantics;
    semantics.reserve(desc.layout.elements.size());
    std::vector<D3D12_INPUT_ELEMENT_DESC> input_elements;
    input_elements.reserve(desc.layout.elements.size());
    for (const input_element& element : desc.layout.elements)
    {
        const std::string& semantic{semantics.emplace_back(element.semantic_name)};
        input_elements.push_back({semantic.c_str(), element.semantic_index, to_dxgi_format(element.format), 0, element.offset, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0});
    }

    const std::size_t render_target_count{desc.render_target_formats.size()};
    const shader& vs{shaders_.at(desc.vertex_shader)};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipeline_state_desc{
        .pRootSignature = created.root_signature.Get(),
        .VS = {.pShaderBytecode = vs.bytecode.data(), .BytecodeLength = vs.bytecode.size()},
        .BlendState = make_blend_desc(desc.render_target_blends),
        .SampleMask = UINT_MAX,
        .RasterizerState = make_rasterizer_desc(desc.rasterizer),
        .DepthStencilState = make_depth_stencil_desc(desc),
        .InputLayout = {input_elements.empty() ? nullptr : input_elements.data(), static_cast<UINT>(input_elements.size())},
        .PrimitiveTopologyType = topology_type(desc.topology),
        .NumRenderTargets = static_cast<UINT>(render_target_count),
        .DSVFormat = desc.depth_stencil_format ? to_dxgi_format(*desc.depth_stencil_format) : DXGI_FORMAT_UNKNOWN,
        .SampleDesc = {.Count = desc.sample_count}
    };
    if (desc.pixel_shader)
    {
        const shader& ps{shaders_.at(desc.pixel_shader)};
        pipeline_state_desc.PS = {.pShaderBytecode = ps.bytecode.data(), .BytecodeLength = ps.bytecode.size()};
    }
    for (std::size_t index{0}; index < render_target_count; ++index)
    {
        pipeline_state_desc.RTVFormats[index] = to_dxgi_format(desc.render_target_formats[index]);
    }
    if (FAILED(device_->CreateGraphicsPipelineState(&pipeline_state_desc, IID_PPV_ARGS(&created.pipeline_state))))
    {
        return std::nullopt;
    }
    return created;
}

Microsoft::WRL::ComPtr<ID3D12RootSignature> create_root_signature(ID3D12Device* device, const D3D12_ROOT_SIGNATURE_DESC& desc)
{
    Microsoft::WRL::ComPtr<ID3DBlob> serialized;
    if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, nullptr)))
    {
        return {};
    }
    Microsoft::WRL::ComPtr<ID3D12RootSignature> signature;
    if (FAILED(device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&signature))))
    {
        return {};
    }
    return signature;
}
} // namespace nori::graphics::resource
