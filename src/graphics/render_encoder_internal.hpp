#pragma once
#include <vector>

#include <nori/graphics/render_encoder.hpp>

#include "command_buffer.hpp"

namespace nori::graphics
{
class render_encoder::impl
{
public:
    void begin_encode(command_buffer* target);
    command_buffer* end_encode();

    void draw(draw_operation operation);
    void draw_path(std::span<const math::vec2> points, path_draw_command command);

    command_buffer* buffer;
    draw_state state;
    binding_recorder bindings;
    std::vector<scissor_rect> clips;
    std::vector<math::mat3x2> transforms;
    std::size_t state_index;
    bool dirty;
};
} // namespace nori::graphics
