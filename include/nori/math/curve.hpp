#pragma once
#include <nori/math/vector.hpp>

namespace nori::math
{
constexpr vec2 bezier(vec2 start, vec2 control, vec2 end, float t)
{
    return lerp(lerp(start, control, t), lerp(control, end, t), t);
}

constexpr vec3 bezier(vec3 start, vec3 control, vec3 end, float t)
{
    return lerp(lerp(start, control, t), lerp(control, end, t), t);
}

constexpr vec2 bezier(vec2 start, vec2 control0, vec2 control1, vec2 end, float t)
{
    return bezier(lerp(start, control0, t), lerp(control0, control1, t), lerp(control1, end, t), t);
}

constexpr vec3 bezier(vec3 start, vec3 control0, vec3 control1, vec3 end, float t)
{
    return bezier(lerp(start, control0, t), lerp(control0, control1, t), lerp(control1, end, t), t);
}

constexpr vec2 hermite(vec2 start, vec2 tangent0, vec2 end, vec2 tangent1, float t)
{
    const float weight{t * t * (3.0f - 2.0f * t)};
    return lerp(start, end, weight) + lerp(tangent0, -tangent1, t) * (t * (1.0f - t));
}

constexpr vec3 hermite(vec3 start, vec3 tangent0, vec3 end, vec3 tangent1, float t)
{
    const float weight{t * t * (3.0f - 2.0f * t)};
    return lerp(start, end, weight) + lerp(tangent0, -tangent1, t) * (t * (1.0f - t));
}

constexpr vec2 catmull_rom(vec2 previous, vec2 start, vec2 end, vec2 next, float t)
{
    return hermite(start, end * 0.5f - previous * 0.5f, end, next * 0.5f - start * 0.5f, t);
}

constexpr vec3 catmull_rom(vec3 previous, vec3 start, vec3 end, vec3 next, float t)
{
    return hermite(start, end * 0.5f - previous * 0.5f, end, next * 0.5f - start * 0.5f, t);
}
} // namespace nori::math
