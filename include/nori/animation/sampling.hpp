#pragma once
#include <span>

#include <nori/math/transform.hpp>
#include <nori/resource/model.hpp>

namespace nori::animation
{
double duration(const resource::model::animation& clip);
void sample(const resource::model::animation& clip, double time_seconds, std::span<math::transform> pose);

void rest_pose(std::span<const resource::model::node> nodes, std::span<math::transform> pose);
} // namespace nori::animation
