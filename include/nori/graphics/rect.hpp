#pragma once
#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct rect_draw_desc
{
    math::vec2 position;
    math::vec2 size;
    math::vec4 color;
};
} // namespace nori::graphics
