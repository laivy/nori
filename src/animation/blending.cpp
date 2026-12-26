#include <algorithm>
#include <cstddef>

#include <nori/animation/blending.hpp>

namespace
{
void copy_pose(std::span<const nori::math::transform> source, std::span<nori::math::transform> pose)
{
    if (source.data() != pose.data())
    {
        std::ranges::copy(source, pose.begin());
    }
}
} // namespace

namespace nori::animation
{
void blend(std::span<const math::transform> from, std::span<const math::transform> to, float weight, std::span<math::transform> pose)
{
    if (weight == 0.0f || weight == 1.0f)
    {
        copy_pose(weight == 0.0f ? from : to, pose);
        return;
    }

    for (std::size_t i{0}; i < from.size(); ++i)
    {
        pose[i] = math::lerp(from[i], to[i], weight);
    }
}

void blend(std::span<const math::transform> from, std::span<const math::transform> to, float weight, std::span<const float> mask, std::span<math::transform> pose)
{
    if (weight == 0.0f)
    {
        copy_pose(from, pose);
        return;
    }

    for (std::size_t i{0}; i < from.size(); ++i)
    {
        const float node_weight{weight * mask[i]};
        if (node_weight == 0.0f || node_weight == 1.0f)
        {
            pose[i] = node_weight == 0.0f ? from[i] : to[i];
            continue;
        }
        pose[i] = math::lerp(from[i], to[i], node_weight);
    }
}

void make_additive(std::span<const math::transform> reference, std::span<const math::transform> pose, std::span<math::transform> additive)
{
    for (std::size_t i{0}; i < reference.size(); ++i)
    {
        const math::quat rotation{math::normalize(math::conjugate(reference[i].rotation) * pose[i].rotation)};
        additive[i] = math::transform{
            pose[i].position - reference[i].position,
            rotation.w < 0.0f ? -rotation : rotation,
            pose[i].scale - reference[i].scale
        };
    }
}

void apply_additive(std::span<const math::transform> base, std::span<const math::transform> additive, float weight, std::span<math::transform> pose)
{
    if (weight == 0.0f)
    {
        copy_pose(base, pose);
        return;
    }

    for (std::size_t i{0}; i < base.size(); ++i)
    {
        const math::quat rotation{weight == 1.0f ? additive[i].rotation : math::slerp(math::quat::identity, additive[i].rotation, weight)};
        pose[i] = math::transform{
            base[i].position + additive[i].position * weight,
            math::normalize(base[i].rotation * rotation),
            base[i].scale + additive[i].scale * weight
        };
    }
}
} // namespace nori::animation
