#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/texture_manager.hpp"
#include "resource_states.hpp"
#include "text/manager.hpp"

namespace
{
struct text_constants
{
    nori::math::vec2 target_size;
    nori::math::vec2 offset;
    nori::math::vec4 color;
    nori::math::vec2 layout_size;
    std::uint32_t outline_pass;
    float padding;
};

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
    switch (format)
    {
    case nori::graphics::index_format::uint16:
    {
        return DXGI_FORMAT_R16_UINT;
    }
    case nori::graphics::index_format::uint32:
    {
        return DXGI_FORMAT_R32_UINT;
    }
    default:
        std::unreachable();
    }
}

constexpr bool is_glyph(const nori::graphics::text::textured_batch& batch)
{
    return batch.content == nori::graphics::text::textured_batch::content_type::glyph;
}

constexpr bool is_glyph(const nori::graphics::text::batch& entry)
{
    const auto batch{std::get_if<nori::graphics::text::textured_batch>(&entry)};
    return batch && is_glyph(*batch);
}

constexpr bool has_outline_batch(const nori::graphics::text::batch& entry)
{
    const auto batch{std::get_if<nori::graphics::text::textured_batch>(&entry)};
    return batch && batch->has_outline;
}

bool is_matching_binding(nori::graphics::shader_binding_type type, const nori::graphics::binding_command& binding)
{
    switch (type)
    {
    case nori::graphics::shader_binding_type::constant_buffer:
    {
        return std::holds_alternative<nori::graphics::constant_buffer_command>(binding) ||
            std::holds_alternative<nori::graphics::constants_command>(binding);
    }
    case nori::graphics::shader_binding_type::buffer_srv:
    case nori::graphics::shader_binding_type::buffer_uav:
    {
        return std::holds_alternative<nori::graphics::buffer_handle>(binding);
    }
    case nori::graphics::shader_binding_type::texture_srv:
    case nori::graphics::shader_binding_type::texture_uav:
    {
        return std::holds_alternative<nori::graphics::texture_handle>(binding);
    }
    case nori::graphics::shader_binding_type::sampler:
    {
        return std::holds_alternative<nori::graphics::sampler_handle>(binding);
    }
    default:
        std::unreachable();
    }
}

void set_root_binding(ID3D12GraphicsCommandList* command_list, std::uint32_t slot, const nori::graphics::shader_binding& slot_desc, D3D12_GPU_VIRTUAL_ADDRESS address, D3D12_GPU_DESCRIPTOR_HANDLE descriptor)
{
    if (slot_desc.visibility == nori::graphics::shader_stage::compute)
    {
        if (slot_desc.type == nori::graphics::shader_binding_type::constant_buffer)
        {
            command_list->SetComputeRootConstantBufferView(slot, address);
        }
        else
        {
            command_list->SetComputeRootDescriptorTable(slot, descriptor);
        }
    }
    else if (slot_desc.type == nori::graphics::shader_binding_type::constant_buffer)
    {
        command_list->SetGraphicsRootConstantBufferView(slot, address);
    }
    else
    {
        command_list->SetGraphicsRootDescriptorTable(slot, descriptor);
    }
}
} // namespace

namespace nori::graphics::rendering
{
struct renderer::text_draw_state
{
    std::array<binding_command, 4> bindings;
    command_draw_state draw;
    render_pipeline_handle default_pipeline;
    render_pipeline_handle effect_pipeline;
};

bool renderer::execute(const command_buffer& buffer)
{
    assert(active_pass_);

    D3D12_GPU_VIRTUAL_ADDRESS edges{};
    if (!buffer.edges.empty())
    {
        const auto view{buffers_->create_frame_upload_buffer(buffer_usage::constant, std::as_bytes(std::span{buffer.edges}))};
        if (!view)
        {
            return false;
        }
        edges = buffers_->at(view->buffer).resource->GetGPUVirtualAddress() + view->offset;
    }

    command_draw_state command_state{};
    std::optional<std::size_t> state_index;
    math::vec2 viewport_size{};
    std::span<const draw_command> commands{buffer.draws};
    while (!commands.empty())
    {
        const draw_command& command{commands.front()};
        const draw_state& state{buffer.states[command.state_index]};
        if (state_index != command.state_index)
        {
            command_list()->OMSetStencilRef(state.stencil_reference);
            D3D12_VIEWPORT vp{0.0f, 0.0f, active_pass_->target_info.size.x, active_pass_->target_info.size.y, 0.0f, 1.0f};
            if (state.view)
            {
                vp = D3D12_VIEWPORT{
                    state.view->position.x,
                    state.view->position.y,
                    state.view->size.x,
                    state.view->size.y,
                    state.view->depth_range.x,
                    state.view->depth_range.y
                };
            }
            command_list()->RSSetViewports(1, &vp);
            viewport_size = {vp.Width, vp.Height};

            const scissor_rect target{
                .width = static_cast<std::uint32_t>(active_pass_->target_info.size.x),
                .height = static_cast<std::uint32_t>(active_pass_->target_info.size.y)
            };
            const scissor_rect scissor{state.scissor ? intersect_scissors(target, *state.scissor) : target};
            const D3D12_RECT native_scissor{static_cast<LONG>(scissor.x), static_cast<LONG>(scissor.y), static_cast<LONG>(scissor.x + scissor.width), static_cast<LONG>(scissor.y + scissor.height)};
            command_list()->RSSetScissorRects(1, &native_scissor);

            command_state.pipeline = state.pipeline;
            command_state.vertex_buffer = state.vertex_buffer;
            command_state.index_buffer = state.index_buffer;
            command_state.constants = buffer.constants;
            command_state.bindings.clear();
            for (std::size_t i{0}; i < state.binding_count; ++i)
            {
                command_state.bindings.push_back({
                    .command = &buffer.bindings[state.binding_offset + i],
                    .dirty = true,
                });
            }
            state_index = command.state_index;
        }

        if (const auto draw{std::get_if<draw_args>(&command.operation)})
        {
            if (!render_draw(command_state, *draw))
            {
                return false;
            }
        }
        else if (const auto indexed{std::get_if<draw_indexed_args>(&command.operation)})
        {
            if (!render_draw_indexed(command_state, *indexed))
            {
                return false;
            }
        }
        else if (const auto text_draw{std::get_if<text_draw_command>(&command.operation)})
        {
            if (!render_text(*text_draw, buffer.constants))
            {
                return false;
            }
        }
        else
        {
            if (!render_primitives(commands, viewport_size, edges))
            {
                return false;
            }
            continue;
        }
        commands = commands.subspan(1);
    }
    return true;
}

bool renderer::resolve_binding(const shader_binding& slot_desc, binding_state& binding, std::span<const std::byte> constants)
{
    return std::visit([&]<typename T>(const T& value) -> bool
    {
        if constexpr (std::same_as<T, constants_command>)
        {
            const result<frame_upload_buffer_view> view{buffers_->create_frame_upload_buffer(buffer_usage::constant, constants.subspan(value.offset, value.size))};
            if (!view)
            {
                return false;
            }
            binding.address = buffers_->at(view->buffer).resource->GetGPUVirtualAddress() + view->offset;
            return true;
        }
        else if constexpr (std::same_as<T, constant_buffer_command>)
        {
            resource::buffer& buffer{buffers_->at(value.buffer)};
            if (buffer.access == buffer_access::gpu_only)
            {
                buffer.states.transition(command_list(), buffer.resource.Get(), D3D12_RESOURCE_STATE_GENERIC_READ);
            }
            binding.address = buffer.resource->GetGPUVirtualAddress() + value.offset;
            return true;
        }
        else if constexpr (std::same_as<T, buffer_handle>)
        {
            resource::buffer& buffer{buffers_->at(value)};
            const bool is_uav{slot_desc.type == shader_binding_type::buffer_uav};
            const unique_descriptor_handle& view{is_uav ? buffer.uav_handle : buffer.srv_handle};
            if (!view)
            {
                return false;
            }
            if (buffer.access == buffer_access::gpu_only)
            {
                buffer.states.transition(command_list(), buffer.resource.Get(), is_uav ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : D3D12_RESOURCE_STATE_GENERIC_READ);
            }
            binding.descriptor = view.get().gpu;
            return true;
        }
        else if constexpr (std::same_as<T, texture_handle>)
        {
            resource::texture& texture{textures_->at(value)};
            if (slot_desc.type == shader_binding_type::texture_uav)
            {
                if (!texture.uav_handle.gpu.ptr)
                {
                    return false;
                }
                texture.states.transition(command_list(), texture.resource.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, 0);
                binding.descriptor = texture.uav_handle.gpu;
                return true;
            }
            if (!texture.srv_handle.gpu.ptr)
            {
                return false;
            }
            texture.states.transition(command_list(), texture.resource.Get(), D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            binding.descriptor = binding.mip_level ? textures_->srv(value, *binding.mip_level) : textures_->srv(value);
            return true;
        }
        else if constexpr (std::same_as<T, sampler_handle>)
        {
            binding.descriptor = samplers_->descriptor(value);
            return true;
        }
        else
        {
            std::unreachable();
        }
    }, *binding.command);
}

bool renderer::bind_resources(std::span<const shader_binding> layout, std::span<binding_state> bindings, std::span<const std::byte> constants)
{
    if (bindings.size() < layout.size())
    {
        return false;
    }
    for (std::size_t slot{0}; slot < layout.size(); ++slot)
    {
        if (!is_matching_binding(layout[slot].type, *bindings[slot].command))
        {
            return false;
        }
    }

    for (std::uint32_t slot{0}; slot < layout.size(); ++slot)
    {
        binding_state& binding{bindings[slot]};
        const shader_binding& slot_desc{layout[slot]};
        if (binding.dirty || slot_desc.type == shader_binding_type::buffer_uav || slot_desc.type == shader_binding_type::texture_uav)
        {
            if (!resolve_binding(slot_desc, binding, constants))
            {
                return false;
            }
            binding.dirty = false;
        }
        set_root_binding(command_list(), slot, slot_desc, binding.address, binding.descriptor);
    }
    return true;
}

bool renderer::bind_draw(command_draw_state& state, const resource::render_pipeline& entry)
{
    if (active_pass_->target_info.signature != entry.targets)
    {
        return false;
    }
    pipelines_->bind(state.pipeline, command_list());
    return bind_resources(entry.bindings, state.bindings, state.constants);
}

void renderer::bind_vertex_buffer(const command_draw_state& state)
{
    resource::buffer& buffer{buffers_->at(state.vertex_buffer.buffer)};
    if (buffer.access == buffer_access::gpu_only)
    {
        buffer.states.transition(command_list(), buffer.resource.Get(), D3D12_RESOURCE_STATE_GENERIC_READ);
    }

    const D3D12_VERTEX_BUFFER_VIEW view{buffer.resource->GetGPUVirtualAddress() + state.vertex_buffer.offset, static_cast<UINT>(state.vertex_buffer.size.value_or(buffer.size - state.vertex_buffer.offset)), state.vertex_buffer.stride};
    command_list()->IASetVertexBuffers(0, 1, &view);
}

bool renderer::render_draw(command_draw_state& state, const draw_args& draw)
{
    const resource::render_pipeline& entry{pipelines_->at(state.pipeline)};
    if (!bind_draw(state, entry))
    {
        return false;
    }
    if (entry.vertex_stride != 0)
    {
        bind_vertex_buffer(state);
    }
    command_list()->IASetPrimitiveTopology(to_d3d12_topology(entry.topology));
    command_list()->DrawInstanced(draw.vertex_count, draw.instance_count, draw.first_vertex, draw.first_instance);
    return true;
}

bool renderer::render_draw_indexed(command_draw_state& state, const draw_indexed_args& draw)
{
    const resource::render_pipeline& entry{pipelines_->at(state.pipeline)};
    if (!bind_draw(state, entry))
    {
        return false;
    }

    resource::buffer& indices{buffers_->at(state.index_buffer.buffer)};
    if (indices.access == buffer_access::gpu_only)
    {
        indices.states.transition(command_list(), indices.resource.Get(), D3D12_RESOURCE_STATE_GENERIC_READ);
    }

    if (entry.vertex_stride != 0)
    {
        bind_vertex_buffer(state);
    }
    const D3D12_INDEX_BUFFER_VIEW index_view{indices.resource->GetGPUVirtualAddress() + state.index_buffer.offset, static_cast<UINT>(state.index_buffer.size.value_or(indices.size - state.index_buffer.offset)), to_index_format(state.index_buffer.format)};
    command_list()->IASetIndexBuffer(&index_view);
    command_list()->IASetPrimitiveTopology(to_d3d12_topology(entry.topology));
    command_list()->DrawIndexedInstanced(draw.index_count, draw.instance_count, draw.first_index, draw.vertex_offset, draw.first_instance);
    return true;
}

bool renderer::prepare_text_pipeline(const text_draw_command& desc, std::span<const std::byte> recorded_constants, bool use_effect, text_draw_state& state)
{
    render_pipeline_handle& pipeline{use_effect ? state.effect_pipeline : state.default_pipeline};
    if (!pipeline)
    {
        const resource::render_target_signature& target{active_pass_->target_info.signature};
        const std::optional<text::render_state> prepared{use_effect ? texts_->prepare_render_state(target, desc.vertex_shader, desc.pixel_shader) : texts_->prepare_render_state(target)};
        if (!prepared)
        {
            return false;
        }
        if (use_effect)
        {
            constexpr std::array<std::byte, 16> empty_constants{};
            const std::span<const std::byte> effect_bytes{desc.constants.size == 0 ? std::span<const std::byte>{empty_constants} : recorded_constants.subspan(desc.constants.offset, desc.constants.size)};
            const result<frame_upload_buffer_view> uploaded{buffers_->create_frame_upload_buffer(buffer_usage::constant, effect_bytes)};
            if (!uploaded)
            {
                return false;
            }
            state.bindings[3] = constant_buffer_command{uploaded->buffer, uploaded->offset};
            state.draw.bindings[3].dirty = true;
        }
        pipeline = prepared->pipeline;
        state.bindings[2] = prepared->sampler;
        state.draw.bindings[2].dirty = true;
    }
    state.draw.pipeline = pipeline;
    return true;
}

bool renderer::render_text(const text_draw_command& desc, std::span<const std::byte> recorded_constants)
{
    assert(active_pass_);

    const text::layout& layout{texts_->at(desc.layout)};

    if (layout.batches.empty())
    {
        return true;
    }

    text_constants constants{
        .target_size = active_pass_->target_info.size,
        .offset = desc.position,
        .color = desc.color,
        .layout_size = {layout.measured.width, layout.measured.height},
    };
    const std::span<const std::byte> constant_bytes{std::as_bytes(std::span{&constants, 1})};

    text_draw_state state{
        .bindings = {
            constants_command{.size = constant_bytes.size()},
            texture_handle{},
            sampler_handle{},
            std::monostate{},
        },
        .draw = {.vertex_buffer = vertex_buffer_command{layout.vertices, sizeof(text::vertex), 0}, .constants = constant_bytes}
    };
    state.draw.bindings.reserve(state.bindings.size());
    for (const auto& binding : state.bindings)
    {
        state.draw.bindings.push_back({.command = &binding, .dirty = true});
    }

    for (std::size_t first{0}; first < layout.batches.size();)
    {
        if (const auto batch{std::get_if<text::rect_batch>(&layout.batches[first])})
        {
            if (!render_rectangles(std::span{layout.rectangles}.subspan(batch->first_rect, batch->rect_count), desc.position, desc.color))
            {
                return false;
            }
            ++first;
            continue;
        }

        const bool glyphs{is_glyph(layout.batches[first])};
        const bool use_effect{glyphs && (desc.vertex_shader || desc.pixel_shader)};
        if (!prepare_text_pipeline(desc, recorded_constants, use_effect, state))
        {
            return false;
        }

        std::size_t last{first + 1};
        if (glyphs)
        {
            while (last < layout.batches.size() && is_glyph(layout.batches[last]))
            {
                ++last;
            }
        }
        const std::span<const text::batch> group{std::span{layout.batches}.subspan(first, last - first)};
        const bool has_outline{glyphs && std::ranges::any_of(group, has_outline_batch)};
        const std::size_t layer_count{has_outline ? 2uz : 1uz};
        for (std::size_t layer{layer_count}; layer > 0; --layer)
        {
            constants.outline_pass = static_cast<std::uint32_t>(layer - 1);
            state.draw.bindings[0].dirty = true;

            for (const auto& entry : group)
            {
                const auto& batch{std::get<text::textured_batch>(entry)};
                state.bindings[1] = batch.texture;
                state.draw.bindings[1].dirty = true;
                if (!render_draw(state.draw, {batch.vertex_count, 1, batch.first_vertex, 0}))
                {
                    return false;
                }
            }
        }
        first = last;
    }

    return true;
}
} // namespace nori::graphics::rendering
