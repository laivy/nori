#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <directx/d3d12.h>

#include <nori/graphics/render_pass.hpp>

#include "command_buffer.hpp"
#include "resource/render_target_info.hpp"
#include "resource/render_target_signature.hpp"

namespace nori::graphics
{
class command_queue;
class descriptor_allocator;
} // namespace nori::graphics

namespace nori::graphics::resource
{
class buffer_manager;
class pipeline_manager;
class sampler_manager;
class texture_manager;
} // namespace nori::graphics::resource

namespace nori::graphics::text
{
class manager;
} // namespace nori::graphics::text

namespace nori::graphics::rendering
{
class renderer
{
public:
    struct params
    {
        descriptor_allocator* descriptors;
        command_queue* queue;
        resource::buffer_manager* buffers;
        resource::texture_manager* textures;
        resource::sampler_manager* samplers;
        resource::pipeline_manager* pipelines;
        text::manager* texts;
    };

    explicit renderer(params args);

    renderer(const renderer&) = delete;
    renderer(renderer&&) = delete;
    renderer& operator=(const renderer&) = delete;
    renderer& operator=(renderer&&) = delete;

    std::optional<resource::render_target_info> make_render_target_info(const render_pass_desc& desc) const;

    void begin_render_pass(render_pass_targets targets, resource::render_target_info info);
    void end_render_pass();

    bool render(render_pass_targets targets, std::span<const command_buffer* const> buffers);
    bool compute(std::span<const compute_command_buffer* const> buffers);

    ID3D12GraphicsCommandList* command_list() const;

private:
    struct render_pass_state
    {
        render_pass_targets targets;
        resource::render_target_info target_info;
    };

    struct binding_state
    {
        const binding_command* command;
        D3D12_GPU_VIRTUAL_ADDRESS address;
        D3D12_GPU_DESCRIPTOR_HANDLE descriptor;
        std::optional<std::uint16_t> mip_level;
        bool dirty;
    };

    struct command_draw_state
    {
        render_pipeline_handle pipeline;
        vertex_buffer_command vertex_buffer;
        index_buffer_command index_buffer;
        std::span<binding_state> bindings;
        std::span<const std::byte> constants;
    };

    struct primitive_constants;

    struct primitive_constants_deleter
    {
        void operator()(primitive_constants* ptr) const;
    };

    struct primitive_binding;

    struct primitive_resources
    {
        struct pipeline_entry
        {
            resource::render_target_signature signature;
            unique_render_pipeline_handle pipeline;
        };

        unique_shader_handle vertex_shader;
        unique_shader_handle pixel_shader;
        unique_texture_handle white;
        unique_sampler_handle sampler;
        std::vector<pipeline_entry> pipelines;
        std::unique_ptr<primitive_constants, primitive_constants_deleter> batch;
    };

    struct text_draw_state;

    void bind_descriptor_heaps();

    void begin_render_targets(const render_pass_desc& desc);
    void end_render_targets(const render_pass_desc& desc);

    bool execute(const command_buffer& buffer);

    static void reset_bindings(std::vector<binding_state>& bindings, std::span<const binding_command> commands);
    bool resolve_binding(const shader_binding& slot_desc, binding_state& binding, std::span<const std::byte> constants);
    bool bind_resources(std::span<const shader_binding> layout, std::span<binding_state> bindings, std::span<const std::byte> constants);

    bool bind_draw(const command_draw_state& state);
    void bind_vertex_buffer(const command_draw_state& state);

    bool render_draw(const command_draw_state& state, const draw_args& draw);
    bool render_draw_indexed(const command_draw_state& state, const draw_indexed_args& draw);

    primitive_constants& prepare_primitive_batch();
    bool render_primitives(std::span<const draw_command>& commands, math::vec2 viewport_size, D3D12_GPU_VIRTUAL_ADDRESS edges);
    bool render_rectangles(std::span<const rect_draw_desc> rectangles, math::vec2 offset, math::vec4 tint);
    bool draw_primitives(const primitive_constants& batch, std::uint32_t count, primitive_binding binding, D3D12_GPU_VIRTUAL_ADDRESS edges);
    render_pipeline_handle primitive_pipeline();

    bool prepare_text_pipeline(const text_draw_command& desc, std::span<const std::byte> recorded_constants, bool use_effect, text_draw_state& state);
    bool render_text(const text_draw_command& desc, std::span<const std::byte> recorded_constants);

    descriptor_allocator* const descriptors_;
    command_queue* const queue_;
    resource::buffer_manager* const buffers_;
    resource::texture_manager* const textures_;
    resource::sampler_manager* const samplers_;
    resource::pipeline_manager* const pipelines_;
    text::manager* const texts_;

    std::optional<render_pass_state> active_pass_;
    primitive_resources primitives_;
};
} // namespace nori::graphics::rendering
