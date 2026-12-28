#include <array>
#include <cassert>
#include <utility>

#include "path_geometry.hpp"
#include "render_encoder_internal.hpp"

namespace nori::graphics
{
void render_encoder::impl::begin_encode(command_buffer* target)
{
    buffer = target;
    state = {};
    bindings.clear();
    clips.clear();
    transforms.assign(1, math::mat3x2::identity);
    state_index = {};
    dirty = true;
}

command_buffer* render_encoder::impl::end_encode()
{
    assert(buffer);
    return std::exchange(buffer, nullptr);
}

void render_encoder::impl::draw(draw_operation operation)
{
    if (dirty || bindings.is_dirty())
    {
        state.bindings = bindings.record(buffer->bindings);
        state_index = buffer->states.size();
        draw_state& recorded{buffer->states.emplace_back(state)};
        if (!clips.empty())
        {
            recorded.scissor = state.scissor ? intersect_scissors(*state.scissor, clips.back()) : clips.back();
        }
        dirty = false;
    }
    buffer->draws.push_back({state_index, transforms.back(), std::move(operation)});
}

void render_encoder::impl::draw_path(std::span<const math::vec2> points, path_draw_command command)
{
    if (std::optional<draw_operation> operation{build_path_draw(points, command, buffer->edges)})
    {
        draw(std::move(*operation));
    }
}

render_encoder::~render_encoder() = default;

void render_encoder::set_pipeline(render_pipeline_handle pipeline)
{
    impl_->state.pipeline = pipeline;
    impl_->dirty = true;
}

void render_encoder::set_stencil_reference(std::uint8_t reference)
{
    impl_->state.stencil_reference = reference;
    impl_->dirty = true;
}

void render_encoder::set_vertex_buffer(buffer_handle buffer, std::uint32_t stride, std::uint64_t offset)
{
    impl_->state.vertex_buffer = vertex_buffer_command{buffer, stride, offset, std::nullopt};
    impl_->dirty = true;
}

void render_encoder::set_vertex_buffer(frame_upload_buffer_view buffer, std::uint32_t stride)
{
    impl_->state.vertex_buffer = vertex_buffer_command{buffer.buffer, stride, buffer.offset, buffer.size};
    impl_->dirty = true;
}

void render_encoder::set_index_buffer(buffer_handle buffer, index_format format, std::uint64_t offset)
{
    impl_->state.index_buffer = index_buffer_command{buffer, format, offset, std::nullopt};
    impl_->dirty = true;
}

void render_encoder::set_index_buffer(frame_upload_buffer_view buffer, index_format format)
{
    impl_->state.index_buffer = index_buffer_command{buffer.buffer, format, buffer.offset, buffer.size};
    impl_->dirty = true;
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    impl_->bindings.set(binding_index, constant_buffer_command{buffer, offset});
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer)
{
    impl_->bindings.set(binding_index, constant_buffer_command{buffer.buffer, buffer.offset});
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    impl_->bindings.set(binding_index, append_constants(impl_->buffer->constants, data));
}

void render_encoder::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    impl_->bindings.set(binding_index, buffer);
}

void render_encoder::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    impl_->bindings.set(binding_index, texture);
}

void render_encoder::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    impl_->bindings.set(binding_index, sampler);
}

void render_encoder::set_viewport(viewport view)
{
    impl_->state.view = view;
    impl_->dirty = true;
}

void render_encoder::set_scissor_rect(scissor_rect scissor)
{
    impl_->state.scissor = scissor;
    impl_->dirty = true;
}

void render_encoder::push_clip_rect(scissor_rect clip)
{
    impl_->clips.push_back(impl_->clips.empty() ? clip : intersect_scissors(impl_->clips.back(), clip));
    impl_->dirty = true;
}

void render_encoder::pop_clip_rect()
{
    impl_->clips.pop_back();
    impl_->dirty = true;
}

void render_encoder::push_transform(const math::mat3x2& matrix)
{
    impl_->transforms.push_back(matrix * impl_->transforms.back());
}

void render_encoder::pop_transform()
{
    impl_->transforms.pop_back();
}

void render_encoder::draw(std::uint32_t vertex_count, std::uint32_t first_vertex)
{
    impl_->draw(draw_args{vertex_count, 1, first_vertex, 0});
}

void render_encoder::draw_instanced(std::uint32_t vertex_count, std::uint32_t instance_count, std::uint32_t first_vertex, std::uint32_t first_instance)
{
    impl_->draw(draw_args{vertex_count, instance_count, first_vertex, first_instance});
}

void render_encoder::draw_indexed(std::uint32_t index_count, std::uint32_t first_index, std::int32_t vertex_offset)
{
    impl_->draw(draw_indexed_args{index_count, 1, first_index, vertex_offset, 0});
}

void render_encoder::draw_indexed_instanced(std::uint32_t index_count, std::uint32_t instance_count, std::uint32_t first_index, std::int32_t vertex_offset, std::uint32_t first_instance)
{
    impl_->draw(draw_indexed_args{index_count, instance_count, first_index, vertex_offset, first_instance});
}

void render_encoder::draw_line(line_draw_desc desc)
{
    impl_->draw(desc);
}

void render_encoder::draw_polyline(polyline_draw_desc desc)
{
    if (desc.width > 0.0f)
    {
        impl_->draw_path(desc.points, {.radius = desc.width * 0.5f, .cap = desc.cap, .join = desc.join, .color = desc.color});
    }
}

void render_encoder::draw_triangle(triangle_draw_desc desc)
{
    const std::array points{desc.a, desc.b, desc.c};
    draw_polygon({points, desc.color, desc.outline_width});
}

void render_encoder::draw_polygon(polygon_draw_desc desc)
{
    impl_->draw_path(desc.points, {.closed = true, .outline_width = desc.outline_width, .color = desc.color});
}

void render_encoder::draw_rect(rect_draw_desc desc)
{
    draw_rounded_rect({desc.position, desc.size, 0.0f, desc.color, desc.outline_width});
}

void render_encoder::draw_rounded_rect(rounded_rect_draw_desc desc)
{
    impl_->draw(desc);
}

void render_encoder::draw_circle(circle_draw_desc desc)
{
    draw_ellipse({desc.center, {desc.radius, desc.radius}, desc.color, desc.outline_width});
}

void render_encoder::draw_ellipse(ellipse_draw_desc desc)
{
    impl_->draw(desc);
}

void render_encoder::draw_texture(texture_draw_desc desc)
{
    impl_->draw(desc);
}

void render_encoder::draw_text(text::draw_desc desc)
{
    text_draw_command command{desc.layout, desc.position, desc.color};
    if (desc.glyph_effect)
    {
        command.vertex_shader = desc.glyph_effect->vertex_shader;
        command.pixel_shader = desc.glyph_effect->pixel_shader;
        command.constants = append_constants(impl_->buffer->constants, desc.glyph_effect->constants);
    }
    impl_->draw(command);
}

render_encoder::render_encoder() :
    impl_{std::make_unique<impl>()}
{
}
} // namespace nori::graphics
