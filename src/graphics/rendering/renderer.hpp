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
struct render_pipeline;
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
        resource::texture_manager* textures;
        resource::pipeline_manager* pipelines;
        resource::buffer_manager* buffers;
        resource::sampler_manager* samplers;
        text::manager* texts;
    };

    explicit renderer(params args);
    ~renderer();

    renderer(const renderer&) = delete;
    renderer(renderer&&) = delete;
    renderer& operator=(const renderer&) = delete;
    renderer& operator=(renderer&&) = delete;

    std::optional<resource::render_target_info> make_render_target_info(const render_pass_desc& desc) const;

    void begin_render_pass(const render_pass_desc& desc, const resource::render_target_info& info);
    void end_render_pass();

    bool render(const render_pass_desc& desc, std::span<const command_buffer* const> buffers);
    bool compute(std::span<const compute_command_buffer* const> buffers);

    ID3D12GraphicsCommandList* command_list() const;

private:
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
        std::vector<binding_state> bindings;
        std::span<const std::byte> constants;
    };

    struct text_draw_state;

    struct render_pass_state
    {
        std::vector<render_target_desc> render_targets;
        std::optional<depth_stencil_desc> depth_stencil;
        resource::render_target_info target_info;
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
            render_pipeline_handle pipeline;
        };

        std::vector<pipeline_entry> pipelines;
        shader_handle vertex_shader;
        shader_handle pixel_shader;
        texture_handle white;
        sampler_handle sampler;
        std::unique_ptr<primitive_constants, primitive_constants_deleter> batch;
    };

    void bind_descriptor_heaps();

    void begin_render_targets(const render_pass_desc& desc);
    void end_render_targets(const render_pass_desc& desc);

    bool execute(const command_buffer& buffer);
    bool resolve_binding(const shader_binding& slot_desc, binding_state& binding, std::span<const std::byte> constants);
    bool bind_resources(std::span<const shader_binding> layout, std::span<binding_state> bindings, std::span<const std::byte> constants);
    bool bind_draw(command_draw_state& state, const resource::render_pipeline& entry);
    void bind_vertex_buffer(const command_draw_state& state);

    bool render_draw(command_draw_state& state, const draw_args& draw);
    bool render_draw_indexed(command_draw_state& state, const draw_indexed_args& draw);

    bool render_primitives(std::span<const draw_command>& commands, math::vec2 viewport_size, D3D12_GPU_VIRTUAL_ADDRESS edges);
    bool render_rectangles(std::span<const rect_draw_desc> rectangles, math::vec2 offset, math::vec4 tint);
    bool draw_primitives(const primitive_constants& batch, std::uint32_t count, primitive_binding binding, D3D12_GPU_VIRTUAL_ADDRESS edges);
    render_pipeline_handle primitive_pipeline();

    bool prepare_text_pipeline(const text_draw_command& desc, std::span<const std::byte> recorded_constants, bool use_effect, text_draw_state& state);
    bool render_text(const text_draw_command& desc, std::span<const std::byte> recorded_constants);

    descriptor_allocator* const descriptors_;
    command_queue* const queue_;
    resource::texture_manager* const textures_;
    resource::pipeline_manager* const pipelines_;
    resource::buffer_manager* const buffers_;
    resource::sampler_manager* const samplers_;
    text::manager* const texts_;
    std::optional<render_pass_state> active_pass_;

    primitive_resources primitives_;
};
} // namespace nori::graphics::rendering
