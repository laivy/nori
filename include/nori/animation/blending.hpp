#pragma once
#include <span>

#include <nori/math/transform.hpp>

namespace nori::animation
{
void blend(std::span<const math::transform> from, std::span<const math::transform> to, float weight, std::span<math::transform> pose);
void blend(std::span<const math::transform> from, std::span<const math::transform> to, float weight, std::span<const float> mask, std::span<math::transform> pose);

void make_additive(std::span<const math::transform> reference, std::span<const math::transform> pose, std::span<math::transform> additive);
void apply_additive(std::span<const math::transform> base, std::span<const math::transform> additive, float weight, std::span<math::transform> pose);
} // namespace nori::animation
