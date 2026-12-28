#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include <nori/resource/model.hpp>

namespace nori::resource::model_codec
{
inline constexpr std::uint32_t version{3};
inline constexpr std::uint32_t missing_index{std::numeric_limits<std::uint32_t>::max()};
inline constexpr std::size_t transform_size{10 * sizeof(float)};
inline constexpr std::size_t joint_size{sizeof(std::uint32_t) + 12 * sizeof(float)};
inline constexpr std::size_t vertex_size{16 * sizeof(float) + 4 * sizeof(std::uint32_t)};
inline constexpr std::size_t primitive_size{3 * sizeof(std::uint32_t)};
inline constexpr std::size_t min_node_size{4 * sizeof(std::uint32_t) + transform_size};
inline constexpr std::size_t min_material_size{12 * sizeof(float) + 8 * sizeof(std::uint32_t)};

inline constexpr std::string_view meshes{"mesh"};
inline constexpr std::string_view textures{"texture"};
inline constexpr std::string_view animations{"animation"};

bool is_valid_mesh(const model::mesh& value, std::size_t material_count);
bool has_valid_references(const model& value, std::size_t mesh_count, std::size_t texture_count);
bool has_valid_joint_indices(const model& value);
} // namespace nori::resource::model_codec
