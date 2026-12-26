#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nori/resource/path.hpp>

#include "../codec/format.hpp"
#include "../hierarchy.hpp"
#include "format.hpp"
#include "writer.hpp"

namespace
{
class binary_writer
{
public:
    void write_bytes(std::span<const std::byte> bytes)
    {
        data_.append_range(bytes);
    }

    void write_u32(std::uint32_t value)
    {
        std::array<std::byte, sizeof(std::uint32_t)> bytes{};
        nori::resource::codec::encode_scalar(bytes, value);
        write_bytes(bytes);
    }

    void write_index(std::optional<std::uint32_t> value)
    {
        write_u32(value.value_or(nori::resource::model_codec::missing_index));
    }

    void write_f32(float value)
    {
        write_u32(std::bit_cast<std::uint32_t>(value));
    }

    void write_string(std::string_view value)
    {
        write_u32(static_cast<std::uint32_t>(value.size()));
        write_bytes(std::as_bytes(std::span{value.data(), value.size()}));
    }

    nori::resource::binary finish()
    {
        return nori::resource::binary{.data = std::move(data_)};
    }

private:
    std::vector<std::byte> data_;
};

std::uint32_t to_u32(std::size_t value)
{
    return static_cast<std::uint32_t>(value);
}

void write_vec2(binary_writer& writer, nori::math::vec2 value)
{
    writer.write_f32(value.x);
    writer.write_f32(value.y);
}

void write_vec3(binary_writer& writer, nori::math::vec3 value)
{
    writer.write_f32(value.x);
    writer.write_f32(value.y);
    writer.write_f32(value.z);
}

void write_vec4(binary_writer& writer, nori::math::vec4 value)
{
    writer.write_f32(value.x);
    writer.write_f32(value.y);
    writer.write_f32(value.z);
    writer.write_f32(value.w);
}

void write_quat(binary_writer& writer, nori::math::quat value)
{
    writer.write_f32(value.x);
    writer.write_f32(value.y);
    writer.write_f32(value.z);
    writer.write_f32(value.w);
}

void write_transform(binary_writer& writer, const nori::resource::model::transform& pose)
{
    write_vec3(writer, pose.translation);
    write_quat(writer, pose.rotation);
    write_vec3(writer, pose.scale);
}

nori::resource::binary write_mesh(const nori::resource::model::mesh& mesh)
{
    binary_writer writer;
    writer.write_string(mesh.name);
    writer.write_u32(to_u32(mesh.vertices.size()));
    for (const auto& vertex : mesh.vertices)
    {
        write_vec3(writer, vertex.position);
        write_vec3(writer, vertex.normal);
        write_vec3(writer, vertex.tangent);
        writer.write_f32(vertex.tangent_sign);
        write_vec2(writer, vertex.uv);
        for (const auto joint : vertex.joint_indices)
        {
            writer.write_u32(joint);
        }
        for (const auto weight : vertex.joint_weights)
        {
            writer.write_f32(weight);
        }
    }
    writer.write_u32(to_u32(mesh.indices.size()));
    for (const auto index : mesh.indices)
    {
        writer.write_u32(index);
    }
    writer.write_u32(to_u32(mesh.primitives.size()));
    for (const auto& part : mesh.primitives)
    {
        writer.write_u32(part.first_index);
        writer.write_u32(part.index_count);
        writer.write_index(part.material_index);
    }
    return writer.finish();
}

nori::resource::binary write_animation(const nori::resource::model::animation& clip)
{
    binary_writer writer;
    writer.write_f32(clip.frames_per_second);
    writer.write_u32(clip.frame_count);
    for (const auto& pose : clip.local_transforms)
    {
        write_transform(writer, pose);
    }
    return writer.finish();
}

void write_material(binary_writer& writer, const nori::resource::model::material& value)
{
    writer.write_string(value.name);
    write_vec4(writer, value.base_color);
    writer.write_f32(value.metalness);
    writer.write_f32(value.roughness);
    writer.write_f32(value.normal_scale);
    writer.write_f32(value.occlusion_strength);
    write_vec3(writer, value.emission);
    writer.write_index(value.base_color_texture_index);
    writer.write_index(value.metallic_roughness_texture_index);
    writer.write_index(value.normal_texture_index);
    writer.write_index(value.occlusion_texture_index);
    writer.write_index(value.emission_texture_index);
    writer.write_u32(std::to_underlying(value.alpha));
    writer.write_f32(value.alpha_cutoff);
    writer.write_u32(value.double_sided ? 1u : 0u);
}

void write_numbered_names(binary_writer& writer, std::size_t count)
{
    writer.write_u32(to_u32(count));
    for (std::size_t i{}; i < count; ++i)
    {
        writer.write_string(std::to_string(i));
    }
}

nori::resource::binary write_manifest(const nori::resource::model& value, std::span<const std::string> names)
{
    binary_writer writer;
    writer.write_u32(nori::resource::model_codec::version);
    writer.write_u32(to_u32(value.nodes.size()));
    for (const auto& node : value.nodes)
    {
        writer.write_string(node.name);
        writer.write_index(node.parent_index);
        writer.write_index(node.mesh_index);
        writer.write_index(node.skin_index);
        write_transform(writer, node.local_transform);
    }
    write_numbered_names(writer, value.meshes.size());
    writer.write_u32(to_u32(value.skins.size()));
    for (const auto& skin : value.skins)
    {
        writer.write_u32(to_u32(skin.joints.size()));
        for (const auto& joint : skin.joints)
        {
            writer.write_u32(joint.node_index);
            const nori::math::mat4& m{joint.inverse_bind_matrix};
            write_vec3(writer, {m.m11, m.m12, m.m13});
            write_vec3(writer, {m.m21, m.m22, m.m23});
            write_vec3(writer, {m.m31, m.m32, m.m33});
            write_vec3(writer, {m.m41, m.m42, m.m43});
        }
    }
    writer.write_u32(to_u32(value.materials.size()));
    for (const auto& material : value.materials)
    {
        write_material(writer, material);
    }
    write_numbered_names(writer, value.textures.size());
    writer.write_u32(to_u32(names.size()));
    for (const auto& name : names)
    {
        writer.write_string(name);
    }
    return writer.finish();
}

std::vector<std::string> animation_names(std::span<const nori::resource::model::animation> clips)
{
    std::vector<std::string> names;
    names.reserve(clips.size());
    std::set<std::string> used;
    for (const auto& clip : clips)
    {
        std::string name{clip.name};
        if (!nori::resource::is_valid_property_name(name) || used.contains(name))
        {
            name = std::to_string(names.size());
            while (used.contains(name))
            {
                name += '_';
            }
        }
        used.insert(name);
        names.push_back(std::move(name));
    }
    return names;
}

bool is_storable(const nori::resource::model& value)
{
    for (const std::size_t count : {value.nodes.size(), value.meshes.size(), value.skins.size(), value.materials.size(), value.textures.size(), value.animations.size()})
    {
        if (!std::in_range<std::uint32_t>(count))
        {
            return false;
        }
    }
    if (!nori::resource::model_codec::has_valid_references(value, value.meshes.size(), value.textures.size()) || !nori::resource::model_codec::has_valid_joint_indices(value))
    {
        return false;
    }
    for (const auto& mesh : value.meshes)
    {
        if (!std::in_range<std::uint32_t>(mesh.name.size()) || !std::in_range<std::uint32_t>(mesh.vertices.size()) || !std::in_range<std::uint32_t>(mesh.indices.size()) || !nori::resource::model_codec::is_valid_mesh(mesh, value.materials.size()))
        {
            return false;
        }
    }
    for (const auto& skin : value.skins)
    {
        if (!std::in_range<std::uint32_t>(skin.joints.size()))
        {
            return false;
        }
        for (const auto& joint : skin.joints)
        {
            const nori::math::mat4& m{joint.inverse_bind_matrix};
            if (m.m14 != 0 || m.m24 != 0 || m.m34 != 0 || m.m44 != 1)
            {
                return false;
            }
        }
    }
    if (!value.animations.empty() && value.nodes.empty())
    {
        return false;
    }
    for (const auto& clip : value.animations)
    {
        const bool has_valid_fps{std::isfinite(clip.frames_per_second) && clip.frames_per_second > 0};
        if (!has_valid_fps || clip.frame_count == 0)
        {
            return false;
        }
        const std::size_t transform_count{clip.local_transforms.size()};
        if (transform_count % clip.frame_count != 0 || transform_count / clip.frame_count != value.nodes.size())
        {
            return false;
        }
    }
    for (const auto& texture : value.textures)
    {
        if (nori::resource::codec::image_data_size(texture.format, texture.width, texture.height, texture.mip_levels) != texture.data.size())
        {
            return false;
        }
    }
    return true;
}

nori::resource::detail::node_handle add_child(nori::resource::hierarchy& hier, nori::resource::detail::node_handle parent, std::string name, nori::resource::property::value_type value = nori::resource::empty)
{
    const nori::resource::detail::node_handle child{hier.create({std::move(name), std::move(value)})};
    const auto res{hier.attach(parent, child)};
    assert(res);
    return child;
}

template <typename T>
nori::resource::result<void> store(nori::resource::hierarchy& hier, nori::resource::detail::node_handle target, T&& value)
{
    if (!is_storable(value))
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }

    std::vector<std::string> names{animation_names(value.animations)};
    hier.set(target, write_manifest(value, names));
    for (const auto category : {nori::resource::model_codec::meshes, nori::resource::model_codec::animations, nori::resource::model_codec::textures})
    {
        if (const nori::resource::detail::node_handle previous{hier.find_child(target, category)})
        {
            hier.remove(previous);
        }
    }
    if (!value.meshes.empty())
    {
        const nori::resource::detail::node_handle parent{add_child(hier, target, std::string{nori::resource::model_codec::meshes})};
        for (std::size_t i{}; i < value.meshes.size(); ++i)
        {
            add_child(hier, parent, std::to_string(i), write_mesh(value.meshes[i]));
        }
    }
    if (!value.animations.empty())
    {
        const nori::resource::detail::node_handle parent{add_child(hier, target, std::string{nori::resource::model_codec::animations})};
        for (std::size_t i{}; i < value.animations.size(); ++i)
        {
            add_child(hier, parent, std::move(names[i]), write_animation(value.animations[i]));
        }
    }
    if (!value.textures.empty())
    {
        const nori::resource::detail::node_handle parent{add_child(hier, target, std::string{nori::resource::model_codec::textures})};
        for (std::size_t i{}; i < value.textures.size(); ++i)
        {
            add_child(hier, parent, std::to_string(i), std::forward_like<T>(value.textures[i]));
        }
    }
    hier.mark_modified();
    return {};
}
} // namespace

namespace nori::resource::model_codec
{
result<void> write(hierarchy& hier, detail::node_handle target, const model& value)
{
    return store(hier, target, value);
}

result<void> write(hierarchy& hier, detail::node_handle target, model&& value)
{
    return store(hier, target, std::move(value));
}
} // namespace nori::resource::model_codec
