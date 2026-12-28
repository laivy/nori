#include <algorithm>
#include <cstdint>
#include <utility>

#include "format.hpp"

namespace nori::resource::model_codec
{
bool is_valid_mesh(const model::mesh& value, std::size_t material_count)
{
    if (value.primitives.empty())
    {
        return false;
    }
    if (std::ranges::any_of(value.indices, [&](std::uint32_t index)
    {
        return index >= value.vertices.size();
    }))
    {
        return false;
    }

    std::size_t offset{};
    for (const auto& part : value.primitives)
    {
        if (part.first_index != offset || !part.index_count || part.index_count % 3 != 0)
        {
            return false;
        }
        if (part.material_index && *part.material_index >= material_count)
        {
            return false;
        }
        offset += part.index_count;
    }

    return offset == value.indices.size();
}

bool has_valid_references(const model& value, std::size_t mesh_count, std::size_t texture_count)
{
    for (std::size_t i{0}; i < value.nodes.size(); ++i)
    {
        const model::node& node{value.nodes[i]};
        if (!std::in_range<std::uint32_t>(node.name.size()))
        {
            return false;
        }
        if (node.parent_index && *node.parent_index >= i)
        {
            return false;
        }
        if (node.mesh_index && *node.mesh_index >= mesh_count)
        {
            return false;
        }
        if (node.skin_index && (!node.mesh_index || *node.skin_index >= value.skins.size()))
        {
            return false;
        }
    }
    for (const auto& skeleton : value.skins)
    {
        if (skeleton.joints.empty())
        {
            return false;
        }
        if (std::ranges::any_of(skeleton.joints, [&](const auto& bone)
        {
            return bone.node_index >= value.nodes.size();
        }))
        {
            return false;
        }
    }
    for (const auto& material : value.materials)
    {
        if (!std::in_range<std::uint32_t>(material.name.size()))
        {
            return false;
        }
        if (material.alpha > model::alpha_mode::blend)
        {
            return false;
        }
        for (const auto index : {material.base_color_texture_index, material.metallic_roughness_texture_index, material.normal_texture_index, material.occlusion_texture_index, material.emission_texture_index})
        {
            if (index && *index >= texture_count)
            {
                return false;
            }
        }
    }
    return true;
}

bool has_valid_joint_indices(const model& value)
{
    for (const auto& node : value.nodes)
    {
        if (!node.skin_index)
        {
            continue;
        }
        const std::size_t count{value.skins[*node.skin_index].joints.size()};
        for (const auto& vertex : value.meshes[*node.mesh_index].vertices)
        {
            if (std::ranges::any_of(vertex.joint_indices, [&](std::uint32_t index)
            {
                return index >= count;
            }))
            {
                return false;
            }
        }
    }
    return true;
}
} // namespace nori::resource::model_codec
