#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nori/core/encoding.hpp>

#include "error.hpp"
#include "file_io.hpp"
#include "gltf_common.hpp"

namespace
{
nori::asset::result<void> load_buffers(cgltf_data& data, const std::filesystem::path& directory, std::vector<std::vector<std::byte>>& storage)
{
    for (auto& buffer : nori::asset::gltf::items(data.buffers, data.buffers_count))
    {
        if (!buffer.uri)
        {
            if (&buffer != data.buffers || !data.bin || data.bin_size < buffer.size)
            {
                return nori::asset::fail(nori::asset::error_code::invalid_format, "missing GLB binary data");
            }
            buffer.data = const_cast<void*>(data.bin);
            continue;
        }
        auto bytes{nori::asset::gltf::read_uri(directory, buffer.uri)};
        if (!bytes)
        {
            return std::unexpected{std::move(bytes).error()};
        }
        if (bytes->size() < buffer.size)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "truncated glTF buffer");
        }
        storage.push_back(std::move(*bytes));
        buffer.data = storage.back().data();
    }
    for (const auto& view : nori::asset::gltf::items(data.buffer_views, data.buffer_views_count))
    {
        if (!view.buffer || view.offset > view.buffer->size || view.size > view.buffer->size - view.offset || view.stride > 252)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid buffer view");
        }
    }
    for (const auto& accessor : nori::asset::gltf::items(data.accessors, data.accessors_count))
    {
        if (!accessor.count || accessor.count > nori::asset::gltf::max_u32 || accessor.offset > nori::asset::gltf::max_u32 || accessor.sparse.count > accessor.count || accessor.sparse.indices_byte_offset > nori::asset::gltf::max_u32 || accessor.sparse.values_byte_offset > nori::asset::gltf::max_u32)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid accessor");
        }
    }
    if (cgltf_validate(&data) != cgltf_result_success)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid glTF structure");
    }
    return {};
}

std::vector<std::uint32_t> parent_first_indices(const cgltf_data& data)
{
    std::vector<std::uint32_t> indices(data.nodes_count, nori::asset::gltf::max_u32);
    std::vector<std::uint32_t> path;
    std::uint32_t next{};
    for (const auto& node : nori::asset::gltf::items(data.nodes, data.nodes_count))
    {
        for (const cgltf_node* current{&node}; current; current = current->parent)
        {
            const std::uint32_t index{nori::asset::gltf::index_of(current, data.nodes)};
            if (indices[index] != nori::asset::gltf::max_u32)
            {
                break;
            }
            path.push_back(index);
        }
        while (!path.empty())
        {
            indices[path.back()] = next++;
            path.pop_back();
        }
    }
    return indices;
}

nori::asset::result<nori::resource::model::transform> local_pose(const cgltf_node& node)
{
    if (!node.has_matrix)
    {
        return nori::resource::model::transform{
            nori::asset::gltf::to_left_handed_vec3(node.translation[0], node.translation[1], node.translation[2]),
            nori::asset::gltf::to_left_handed_quat(node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3]),
            {node.scale[0], node.scale[1], node.scale[2]}
        };
    }
    const float* const m{node.matrix};
    nori::math::vec3 x{m[0], m[1], -m[2]};
    nori::math::vec3 y{m[4], m[5], -m[6]};
    nori::math::vec3 z{-m[8], -m[9], m[10]};
    nori::math::vec3 scale{length(x), length(y), length(z)};
    if (dot(cross(x, y), z) < 0)
    {
        scale.x = -scale.x;
    }
    if (!scale.x || !scale.y || !scale.z)
    {
        return nori::asset::fail(nori::asset::error_code::unsupported_format, "singular node matrix");
    }
    x = x / scale.x;
    y = y / scale.y;
    z = z / scale.z;
    if (std::abs(dot(x, y)) > 0.0001f || std::abs(dot(x, z)) > 0.0001f || std::abs(dot(y, z)) > 0.0001f)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "sheared node matrix");
    }
    return nori::resource::model::transform{
        nori::asset::gltf::to_left_handed_vec3(m[12], m[13], m[14]),
        nori::math::to_quat({x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, 0, 0, 0, 1}),
        scale
    };
}
} // namespace

namespace nori::asset::gltf
{
result<std::vector<std::byte>> read_uri(const std::filesystem::path& directory, std::string uri)
{
    if (uri.starts_with("data:"))
    {
        const std::size_t comma{uri.find(',')};
        if (comma == std::string::npos || !std::string_view{uri}.substr(0, comma).ends_with(";base64"))
        {
            return fail(error_code::invalid_format, "expected base64 data URI");
        }
        const std::string_view encoded{std::string_view{uri}.substr(comma + 1)};
        if (encoded.empty() || encoded.size() % 4 != 0)
        {
            return fail(error_code::invalid_format, "invalid base64 length");
        }
        const std::size_t padding{static_cast<std::size_t>(encoded.ends_with("=")) + encoded.ends_with("==")};
        const std::size_t size{encoded.size() / 4 * 3 - padding};
        const cgltf_options options{};
        void* buffer{};
        if (cgltf_load_buffer_base64(&options, size, encoded.data(), &buffer) != cgltf_result_success)
        {
            return fail(error_code::invalid_format, "invalid base64 data");
        }
        const std::unique_ptr<std::byte, decltype(&std::free)> owner{static_cast<std::byte*>(buffer), &std::free};
        return std::vector<std::byte>(owner.get(), owner.get() + size);
    }
    uri.resize(cgltf_decode_uri(uri.data()));
    if (uri.empty() || uri.contains('\0') || uri.contains(':') || uri.starts_with('/') || uri.starts_with('\\'))
    {
        return fail(error_code::unsupported_format, "expected relative glTF URI");
    }
    return read_file(directory / core::utf8_to_path(uri));
}
} // namespace nori::asset::gltf

namespace nori::asset
{
result<resource::model> cook_model(const std::filesystem::path& source_path, texture_compression_quality quality)
{
    std::string extension{core::path_to_utf8(source_path.extension())};
    std::ranges::transform(extension, extension.begin(), [](unsigned char c)
    {
        return static_cast<char>(std::tolower(c));
    });
    if (extension != ".gltf" && extension != ".glb")
    {
        return fail(error_code::unsupported_format, "expected .gltf or .glb");
    }
    auto bytes{read_file(source_path)};
    if (!bytes)
    {
        return std::unexpected{std::move(bytes).error()};
    }
    std::vector<std::vector<std::byte>> storage;
    const cgltf_options options{.type = extension == ".glb" ? cgltf_file_type_glb : cgltf_file_type_gltf};
    cgltf_data* raw{};
    if (cgltf_parse(&options, bytes->data(), bytes->size(), &raw) != cgltf_result_success)
    {
        return fail(error_code::invalid_format, "failed to parse glTF");
    }
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> owner{raw, &cgltf_free};
    cgltf_data& data{*owner};
    if (!data.asset.version || std::string_view{data.asset.version} != "2.0" || data.extensions_required_count)
    {
        return fail(error_code::unsupported_format, "expected glTF 2.0 without required extensions");
    }
    if (auto res{load_buffers(data, source_path.parent_path(), storage)}; !res)
    {
        return std::unexpected{std::move(res).error()};
    }
    if (data.nodes_count > gltf::max_u32)
    {
        return fail(error_code::invalid_format, "too many glTF nodes");
    }
    const std::vector<std::uint32_t> node_indices{parent_first_indices(data)};
    resource::model cooked;
    cooked.nodes.resize(data.nodes_count);
    std::vector<std::size_t> joint_limits(data.meshes_count, gltf::max_u32);
    for (std::size_t i{}; i < data.nodes_count; ++i)
    {
        const cgltf_node& node{data.nodes[i]};
        if (node.skin)
        {
            if (!node.mesh)
            {
                return fail(error_code::invalid_format, "skin requires mesh");
            }
            std::size_t& limit{joint_limits[gltf::index_of(node.mesh, data.meshes)]};
            limit = std::min(limit, node.skin->joints_count);
        }
        auto pose{local_pose(node)};
        if (!pose)
        {
            return std::unexpected{std::move(pose).error()};
        }
        cooked.nodes[node_indices[i]] = resource::model::node{
            .name = node.name ? node.name : "",
            .parent_index = node.parent ? std::optional{node_indices[gltf::index_of(node.parent, data.nodes)]} : std::nullopt,
            .mesh_index = gltf::optional_index_of(node.mesh, data.meshes),
            .skin_index = gltf::optional_index_of(node.skin, data.skins),
            .local_transform = *pose
        };
    }
    cooked.meshes.reserve(data.meshes_count);
    for (const auto& mesh : gltf::items(data.meshes, data.meshes_count))
    {
        auto res{gltf::cook_mesh(mesh, data, joint_limits[cooked.meshes.size()])};
        if (!res)
        {
            return std::unexpected{std::move(res).error()};
        }
        cooked.meshes.push_back(std::move(*res));
    }
    if (auto res{gltf::cook_skins(data, node_indices, cooked.skins)}; !res)
    {
        return std::unexpected{std::move(res).error()};
    }
    if (auto res{gltf::cook_materials(data, source_path.parent_path(), quality, cooked)}; !res)
    {
        return std::unexpected{std::move(res).error()};
    }
    cooked.animations.reserve(data.animations_count);
    for (const auto& clip : gltf::items(data.animations, data.animations_count))
    {
        auto res{gltf::cook_animation(clip, data, node_indices, cooked.nodes)};
        if (!res)
        {
            return std::unexpected{std::move(res).error()};
        }
        cooked.animations.push_back(std::move(*res));
    }
    return cooked;
}
} // namespace nori::asset
