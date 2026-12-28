#pragma once
#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct ellipse_draw_desc
{
    math::vec2 center;
    math::vec2 radii;
    math::vec4 color;
    float outline_width;
};
} // namespace nori::graphics
