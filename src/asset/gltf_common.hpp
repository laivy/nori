#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <cgltf.h>

#include <nori/asset/cook.hpp>
#include <nori/math/matrix.hpp>
#include <nori/math/quaternion.hpp>
#include <nori/math/vector.hpp>
#include <nori/resource/model.hpp>

namespace nori::asset::gltf
{
inline constexpr std::uint32_t max_u32{std::numeric_limits<std::uint32_t>::max()};

inline std::uint32_t to_u32(std::size_t value)
{
    return static_cast<std::uint32_t>(value);
}

template <typename T>
std::span<T> items(T* data, std::size_t size)
{
    return std::span<T>{data, size};
}

template <typename T>
std::uint32_t index_of(const T* item, const T* base)
{
    return static_cast<std::uint32_t>(item - base);
}

template <typename T>
std::optional<std::uint32_t> optional_index_of(const T* item, const T* base)
{
    return item ? std::optional{index_of(item, base)} : std::nullopt;
}

inline math::vec3 to_left_handed_vec3(float x, float y, float z)
{
    return math::vec3{x, y, -z};
}

inline math::quat to_left_handed_quat(float x, float y, float z, float w)
{
    return math::quat{-x, -y, z, w};
}

inline math::mat4 to_left_handed_mat4(const float (&m)[16])
{
    return math::mat4{
        m[0], m[1], -m[2], 0.f,
        m[4], m[5], -m[6], 0.f,
        -m[8], -m[9], m[10], 0.f,
        m[12], m[13], -m[14], 1.f
    };
}

result<std::vector<std::byte>> read_uri(const std::filesystem::path& directory, std::string uri);
result<void> cook_materials(const cgltf_data& data, const std::filesystem::path& directory, texture_compression_quality quality, resource::model& cooked);
result<resource::model::mesh> cook_mesh(const cgltf_mesh& source, const cgltf_data& data, std::size_t joint_limit);
result<void> cook_skins(const cgltf_data& data, std::span<const std::uint32_t> node_indices, std::vector<resource::model::skin>& skins);
result<resource::model::animation> cook_animation(const cgltf_animation& clip, const cgltf_data& data, std::span<const std::uint32_t> node_indices, std::span<const resource::model::node> nodes);
} // namespace nori::asset::gltf
