#pragma once

#include <nori/math/vector.hpp>

#include "render_target_signature.hpp"

namespace nori::graphics::resource
{
struct render_target_info
{
    render_target_signature signature;
    math::vec2 size;
};
} // namespace nori::graphics::resource
