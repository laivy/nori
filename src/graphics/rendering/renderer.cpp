#include <array>
#include <cassert>

#include "command_queue.hpp"
#include "descriptor_allocator.hpp"
#include "rendering/renderer.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/texture_manager.hpp"

namespace
{
void set_render_area(ID3D12GraphicsCommandList* command_list, nori::math::vec2 size)
{
    const D3D12_VIEWPORT native_viewport{0.0f, 0.0f, size.x, size.y, 0.0f, 1.0f};
    const D3D12_RECT scissor{0, 0, static_cast<LONG>(size.x), static_cast<LONG>(size.y)};
    command_list->RSSetViewports(1, &native_viewport);
    command_list->RSSetScissorRects(1, &scissor);
}
} // namespace

namespace nori::graphics::rendering
{
renderer::renderer(params args) :
    descriptors_{args.descriptors},
    queue_{args.queue},
    textures_{args.textures},
    pipelines_{args.pipelines},
    buffers_{args.buffers},
    samplers_{args.samplers},
    texts_{args.texts},
    primitives_{}
{
}

renderer::~renderer()
{
    if (primitives_.white)
    {
        textures_->destroy(primitives_.white);
    }
    if (primitives_.sampler)
    {
        samplers_->destroy(primitives_.sampler);
    }
    for (const auto& entry : primitives_.pipelines)
    {
        pipelines_->destroy(entry.pipeline);
    }
    if (primitives_.vertex_shader)
    {
        pipelines_->destroy(primitives_.vertex_shader);
    }
    if (primitives_.pixel_shader)
    {
        pipelines_->destroy(primitives_.pixel_shader);
    }
}

void renderer::begin_render_pass(const render_pass_desc& desc, const resource::render_target_info& info)
{
    assert(!active_pass_);

    bind_descriptor_heaps();
    begin_render_targets(desc);
    set_render_area(command_list(), info.size);
    active_pass_.emplace(render_pass_state{
        {desc.render_targets.begin(), desc.render_targets.end()},
        desc.depth_stencil,
        info
    });
}

void renderer::end_render_pass()
{
    assert(active_pass_);

    end_render_targets({active_pass_->render_targets, active_pass_->depth_stencil});
    active_pass_.reset();
}

bool renderer::render(const render_pass_desc& desc, std::span<const command_buffer* const> buffers)
{
    const std::optional<resource::render_target_info> info{make_render_target_info(desc)};
    if (!info)
    {
        return false;
    }
    begin_render_pass(desc, *info);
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
            if (!previous || previous->pipeline != dispatch.pipeline || previous->binding_offset != dispatch.binding_offset || previous->binding_count != dispatch.binding_count)
            {
                pipelines_->bind(dispatch.pipeline, command_list());
                bindings.clear();
                for (const auto& binding : std::span{buffer->bindings}.subspan(dispatch.binding_offset, dispatch.binding_count))
                {
                    bindings.push_back({.command = &binding, .dirty = true});
                }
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
} // namespace nori::graphics::rendering
