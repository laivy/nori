#include <cstddef>
#include <cstdint>
#include <optional>

#include <nori/animation/skinning.hpp>

namespace nori::animation
{
void compute_global_transforms(std::span<const resource::model::node> nodes, std::span<const math::transform> pose, std::span<math::mat4> globals)
{
    for (std::size_t i{0}; i < nodes.size(); ++i)
    {
        const math::mat4 local{math::to_mat4(pose[i])};
        const std::optional<std::uint32_t> parent{nodes[i].parent_index};
        globals[i] = parent ? local * globals[*parent] : local;
    }
}

void compute_skinning_matrices(const resource::model::skin& skin, std::span<const math::mat4> globals, std::span<math::mat4> matrices)
{
    for (std::size_t i{0}; i < skin.joints.size(); ++i)
    {
        const resource::model::joint& joint{skin.joints[i]};
        matrices[i] = joint.inverse_bind_matrix * globals[joint.node_index];
    }
}
} // namespace nori::animation
