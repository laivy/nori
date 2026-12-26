#pragma once
#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct circle_draw_desc
{
    math::vec2 center;
    float radius;
    math::vec4 color;
    float outline_width;
};
} // namespace nori::graphics
