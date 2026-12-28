#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <nori/graphics/buffer.hpp>
#include <nori/graphics/circle.hpp>
#include <nori/graphics/ellipse.hpp>
#include <nori/graphics/line.hpp>
#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/polygon.hpp>
#include <nori/graphics/rect.hpp>
#include <nori/graphics/sampler.hpp>
#include <nori/graphics/text.hpp>
#include <nori/graphics/texture.hpp>
#include <nori/graphics/viewport.hpp>
#include <nori/math/matrix.hpp>
#include <nori/math/vector.hpp>

namespace nori::graphics
{
enum class index_format
{
    uint16,
    uint32
};

struct scissor_rect
{
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t width;
    std::uint32_t height;
};

class render_encoder
{
    friend class command_manager;

public:
    ~render_encoder();

    render_encoder(const render_encoder&) = delete;
    render_encoder(render_encoder&&) = delete;
    render_encoder& operator=(const render_encoder&) = delete;
    render_encoder& operator=(render_encoder&&) = delete;

    void set_pipeline(render_pipeline_handle pipeline);
    void set_stencil_reference(std::uint8_t reference);

    void set_vertex_buffer(buffer_handle buffer, std::uint32_t stride, std::uint64_t offset = 0);
    void set_vertex_buffer(frame_upload_buffer_view buffer, std::uint32_t stride);
    void set_index_buffer(buffer_handle buffer, index_format format, std::uint64_t offset = 0);
    void set_index_buffer(frame_upload_buffer_view buffer, index_format format);

    void set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset = 0);
    void set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer);
    void set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data);
    void set_buffer(std::uint32_t binding_index, buffer_handle buffer);
    void set_texture(std::uint32_t binding_index, texture_handle texture);
    void set_sampler(std::uint32_t binding_index, sampler_handle sampler);

    void set_viewport(viewport view);
    void set_scissor_rect(scissor_rect scissor);

    void push_clip_rect(scissor_rect clip);
    void pop_clip_rect();

    void push_transform(const math::mat3x2& matrix);
    void pop_transform();

    void draw(std::uint32_t vertex_count, std::uint32_t first_vertex = 0);
    void draw_instanced(std::uint32_t vertex_count, std::uint32_t instance_count, std::uint32_t first_vertex = 0, std::uint32_t first_instance = 0);
    void draw_indexed(std::uint32_t index_count, std::uint32_t first_index = 0, std::int32_t vertex_offset = 0);
    void draw_indexed_instanced(std::uint32_t index_count, std::uint32_t instance_count, std::uint32_t first_index = 0, std::int32_t vertex_offset = 0, std::uint32_t first_instance = 0);

    void draw_line(line_draw_desc desc);
    void draw_polyline(polyline_draw_desc desc);
    void draw_triangle(triangle_draw_desc desc);
    void draw_polygon(polygon_draw_desc desc);
    void draw_rect(rect_draw_desc desc);
    void draw_rounded_rect(rounded_rect_draw_desc desc);
    void draw_circle(circle_draw_desc desc);
    void draw_ellipse(ellipse_draw_desc desc);

    void draw_texture(texture_draw_desc desc);
    void draw_text(text::draw_desc desc);

private:
    class impl;

    render_encoder();

    std::unique_ptr<impl> impl_;
};
} // namespace nori::graphics
