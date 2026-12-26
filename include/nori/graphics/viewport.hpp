#pragma once
#include <nori/math/matrix.hpp>
#include <nori/math/vector.hpp>

namespace nori::graphics
{
struct viewport
{
    constexpr bool operator==(const viewport&) const = default;

    math::vec2 position;
    math::vec2 size;
    math::vec2 depth_range;
};

constexpr math::vec3 project(math::vec3 point, const math::mat4& view_projection, const viewport& view)
{
    const math::vec3 ndc{math::project(point, view_projection)};
    return math::vec3{
        view.position.x + (1.0f + ndc.x) * 0.5f * view.size.x,
        view.position.y + (1.0f - ndc.y) * 0.5f * view.size.y,
        view.depth_range.x + ndc.z * (view.depth_range.y - view.depth_range.x)
    };
}

constexpr math::vec3 unproject(math::vec3 screen, const math::mat4& inverse_view_projection, const viewport& view)
{
    const math::vec3 ndc{
        (screen.x - view.position.x) / view.size.x * 2.0f - 1.0f,
        1.0f - (screen.y - view.position.y) / view.size.y * 2.0f,
        (screen.z - view.depth_range.x) / (view.depth_range.y - view.depth_range.x)
    };
    return math::project(ndc, inverse_view_projection);
}
} // namespace nori::graphics
