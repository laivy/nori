#pragma once
#include <span>

#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct triangle_draw_desc
{
    math::vec2 a;
    math::vec2 b;
    math::vec2 c;
    math::vec4 color;
    float outline_width;
};

struct polygon_draw_desc
{
    std::span<const math::vec2> points;
    math::vec4 color;
    float outline_width;
};
} // namespace nori::graphics
