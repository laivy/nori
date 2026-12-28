#include <array>
#include <cassert>
#include <utility>

#include "command_queue.hpp"
#include "descriptor_allocator.hpp"
#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/texture_manager.hpp"

namespace
{
void set_render_area(ID3D12GraphicsCommandList* command_list, nori::math::vec2 size)
{
    const D3D12_VIEWPORT viewport{0.0f, 0.0f, size.x, size.y, 0.0f, 1.0f};
    const D3D12_RECT scissor{0, 0, static_cast<LONG>(size.x), static_cast<LONG>(size.y)};
    command_list->RSSetViewports(1, &viewport);
    command_list->RSSetScissorRects(1, &scissor);
}
} // namespace

namespace nori::graphics::rendering
{
renderer::renderer(params args) :
    descriptors_{args.descriptors},
    queue_{args.queue},
    buffers_{args.buffers},
    textures_{args.textures},
    samplers_{args.samplers},
    pipelines_{args.pipelines},
    texts_{args.texts},
    primitives_{}
{
}

void renderer::begin_render_pass(render_pass_targets targets, resource::render_target_info info)
{
    assert(!active_pass_);

    bind_descriptor_heaps();
    begin_render_targets(targets.desc());
    set_render_area(command_list(), info.size);
    active_pass_.emplace(render_pass_state{std::move(targets), std::move(info)});
}

void renderer::end_render_pass()
{
    assert(active_pass_);

    end_render_targets(active_pass_->targets.desc());
    active_pass_.reset();
}

bool renderer::render(render_pass_targets targets, std::span<const command_buffer* const> buffers)
{
    std::optional<resource::render_target_info> info{make_render_target_info(targets.desc())};
    if (!info)
    {
        return false;
    }
    begin_render_pass(std::move(targets), std::move(*info));
    for (const auto buffer : buffers)
    {
        if (!execute(*buffer))
        {
            end_render_pass();
            return false;
        }
    }
    end_render_pass();
    return true;
}

bool renderer::compute(std::span<const compute_command_buffer* const> buffers)
{
    assert(!active_pass_);
    bind_descriptor_heaps();
    std::vector<binding_state> bindings;
    for (const auto buffer : buffers)
    {
        const dispatch_command* previous{};
        for (const auto& dispatch : buffer->dispatches)
        {
            const resource::compute_pipeline& entry{pipelines_->at(dispatch.pipeline)};
            if (!previous || previous->pipeline != dispatch.pipeline || previous->bindings != dispatch.bindings)
            {
                command_list()->SetComputeRootSignature(entry.root_signature.Get());
                command_list()->SetPipelineState(entry.pipeline_state.Get());
                reset_bindings(bindings, std::span{buffer->bindings}.subspan(dispatch.bindings.offset, dispatch.bindings.count));
            }
            if (!bind_resources(entry.bindings, bindings, buffer->constants))
            {
                return false;
            }
            command_list()->Dispatch(dispatch.x, dispatch.y, dispatch.z);
            previous = &dispatch;
        }
    }
    return true;
}

ID3D12GraphicsCommandList* renderer::command_list() const
{
    return queue_->recording_list();
}

void renderer::bind_descriptor_heaps()
{
    const std::array<ID3D12DescriptorHeap*, 2> descriptor_heaps{
        descriptors_->heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV),
        descriptors_->heap(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)
    };
    command_list()->SetDescriptorHeaps(static_cast<UINT>(descriptor_heaps.size()), descriptor_heaps.data());
}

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

    std::optional<std::size_t> state_index;
    math::vec2 viewport_size{};
    std::vector<binding_state> bindings;
    command_draw_state command_state{};
    std::span<const draw_command> commands{buffer.draws};
    while (!commands.empty())
    {
        const draw_command& command{commands.front()};
        const draw_state& state{buffer.states[command.state_index]};
        if (state_index != command.state_index)
        {
            command_list()->OMSetStencilRef(state.stencil_reference);
            D3D12_VIEWPORT d3d12_viewport{0.0f, 0.0f, active_pass_->target_info.size.x, active_pass_->target_info.size.y, 0.0f, 1.0f};
            if (state.view)
            {
                d3d12_viewport = D3D12_VIEWPORT{
                    state.view->position.x,
                    state.view->position.y,
                    state.view->size.x,
                    state.view->size.y,
                    state.view->depth_range.x,
                    state.view->depth_range.y
                };
            }
            command_list()->RSSetViewports(1, &d3d12_viewport);
            viewport_size = {d3d12_viewport.Width, d3d12_viewport.Height};

            const scissor_rect target{
                .width = static_cast<std::uint32_t>(active_pass_->target_info.size.x),
                .height = static_cast<std::uint32_t>(active_pass_->target_info.size.y)
            };
            const scissor_rect scissor{state.scissor ? intersect_scissors(target, *state.scissor) : target};
            const D3D12_RECT d3d12_scissor{static_cast<LONG>(scissor.x), static_cast<LONG>(scissor.y), static_cast<LONG>(scissor.x + scissor.width), static_cast<LONG>(scissor.y + scissor.height)};
            command_list()->RSSetScissorRects(1, &d3d12_scissor);

            if (!state_index || command_state.pipeline != state.pipeline || buffer.states[*state_index].bindings != state.bindings)
            {
                reset_bindings(bindings, std::span{buffer.bindings}.subspan(state.bindings.offset, state.bindings.count));
            }
            command_state = command_draw_state{
                .pipeline = state.pipeline,
                .vertex_buffer = state.vertex_buffer,
                .index_buffer = state.index_buffer,
                .bindings = bindings,
                .constants = buffer.constants
            };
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
} // namespace nori::graphics::rendering
