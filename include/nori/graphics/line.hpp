#pragma once
#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct line_draw_desc
{
    math::vec2 start;
    math::vec2 end;
    float width;
    math::vec4 color;
};
} // namespace nori::graphics
