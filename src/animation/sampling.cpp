#include <algorithm>
#include <cstddef>

#include <nori/animation/sampling.hpp>

namespace
{
nori::math::transform local_pose(const nori::resource::model::transform& value)
{
    return nori::math::transform{value.translation, value.rotation, value.scale};
}
} // namespace

namespace nori::animation
{
double duration(const resource::model::animation& clip)
{
    return static_cast<double>(clip.frame_count - 1) / clip.frames_per_second;
}

void sample(const resource::model::animation& clip, double time_seconds, std::span<math::transform> pose)
{
    const std::size_t count{clip.local_transforms.size() / clip.frame_count};
    const double last{static_cast<double>(clip.frame_count - 1)};
    const double frame{time_seconds >= duration(clip) ? last : std::max(0.0, time_seconds * clip.frames_per_second)};
    const std::size_t index{static_cast<std::size_t>(frame)};
    const float weight{static_cast<float>(frame - static_cast<double>(index))};
    const std::size_t offset{index * count};
    for (std::size_t i{0}; i < count; ++i)
    {
        const math::transform from{local_pose(clip.local_transforms[offset + i])};
        pose[i] = weight == 0.0f ? from : math::lerp(from, local_pose(clip.local_transforms[offset + count + i]), weight);
    }
}

void rest_pose(std::span<const resource::model::node> nodes, std::span<math::transform> pose)
{
    for (std::size_t i{0}; i < nodes.size(); ++i)
    {
        pose[i] = local_pose(nodes[i].local_transform);
    }
}
} // namespace nori::animation
