#include <array>
#include <utility>
#include <vector>

#include <directx/d3dx12.h>

#include "format.hpp"
#include "rendering/renderer.hpp"
#include "resource/texture_manager.hpp"

namespace
{
void discard_subresource(ID3D12GraphicsCommandList* command_list, ID3D12Resource* resource, std::uint32_t subresource)
{
    const D3D12_DISCARD_REGION region{.FirstSubresource = subresource, .NumSubresources = 1};
    command_list->DiscardResource(resource, &region);
}

D3D12_CPU_DESCRIPTOR_HANDLE begin_render_target(nori::graphics::resource::texture& tex, const nori::graphics::begin_op_desc& op, ID3D12GraphicsCommandList* command_list)
{
    tex.states.transition(command_list, tex.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, 0);
    switch (op.type)
    {
    case nori::graphics::begin_op::load:
    {
        break;
    }
    case nori::graphics::begin_op::clear:
    {
        const std::array clear{op.clear.color.x, op.clear.color.y, op.clear.color.z, op.clear.color.w};
        command_list->ClearRenderTargetView(tex.output_handle.cpu, clear.data(), 0, nullptr);
        break;
    }
    case nori::graphics::begin_op::discard:
    {
        discard_subresource(command_list, tex.resource.Get(), 0);
        break;
    }
    default:
        std::unreachable();
    }
    return tex.output_handle.cpu;
}

D3D12_RESOURCE_STATES target_idle_state(nori::graphics::texture_usage usage)
{
    return (usage & nori::graphics::texture_usage::shader_resource) != nori::graphics::texture_usage::none ? D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE : D3D12_RESOURCE_STATE_COMMON;
}

D3D12_CPU_DESCRIPTOR_HANDLE begin_depth_stencil(nori::graphics::resource::texture& tex, const nori::graphics::depth_stencil_desc& desc, ID3D12GraphicsCommandList* command_list)
{
    tex.states.transition(command_list, tex.resource.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, 0);
    if (desc.depth_begin.type == nori::graphics::begin_op::discard)
    {
        discard_subresource(command_list, tex.resource.Get(), 0);
    }

    const bool stencil{nori::graphics::has_stencil(tex.format)};
    if (stencil)
    {
        const std::uint32_t subresource{D3D12CalcSubresource(0, 0, 1, tex.mip_levels, 1)};
        tex.states.transition(command_list, tex.resource.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, subresource);
        if (desc.stencil_begin.type == nori::graphics::begin_op::discard)
        {
            discard_subresource(command_list, tex.resource.Get(), subresource);
        }
    }

    const bool clear_depth{desc.depth_begin.type == nori::graphics::begin_op::clear};
    const bool clear_stencil{stencil && desc.stencil_begin.type == nori::graphics::begin_op::clear};
    D3D12_CLEAR_FLAGS flags{};
    if (clear_depth)
    {
        flags |= D3D12_CLEAR_FLAG_DEPTH;
    }
    if (clear_stencil)
    {
        flags |= D3D12_CLEAR_FLAG_STENCIL;
    }
    if (flags != 0)
    {
        const float depth_value{clear_depth ? desc.depth_begin.clear.depth : 0.0f};
        const std::uint8_t stencil_value{clear_stencil ? desc.stencil_begin.clear.stencil : std::uint8_t{0}};
        command_list->ClearDepthStencilView(tex.output_handle.cpu, flags, depth_value, stencil_value, 0, nullptr);
    }
    return tex.output_handle.cpu;
}

void end_target(nori::graphics::resource::texture& tex, nori::graphics::end_op_desc op, ID3D12GraphicsCommandList* command_list)
{
    switch (op.type)
    {
    case nori::graphics::end_op::store:
    {
        break;
    }
    case nori::graphics::end_op::discard:
    {
        discard_subresource(command_list, tex.resource.Get(), 0);
        break;
    }
    default:
        std::unreachable();
    }
    tex.states.transition(command_list, tex.resource.Get(), target_idle_state(tex.usage), 0);
}

void end_depth_stencil(nori::graphics::resource::texture& tex, const nori::graphics::depth_stencil_desc& desc, ID3D12GraphicsCommandList* command_list)
{
    const D3D12_RESOURCE_STATES final_state{target_idle_state(tex.usage)};
    if (desc.depth_end.type == nori::graphics::end_op::discard)
    {
        discard_subresource(command_list, tex.resource.Get(), 0);
    }
    if (nori::graphics::has_stencil(tex.format))
    {
        const std::uint32_t subresource{D3D12CalcSubresource(0, 0, 1, tex.mip_levels, 1)};
        if (desc.stencil_end.type == nori::graphics::end_op::discard)
        {
            discard_subresource(command_list, tex.resource.Get(), subresource);
        }
        tex.states.transition(command_list, tex.resource.Get(), final_state, subresource);
    }
    tex.states.transition(command_list, tex.resource.Get(), final_state, 0);
}
} // namespace

namespace nori::graphics::rendering
{
std::optional<resource::render_target_info> renderer::make_render_target_info(const render_pass_desc& desc) const
{
    if (desc.render_targets.size() > D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT)
    {
        return std::nullopt;
    }
    resource::render_target_info info{};
    info.signature.render_target_formats.reserve(desc.render_targets.size());
    for (const auto& render_target : desc.render_targets)
    {
        const resource::texture& tex{textures_->at(render_target.target)};
        const bool first_target{info.signature.render_target_formats.empty()};
        if ((tex.usage & texture_usage::render_target) == texture_usage::none ||
            (!first_target && tex.sample_count != info.signature.sample_count))
        {
            return std::nullopt;
        }
        if (first_target)
        {
            info.size = math::vec2{static_cast<float>(tex.width), static_cast<float>(tex.height)};
            info.signature.sample_count = tex.sample_count;
        }
        info.signature.render_target_formats.push_back(tex.format);
    }
    if (desc.depth_stencil)
    {
        const resource::texture& tex{textures_->at(desc.depth_stencil->target)};
        const bool depth_only{desc.render_targets.empty()};
        if ((tex.usage & texture_usage::depth_stencil) == texture_usage::none ||
            (!depth_only && tex.sample_count != info.signature.sample_count))
        {
            return std::nullopt;
        }
        info.signature.depth_stencil_format = tex.format;
        if (depth_only)
        {
            info.size = math::vec2{static_cast<float>(tex.width), static_cast<float>(tex.height)};
            info.signature.sample_count = tex.sample_count;
        }
    }
    return info;
}

void renderer::begin_render_targets(const render_pass_desc& desc)
{
    std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> rtvs;
    rtvs.reserve(desc.render_targets.size());
    for (const auto& render_target : desc.render_targets)
    {
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv{begin_render_target(textures_->at(render_target.target), render_target.begin, command_list())};
        rtvs.push_back(rtv);
    }

    D3D12_CPU_DESCRIPTOR_HANDLE dsv{};
    if (desc.depth_stencil)
    {
        dsv = begin_depth_stencil(textures_->at(desc.depth_stencil->target), *desc.depth_stencil, command_list());
    }

    command_list()->OMSetRenderTargets(static_cast<UINT>(rtvs.size()), rtvs.data(), FALSE, desc.depth_stencil ? &dsv : nullptr);
}

void renderer::end_render_targets(const render_pass_desc& desc)
{
    for (const auto& render_target : desc.render_targets)
    {
        end_target(textures_->at(render_target.target), render_target.end, command_list());
    }
    if (desc.depth_stencil)
    {
        end_depth_stencil(textures_->at(desc.depth_stencil->target), *desc.depth_stencil, command_list());
    }
}
} // namespace nori::graphics::rendering
