#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nori/math/matrix.hpp>
#include <nori/math/quaternion.hpp>
#include <nori/math/vector.hpp>
#include <nori/resource/image.hpp>

namespace nori::resource
{
struct model
{
    struct transform
    {
        math::vec3 translation;
        math::quat rotation;
        math::vec3 scale;
    };

    struct node
    {
        std::string name;
        std::optional<std::uint32_t> parent_index;
        std::optional<std::uint32_t> mesh_index;
        transform local_transform;
        std::vector<std::uint32_t> material_indices;
    };

    struct vertex
    {
        math::vec3 position;
        math::vec3 normal;
        math::vec3 tangent;
        float tangent_sign;
        math::vec2 uv;
        std::array<std::uint32_t, 4> joint_node_indices;
        std::array<float, 4> joint_weights;
    };

    struct joint
    {
        std::uint32_t node_index;
        math::mat4 inverse_bind_matrix;
    };

    struct mesh
    {
        std::string name;
        std::vector<vertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<std::uint32_t> triangle_material_slots;
        std::vector<joint> joints;
    };

    struct material
    {
        std::string name;
        math::vec4 base_color;
        float roughness;
        float metalness;
        math::vec3 emission;
        float opacity;
        std::optional<std::uint32_t> base_color_texture_index;
        std::optional<std::uint32_t> normal_texture_index;
        std::optional<std::uint32_t> roughness_texture_index;
        std::optional<std::uint32_t> metalness_texture_index;
        std::optional<std::uint32_t> emission_texture_index;
        std::optional<std::uint32_t> opacity_texture_index;
    };

    struct animation
    {
        std::string name;
        float frames_per_second;
        std::uint32_t frame_count;
        std::vector<transform> local_transforms;
    };

    std::vector<node> nodes;
    std::vector<mesh> meshes;
    std::vector<material> materials;
    std::vector<image> textures;
    std::vector<animation> animations;
};
} // namespace nori::resource
