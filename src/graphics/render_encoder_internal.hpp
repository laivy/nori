#pragma once
#include <vector>

#include <nori/graphics/render_encoder.hpp>

#include "command_buffer.hpp"

namespace nori::graphics
{
class render_encoder::impl
{
public:
    impl();

    void begin_encode(command_buffer* buffer);
    command_buffer* end_encode();

    void set_pipeline(render_pipeline_handle pipeline);
    void set_stencil_reference(std::uint8_t reference);
    void set_vertex_buffer(buffer_handle buffer, std::uint32_t stride, std::uint64_t offset, std::optional<std::uint64_t> size = std::nullopt);
    void set_index_buffer(buffer_handle buffer, index_format format, std::uint64_t offset, std::optional<std::uint64_t> size = std::nullopt);
    void set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset);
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

    void draw(draw_operation operation);
    void draw_path(std::span<const math::vec2> points, path_draw_command command);
    void draw_text(text::draw_desc desc);

private:
    void set_binding(std::uint32_t binding_index, binding_command binding);

    command_buffer* buffer_;
    draw_state state_;
    std::vector<binding_command> bindings_;
    std::vector<scissor_rect> clips_;
    std::vector<math::mat3x2> transforms_;
    std::size_t state_index_;
    bool dirty_;
};
} // namespace nori::graphics
