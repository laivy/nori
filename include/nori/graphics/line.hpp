#pragma once
#include <span>

#include <nori/math/vector.hpp>

namespace nori::graphics
{
enum class line_cap
{
    butt,
    square,
    round
};

enum class line_join
{
    miter,
    bevel,
    round
};

struct line_draw_desc
{
    math::vec2 start;
    math::vec2 end;
    float width;
    math::vec4 color;
    line_cap cap;
};

struct polyline_draw_desc
{
    std::span<const math::vec2> points;
    float width;
    math::vec4 color;
    line_cap cap;
    line_join join;
};
} // namespace nori::graphics
