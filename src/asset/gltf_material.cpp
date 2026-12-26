#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "error.hpp"
#include "gltf_common.hpp"
#include "image_decode.hpp"

namespace
{
nori::asset::result<nori::resource::image> cook_texture(const cgltf_image& image, const std::filesystem::path& directory, nori::resource::image_format format, nori::asset::texture_compression_quality quality)
{
    std::vector<std::byte> storage;
    std::span<const std::byte> bytes;
    if (image.buffer_view)
    {
        bytes = std::as_bytes(nori::asset::gltf::items(cgltf_buffer_view_data(image.buffer_view), image.buffer_view->size));
    }
    else if (image.uri)
    {
        auto res{nori::asset::gltf::read_uri(directory, image.uri)};
        if (!res)
        {
            return std::unexpected{std::move(res).error()};
        }
        storage = std::move(*res);
        bytes = storage;
    }
    return nori::asset::decode_image(bytes, format, quality);
}
} // namespace

namespace nori::asset::gltf
{
result<void> cook_materials(const cgltf_data& data, const std::filesystem::path& directory, texture_compression_quality quality, resource::model& cooked)
{
    std::vector<resource::image>& textures{cooked.textures};
    std::map<std::pair<std::uint32_t, resource::image_format>, std::uint32_t> cache;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> packed;
    cooked.materials.reserve(data.materials_count);
    for (const auto& material : items(data.materials, data.materials_count))
    {
        const cgltf_pbr_metallic_roughness& pbr{material.pbr_metallic_roughness};
        resource::model::material& value{cooked.materials.emplace_back()};
        value.name = material.name ? material.name : "";
        const cgltf_float(&color)[4]{pbr.base_color_factor};
        value.base_color = {color[0], color[1], color[2], color[3]};
        value.metalness = pbr.metallic_factor;
        value.roughness = pbr.roughness_factor;
        value.normal_scale = material.normal_texture.texture ? material.normal_texture.scale : 1.f;
        value.occlusion_strength = material.occlusion_texture.texture ? material.occlusion_texture.scale : 1.f;
        const cgltf_float(&emission)[3]{material.emissive_factor};
        value.emission = {emission[0], emission[1], emission[2]};
        value.alpha = resource::model::alpha_mode{static_cast<std::uint32_t>(material.alpha_mode)};
        value.alpha_cutoff = material.alpha_cutoff;
        value.double_sided = material.double_sided != 0;
        const cgltf_texture_view& mr{pbr.metallic_roughness_texture};
        const cgltf_texture_view& ao{material.occlusion_texture};
        std::optional<std::uint32_t> orm;
        if (mr.texture && ao.texture && mr.texture->image && ao.texture->image && mr.texture->image != ao.texture->image && mr.texture->sampler == ao.texture->sampler && !mr.texcoord && !ao.texcoord && !mr.has_transform && !ao.has_transform)
        {
            const std::pair key{index_of(mr.texture->image, data.images), index_of(ao.texture->image, data.images)};
            if (const auto it{packed.find(key)}; it != packed.end())
            {
                orm = it->second;
            }
            else
            {
                auto channels{cook_texture(*mr.texture->image, directory, resource::image_format::rgba8_unorm, quality)};
                if (!channels)
                {
                    return std::unexpected{std::move(channels).error()};
                }
                auto occlusion{cook_texture(*ao.texture->image, directory, resource::image_format::rgba8_unorm, quality)};
                if (!occlusion)
                {
                    return std::unexpected{std::move(occlusion).error()};
                }
                if (channels->width == occlusion->width && channels->height == occlusion->height)
                {
                    for (std::size_t i{}; i < channels->data.size(); i += 4)
                    {
                        channels->data[i] = occlusion->data[i];
                    }
                    auto res{compress_orm(*channels, quality)};
                    if (!res)
                    {
                        return std::unexpected{std::move(res).error()};
                    }
                    orm = to_u32(textures.size());
                    packed.emplace(key, *orm);
                    textures.push_back(std::move(*res));
                }
            }
        }
        const std::pair<const cgltf_texture_view*, std::optional<std::uint32_t>*> bindings[]{
            {&pbr.base_color_texture, &value.base_color_texture_index},
            {&mr, &value.metallic_roughness_texture_index},
            {&material.normal_texture, &value.normal_texture_index},
            {&ao, &value.occlusion_texture_index},
            {&material.emissive_texture, &value.emission_texture_index}
        };
        for (const auto& [view, index] : bindings)
        {
            if (orm && (view == &mr || view == &ao))
            {
                *index = orm;
                continue;
            }
            if (!view->texture)
            {
                continue;
            }
            const cgltf_image* const image{view->texture->image};
            if (!image || view->texcoord != 0 || view->has_transform)
            {
                return fail(error_code::unsupported_format, "expected a core texture using TEXCOORD_0");
            }
            resource::image_format format{resource::image_format::bc7_unorm};
            if (view == &material.normal_texture)
            {
                format = resource::image_format::bc5_unorm;
            }
            else if (view == &pbr.base_color_texture || view == &material.emissive_texture)
            {
                format = resource::image_format::bc7_unorm_srgb;
            }
            const auto [it, inserted]{cache.try_emplace(std::pair{index_of(image, data.images), format}, to_u32(textures.size()))};
            if (inserted)
            {
                auto res{cook_texture(*image, directory, format, quality)};
                if (!res)
                {
                    return std::unexpected{std::move(res).error()};
                }
                textures.push_back(std::move(*res));
            }
            *index = it->second;
        }
    }
    return {};
}
} // namespace nori::asset::gltf
