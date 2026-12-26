#include <array>
#include <cassert>
#include <utility>

#include "path_geometry.hpp"
#include "render_encoder_internal.hpp"

namespace nori::graphics
{
render_encoder::impl::impl() :
    buffer_{},
    state_{},
    state_index_{},
    dirty_{true}
{
}

void render_encoder::impl::begin_encode(command_buffer* buffer)
{
    buffer_ = buffer;
    state_ = {};
    bindings_.clear();
    clips_.clear();
    transforms_.assign(1, math::mat3x2::identity);
    state_index_ = {};
    dirty_ = true;
}

command_buffer* render_encoder::impl::end_encode()
{
    assert(buffer_);
    return std::exchange(buffer_, nullptr);
}

void render_encoder::impl::set_pipeline(render_pipeline_handle pipeline)
{
    state_.pipeline = pipeline;
    dirty_ = true;
}

void render_encoder::impl::set_stencil_reference(std::uint8_t reference)
{
    state_.stencil_reference = reference;
    dirty_ = true;
}

void render_encoder::impl::set_vertex_buffer(buffer_handle buffer, std::uint32_t stride, std::uint64_t offset, std::optional<std::uint64_t> size)
{
    state_.vertex_buffer = vertex_buffer_command{buffer, stride, offset, size};
    dirty_ = true;
}

void render_encoder::impl::set_index_buffer(buffer_handle buffer, index_format format, std::uint64_t offset, std::optional<std::uint64_t> size)
{
    state_.index_buffer = index_buffer_command{buffer, format, offset, size};
    dirty_ = true;
}

void render_encoder::impl::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    set_binding(binding_index, constant_buffer_command{buffer, offset});
}

void render_encoder::impl::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    set_binding(binding_index, append_constants(buffer_->constants, data));
}

void render_encoder::impl::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    set_binding(binding_index, buffer);
}

void render_encoder::impl::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    set_binding(binding_index, texture);
}

void render_encoder::impl::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    set_binding(binding_index, sampler);
}

void render_encoder::impl::set_viewport(viewport view)
{
    state_.view = view;
    dirty_ = true;
}

void render_encoder::impl::set_scissor_rect(scissor_rect scissor)
{
    state_.scissor = scissor;
    dirty_ = true;
}

void render_encoder::impl::push_clip_rect(scissor_rect clip)
{
    clips_.push_back(clips_.empty() ? clip : intersect_scissors(clips_.back(), clip));
    dirty_ = true;
}

void render_encoder::impl::pop_clip_rect()
{
    clips_.pop_back();
    dirty_ = true;
}

void render_encoder::impl::push_transform(const math::mat3x2& matrix)
{
    transforms_.push_back(matrix * transforms_.back());
}

void render_encoder::impl::pop_transform()
{
    transforms_.pop_back();
}

void render_encoder::impl::draw(draw_operation operation)
{
    if (dirty_)
    {
        state_.binding_offset = buffer_->bindings.size();
        state_.binding_count = bindings_.size();
        buffer_->bindings.append_range(bindings_);
        state_index_ = buffer_->states.size();
        draw_state& recorded{buffer_->states.emplace_back(state_)};
        if (!clips_.empty())
        {
            recorded.scissor = state_.scissor ? intersect_scissors(*state_.scissor, clips_.back()) : clips_.back();
        }
        dirty_ = false;
    }
    buffer_->draws.push_back({state_index_, transforms_.back(), std::move(operation)});
}

void render_encoder::impl::draw_path(std::span<const math::vec2> points, path_draw_command command)
{
    if (std::optional<draw_operation> operation{build_path_draw(points, command, buffer_->edges)})
    {
        draw(std::move(*operation));
    }
}

void render_encoder::impl::draw_text(text::draw_desc desc)
{
    text_draw_command command{desc.layout, desc.position, desc.color};
    if (desc.glyph_effect)
    {
        command.vertex_shader = desc.glyph_effect->vertex_shader;
        command.pixel_shader = desc.glyph_effect->pixel_shader;
        command.constants = append_constants(buffer_->constants, desc.glyph_effect->constants);
    }
    draw(command);
}

void render_encoder::impl::set_binding(std::uint32_t binding_index, binding_command binding)
{
    assign_binding(bindings_, binding_index, std::move(binding));
    dirty_ = true;
}

render_encoder::~render_encoder() = default;

void render_encoder::set_pipeline(render_pipeline_handle pipeline)
{
    impl_->set_pipeline(pipeline);
}

void render_encoder::set_stencil_reference(std::uint8_t reference)
{
    impl_->set_stencil_reference(reference);
}

void render_encoder::set_vertex_buffer(buffer_handle buffer, std::uint32_t stride, std::uint64_t offset)
{
    impl_->set_vertex_buffer(buffer, stride, offset);
}

void render_encoder::set_vertex_buffer(frame_upload_buffer_view buffer, std::uint32_t stride)
{
    impl_->set_vertex_buffer(buffer.buffer, stride, buffer.offset, buffer.size);
}

void render_encoder::set_index_buffer(buffer_handle buffer, index_format format, std::uint64_t offset)
{
    impl_->set_index_buffer(buffer, format, offset);
}

void render_encoder::set_index_buffer(frame_upload_buffer_view buffer, index_format format)
{
    impl_->set_index_buffer(buffer.buffer, format, buffer.offset, buffer.size);
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    impl_->set_constant_buffer(binding_index, buffer, offset);
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer)
{
    impl_->set_constant_buffer(binding_index, buffer.buffer, buffer.offset);
}

void render_encoder::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    impl_->set_constant_buffer(binding_index, data);
}

void render_encoder::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    impl_->set_buffer(binding_index, buffer);
}

void render_encoder::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    impl_->set_texture(binding_index, texture);
}

void render_encoder::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    impl_->set_sampler(binding_index, sampler);
}

void render_encoder::set_viewport(viewport view)
{
    impl_->set_viewport(view);
}

void render_encoder::set_scissor_rect(scissor_rect scissor)
{
    impl_->set_scissor_rect(scissor);
}

void render_encoder::push_clip_rect(scissor_rect clip)
{
    impl_->push_clip_rect(clip);
}

void render_encoder::pop_clip_rect()
{
    impl_->pop_clip_rect();
}

void render_encoder::push_transform(const math::mat3x2& matrix)
{
    impl_->push_transform(matrix);
}

void render_encoder::pop_transform()
{
    impl_->pop_transform();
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
    impl_->draw_text(desc);
}

render_encoder::render_encoder() :
    impl_{std::make_unique<impl>()}
{
}
} // namespace nori::graphics
