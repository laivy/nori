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
        std::optional<std::uint32_t> skin_index;
        transform local_transform;
    };

    struct vertex
    {
        math::vec3 position;
        math::vec3 normal;
        math::vec3 tangent;
        float tangent_sign;
        math::vec2 uv;
        std::array<std::uint32_t, 4> joint_indices;
        std::array<float, 4> joint_weights;
    };

    struct primitive
    {
        std::uint32_t first_index;
        std::uint32_t index_count;
        std::optional<std::uint32_t> material_index;
    };

    struct mesh
    {
        std::string name;
        std::vector<vertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<primitive> primitives;
    };

    struct joint
    {
        std::uint32_t node_index;
        math::mat4 inverse_bind_matrix;
    };

    struct skin
    {
        std::vector<joint> joints;
    };

    enum class alpha_mode : std::uint32_t
    {
        opaque,
        mask,
        blend
    };

    struct material
    {
        std::string name;

        math::vec4 base_color;
        float metalness;
        float roughness;
        float normal_scale;
        float occlusion_strength;
        math::vec3 emission;

        std::optional<std::uint32_t> base_color_texture_index;
        std::optional<std::uint32_t> metallic_roughness_texture_index;
        std::optional<std::uint32_t> normal_texture_index;
        std::optional<std::uint32_t> occlusion_texture_index;
        std::optional<std::uint32_t> emission_texture_index;

        alpha_mode alpha;
        float alpha_cutoff;
        bool double_sided;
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
    std::vector<skin> skins;
    std::vector<material> materials;
    std::vector<image> textures;
    std::vector<animation> animations;
};
} // namespace nori::resource
