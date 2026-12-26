#pragma once
#include <span>

#include <nori/math/matrix.hpp>
#include <nori/math/transform.hpp>
#include <nori/resource/model.hpp>

namespace nori::animation
{
void compute_global_transforms(std::span<const resource::model::node> nodes, std::span<const math::transform> pose, std::span<math::mat4> globals);
void compute_skinning_matrices(const resource::model::skin& skin, std::span<const math::mat4> globals, std::span<math::mat4> matrices);
} // namespace nori::animation
