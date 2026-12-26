#pragma once
#include <optional>
#include <span>
#include <vector>

#include "command_buffer.hpp"

namespace nori::graphics
{
std::optional<draw_operation> build_path_draw(std::span<const math::vec2> points, path_draw_command command, std::vector<path_edge>& edges);
} // namespace nori::graphics
