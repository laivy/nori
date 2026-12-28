#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "error.hpp"
#include "gltf_common.hpp"

namespace
{
nori::asset::result<void> append_primitive(nori::resource::model::mesh& mesh, const cgltf_primitive& part, const cgltf_data& data, std::size_t joint_limit)
{
    if (part.type != cgltf_primitive_type_triangles || part.targets_count || cgltf_find_accessor(&part, cgltf_attribute_type_joints, 1))
    {
        return nori::asset::fail(nori::asset::error_code::unsupported_format, "expected triangles without morph targets and at most four joint weights");
    }
    const cgltf_accessor* const position{cgltf_find_accessor(&part, cgltf_attribute_type_position, 0)};
    const cgltf_accessor* const normal{cgltf_find_accessor(&part, cgltf_attribute_type_normal, 0)};
    const cgltf_accessor* const tangent{cgltf_find_accessor(&part, cgltf_attribute_type_tangent, 0)};
    const cgltf_accessor* const uv{cgltf_find_accessor(&part, cgltf_attribute_type_texcoord, 0)};
    const cgltf_accessor* const joints{cgltf_find_accessor(&part, cgltf_attribute_type_joints, 0)};
    const cgltf_accessor* const weights{cgltf_find_accessor(&part, cgltf_attribute_type_weights, 0)};
    if (!position || position->type != cgltf_type_vec3 || (normal && normal->type != cgltf_type_vec3) || (tangent && tangent->type != cgltf_type_vec4) || (uv && uv->type != cgltf_type_vec2) || (joints && joints->type != cgltf_type_vec4) || (weights && weights->type != cgltf_type_vec4) || bool(joints) != bool(weights) || (!joints && joint_limit != nori::asset::gltf::max_u32))
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid vertex attributes");
    }
    const std::size_t count{part.indices ? part.indices->count : position->count};
    if (count % 3 || count > nori::asset::gltf::max_u32 - mesh.indices.size() || position->count > nori::asset::gltf::max_u32 - mesh.vertices.size())
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid triangle count");
    }
    const std::size_t base{mesh.vertices.size()};
    mesh.primitives.push_back({nori::asset::gltf::to_u32(mesh.indices.size()), nori::asset::gltf::to_u32(count), nori::asset::gltf::optional_index_of(part.material, data.materials)});
    for (std::size_t i{}; i < position->count; ++i)
    {
        float p[3]{}, n[3]{}, t[4]{0, 0, 0, 1}, tex[2]{};
        nori::resource::model::vertex vertex{};
        if (!cgltf_accessor_read_float(position, i, p, 3) || (normal && !cgltf_accessor_read_float(normal, i, n, 3)) || (tangent && !cgltf_accessor_read_float(tangent, i, t, 4)) || (uv && !cgltf_accessor_read_float(uv, i, tex, 2)))
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid vertex");
        }
        vertex.position = nori::asset::gltf::to_left_handed_vec3(p[0], p[1], p[2]);
        vertex.normal = nori::asset::gltf::to_left_handed_vec3(n[0], n[1], n[2]);
        vertex.tangent = nori::asset::gltf::to_left_handed_vec3(t[0], t[1], t[2]);
        vertex.tangent_sign = -t[3];
        vertex.uv = {tex[0], tex[1]};
        if (joints)
        {
            if (!cgltf_accessor_read_uint(joints, i, vertex.joint_indices.data(), 4) || !cgltf_accessor_read_float(weights, i, vertex.joint_weights.data(), 4) || std::ranges::max(vertex.joint_indices) >= joint_limit)
            {
                return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid skin influences");
            }
            float sum{};
            for (const float weight : vertex.joint_weights)
            {
                if (weight < 0 || !std::isfinite(weight))
                {
                    return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid joint weight");
                }
                sum += weight;
            }
            if (sum <= 0)
            {
                return nori::asset::fail(nori::asset::error_code::invalid_format, "empty skin weights");
            }
            for (float& weight : vertex.joint_weights)
            {
                weight /= sum;
            }
        }
        mesh.vertices.push_back(vertex);
    }
    for (std::size_t i{}; i < count; i += 3)
    {
        std::array<std::uint32_t, 3> triangle{};
        for (std::size_t j{}; j < 3; ++j)
        {
            const std::size_t offset{i + (j == 0 ? 0 : 3 - j)};
            const std::size_t index{part.indices ? cgltf_accessor_read_index(part.indices, offset) : offset};
            if (index >= position->count)
            {
                return nori::asset::fail(nori::asset::error_code::invalid_format, "invalid triangle index");
            }
            triangle[j] = nori::asset::gltf::to_u32(base + index);
        }
        mesh.indices.append_range(triangle);
        const nori::resource::model::vertex& a{mesh.vertices[triangle[0]]};
        const nori::resource::model::vertex& b{mesh.vertices[triangle[1]]};
        const nori::resource::model::vertex& c{mesh.vertices[triangle[2]]};
        const nori::math::vec3 ab{b.position - a.position};
        const nori::math::vec3 ac{c.position - a.position};
        const nori::math::vec2 u{b.uv - a.uv};
        const nori::math::vec2 v{c.uv - a.uv};
        const float det{u.x * v.y - u.y * v.x};
        for (const auto index : triangle)
        {
            nori::resource::model::vertex& vertex{mesh.vertices[index]};
            if (!normal)
            {
                vertex.normal = vertex.normal + cross(ab, ac);
            }
            if (!tangent && std::abs(det) > 1e-10f)
            {
                vertex.tangent = vertex.tangent + (ab * v.y - ac * u.y) / det;
                vertex.tangent_sign = det < 0 ? -1.f : 1.f;
            }
        }
    }
    for (auto& vertex : std::span{mesh.vertices}.subspan(base))
    {
        if (!normal && length_squared(vertex.normal) > 0)
        {
            vertex.normal = normalize(vertex.normal);
        }
        if (!tangent)
        {
            vertex.tangent = vertex.tangent - vertex.normal * dot(vertex.normal, vertex.tangent);
            if (length_squared(vertex.tangent) > 0)
            {
                vertex.tangent = normalize(vertex.tangent);
            }
        }
    }
    return {};
}
} // namespace

namespace nori::asset::gltf
{
result<resource::model::mesh> cook_mesh(const cgltf_mesh& source, const cgltf_data& data, std::size_t joint_limit)
{
    resource::model::mesh mesh;
    for (const auto& part : items(source.primitives, source.primitives_count))
    {
        if (auto res{append_primitive(mesh, part, data, joint_limit)}; !res)
        {
            return std::unexpected{std::move(res).error()};
        }
    }
    if (mesh.primitives.empty())
    {
        return fail(error_code::invalid_format, "empty mesh");
    }
    mesh.name = source.name ? source.name : "";
    return mesh;
}

result<void> cook_skins(const cgltf_data& data, std::span<const std::uint32_t> node_indices, std::vector<resource::model::skin>& skins)
{
    skins.reserve(data.skins_count);
    for (const auto& skin : items(data.skins, data.skins_count))
    {
        const cgltf_accessor* const matrices{skin.inverse_bind_matrices};
        if (!skin.joints_count || (matrices && (matrices->type != cgltf_type_mat4 || matrices->count != skin.joints_count)))
        {
            return fail(error_code::invalid_format, "invalid skin");
        }
        resource::model::skin& skeleton{skins.emplace_back()};
        skeleton.joints.reserve(skin.joints_count);
        for (std::size_t i{}; i < skin.joints_count; ++i)
        {
            float matrix[16]{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            if (matrices && !cgltf_accessor_read_float(matrices, i, matrix, 16))
            {
                return fail(error_code::invalid_format, "invalid inverse bind matrix");
            }
            skeleton.joints.push_back({.node_index = node_indices[index_of(skin.joints[i], data.nodes)], .inverse_bind_matrix = to_left_handed_mat4(matrix)});
        }
    }
    return {};
}
} // namespace nori::asset::gltf
