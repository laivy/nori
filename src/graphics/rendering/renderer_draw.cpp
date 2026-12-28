#include <utility>

#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/pipeline_manager.hpp"

namespace
{
constexpr D3D12_PRIMITIVE_TOPOLOGY to_d3d12_topology(nori::graphics::primitive_topology topology)
{
    switch (topology)
    {
    case nori::graphics::primitive_topology::point_list:
    {
        return D3D_PRIMITIVE_TOPOLOGY_POINTLIST;
    }
    case nori::graphics::primitive_topology::line_list:
    {
        return D3D_PRIMITIVE_TOPOLOGY_LINELIST;
    }
    case nori::graphics::primitive_topology::line_strip:
    {
        return D3D_PRIMITIVE_TOPOLOGY_LINESTRIP;
    }
    case nori::graphics::primitive_topology::triangle_list:
    {
        return D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    }
    case nori::graphics::primitive_topology::triangle_strip:
    {
        return D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
    }
    default:
        std::unreachable();
    }
}

constexpr DXGI_FORMAT to_index_format(nori::graphics::index_format format)
{
    return format == nori::graphics::index_format::uint16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
}
} // namespace

namespace nori::graphics::rendering
{
bool renderer::bind_draw(const command_draw_state& state)
{
    const resource::render_pipeline& entry{pipelines_->at(state.pipeline)};
    if (active_pass_->target_info.signature != entry.targets)
    {
        return false;
    }
    command_list()->SetGraphicsRootSignature(entry.root_signature.Get());
    command_list()->SetPipelineState(entry.pipeline_state.Get());
    if (!bind_resources(entry.bindings, state.bindings, state.constants))
    {
        return false;
    }
    if (entry.vertex_stride != 0)
    {
        bind_vertex_buffer(state);
    }
    command_list()->IASetPrimitiveTopology(to_d3d12_topology(entry.topology));
    return true;
}

void renderer::bind_vertex_buffer(const command_draw_state& state)
{
    resource::buffer& buffer{buffers_->at(state.vertex_buffer.buffer)};
    buffer.transition(command_list(), D3D12_RESOURCE_STATE_GENERIC_READ);

    const D3D12_VERTEX_BUFFER_VIEW view{buffer.resource->GetGPUVirtualAddress() + state.vertex_buffer.offset, static_cast<UINT>(state.vertex_buffer.size.value_or(buffer.size - state.vertex_buffer.offset)), state.vertex_buffer.stride};
    command_list()->IASetVertexBuffers(0, 1, &view);
}

bool renderer::render_draw(const command_draw_state& state, const draw_args& draw)
{
    if (!bind_draw(state))
    {
        return false;
    }
    command_list()->DrawInstanced(draw.vertex_count, draw.instance_count, draw.first_vertex, draw.first_instance);
    return true;
}

bool renderer::render_draw_indexed(const command_draw_state& state, const draw_indexed_args& draw)
{
    if (!bind_draw(state))
    {
        return false;
    }

    resource::buffer& indices{buffers_->at(state.index_buffer.buffer)};
    indices.transition(command_list(), D3D12_RESOURCE_STATE_GENERIC_READ);

    const D3D12_INDEX_BUFFER_VIEW index_view{indices.resource->GetGPUVirtualAddress() + state.index_buffer.offset, static_cast<UINT>(state.index_buffer.size.value_or(indices.size - state.index_buffer.offset)), to_index_format(state.index_buffer.format)};
    command_list()->IASetIndexBuffer(&index_view);
    command_list()->DrawIndexedInstanced(draw.index_count, draw.instance_count, draw.first_index, draw.vertex_offset, draw.first_instance);
    return true;
}
} // namespace nori::graphics::rendering
